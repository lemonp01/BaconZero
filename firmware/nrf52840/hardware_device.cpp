#include "hardware_device.hpp"
#include "ir_hal.hpp"
#include "platform.hpp"
#include BACONZERO_BOARD_HEADER
#include "nrf.h"
#include "FreeRTOS.h"
#include "task.h"
#include <algorithm>

namespace baconzero {
namespace {
Result convert(Cc1101Error e) {
    switch(e) {
        case Cc1101Error::none:return Result::ok;
        case Cc1101Error::invalid_argument:return Result::invalid_argument;
        case Cc1101Error::not_initialized:case Cc1101Error::device_not_found:return Result::unavailable;
        case Cc1101Error::timeout:return Result::timeout;
        case Cc1101Error::overflow:return Result::overflow;
        case Cc1101Error::crc_mismatch:return Result::checksum;
        default:return Result::io;
    }
}
Result convert(Nrf24Error e) {
    switch(e) {
        case Nrf24Error::none:return Result::ok;
        case Nrf24Error::invalid_argument:return Result::invalid_argument;
        case Nrf24Error::not_initialized:case Nrf24Error::device_not_found:return Result::unavailable;
        case Nrf24Error::timeout:case Nrf24Error::max_retries:return Result::timeout;
        case Nrf24Error::malformed_packet:return Result::checksum;
        default:return Result::io;
    }
}
Result convert(Pn532Status e) {
    switch(e) {
        case Pn532Status::Ok:return Result::ok;
        case Pn532Status::InvalidArgument:return Result::invalid_argument;
        case Pn532Status::NotInitialized:case Pn532Status::Unsupported:return Result::unavailable;
        case Pn532Status::Timeout:return Result::timeout;
        case Pn532Status::NoTarget:return Result::no_data;
        case Pn532Status::ChecksumError:case Pn532Status::InvalidFrame:return Result::checksum;
        case Pn532Status::Overflow:return Result::overflow;
        default:return Result::io;
    }
}
bool adc_wait(volatile std::uint32_t& event) {
    const auto deadline=board_now_ms()+20;
    while(!event){if(board_now_ms()>=deadline)return false;vTaskDelay(1);}return true;
}
}
HardwareDevice::HardwareDevice():
    cc_bus_(BZ_CC_CS),nrf_bus0_(BZ_NRF0_CS,BZ_NRF0_CE),nrf_bus1_(BZ_NRF1_CS,BZ_NRF1_CE),
    cc_(cc_bus_),nrf0_(nrf_bus0_),nrf1_(nrf_bus1_),
    nfc_bus_(BZ_NFC_SDA,BZ_NFC_SCL,BZ_NFC_RESET),nfc_(nfc_bus_,nfc_clock_) {}
void HardwareDevice::init() {
    if(board_spi_init()) {
        if(BZ_CC_CS>=0)(void)cc_.begin(frequency_);
        if(BZ_NRF0_CS>=0&&BZ_NRF0_CE>=0)(void)nrf0_.begin(channels_[0],addresses_[0]);
        if(BZ_NRF1_CS>=0&&BZ_NRF1_CE>=0)(void)nrf1_.begin(channels_[1],addresses_[1]);
    }
    if(nfc_bus_.init())(void)nfc_.begin();
    ir_ready_=ir_hal_init(BZ_IR_TX,BZ_IR_RX);sleeping_=false;
}
const char* HardwareDevice::name()const{return "nRF52840 / FreeRTOS";}
DeviceStatus HardwareDevice::status()const{return {{cc_.initialized(),nrf0_.initialized(),nrf1_.initialized()},nfc_.initialized(),ir_ready_,sleeping_};}
std::uint64_t HardwareDevice::uptime_ms()const{return board_now_ms();}
std::uint16_t HardwareDevice::battery_mv() {
    if(BZ_BATTERY_AIN<0)return 0;
    alignas(4) static std::int16_t sample;
    alignas(4) static std::int16_t calibration_samples[2];
    NRF_SAADC->ENABLE=SAADC_ENABLE_ENABLE_Enabled;
    NRF_SAADC->RESOLUTION=SAADC_RESOLUTION_VAL_12bit;
    NRF_SAADC->OVERSAMPLE=0;
    for(unsigned i=0;i<8;++i){NRF_SAADC->CH[i].PSELP=0;NRF_SAADC->CH[i].PSELN=0;}
    NRF_SAADC->CH[0].PSELP=static_cast<std::uint32_t>(BZ_BATTERY_AIN+1);
    NRF_SAADC->CH[0].CONFIG=(SAADC_CH_CONFIG_GAIN_Gain1_6<<SAADC_CH_CONFIG_GAIN_Pos)|
        (SAADC_CH_CONFIG_REFSEL_Internal<<SAADC_CH_CONFIG_REFSEL_Pos)|
        (SAADC_CH_CONFIG_TACQ_40us<<SAADC_CH_CONFIG_TACQ_Pos);
    NRF_SAADC->INTENCLR=0xFFFFFFFF;
    NRF_SAADC->SAMPLERATE=0; // Task-triggered sampling, no continuous mode.
    NRF_SAADC->RESULT.PTR=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(calibration_samples));
    NRF_SAADC->RESULT.MAXCNT=2;
    NRF_SAADC->EVENTS_CALIBRATEDONE=0;NRF_SAADC->TASKS_CALIBRATEOFFSET=1;
    bool ok=adc_wait(NRF_SAADC->EVENTS_CALIBRATEDONE);
    // Match nrfx_saadc_offset_calibrate's post-calibration START/STOP: latch
    // scratch RAM to catch spurious samples before arming the real result.
    // https://github.com/NordicSemiconductor/nrfx/blob/v3.10.0/drivers/src/nrfx_saadc.c
    if(ok){NRF_SAADC->EVENTS_STARTED=0;NRF_SAADC->TASKS_START=1;ok=adc_wait(NRF_SAADC->EVENTS_STARTED);}
    NRF_SAADC->EVENTS_STOPPED=0;NRF_SAADC->TASKS_STOP=1;
    const bool calibration_stopped=adc_wait(NRF_SAADC->EVENTS_STOPPED);
    NRF_SAADC->ENABLE=0;
    if(!ok||!calibration_stopped)return 0;
    NRF_SAADC->ENABLE=SAADC_ENABLE_ENABLE_Enabled;
    NRF_SAADC->RESULT.PTR=static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&sample));
    NRF_SAADC->RESULT.MAXCNT=1;
    NRF_SAADC->EVENTS_STARTED=0;NRF_SAADC->TASKS_START=1;ok=adc_wait(NRF_SAADC->EVENTS_STARTED);
    if(ok){NRF_SAADC->EVENTS_END=0;NRF_SAADC->TASKS_SAMPLE=1;ok=adc_wait(NRF_SAADC->EVENTS_END);}
    NRF_SAADC->EVENTS_STOPPED=0;NRF_SAADC->TASKS_STOP=1;
    const bool stopped=adc_wait(NRF_SAADC->EVENTS_STOPPED);NRF_SAADC->ENABLE=0;
    if(!ok||!stopped||sample<=0||sample>=4095)return 0;
    const auto mv=static_cast<std::uint64_t>(sample)*3600*BZ_BATTERY_DIVIDER_MILLI/(4096ULL*1000);
    return mv<=65535?static_cast<std::uint16_t>(mv):0;
}
Result HardwareDevice::tune(Radio radio,std::uint32_t value) {
    if(sleeping_)return Result::unavailable;
    if(radio==Radio::cc1101){auto result=convert(cc_.set_frequency(value));if(result==Result::ok)frequency_=value;return result;}
    if(value>125)return Result::invalid_argument;
    auto result=convert(nrf(radio).set_channel(static_cast<std::uint8_t>(value)));
    if(result==Result::ok)channels_[static_cast<unsigned>(radio)-1]=static_cast<std::uint8_t>(value);
    return result;
}
Result HardwareDevice::address(Radio radio,const std::array<std::uint8_t,5>& value) {
    if(sleeping_)return Result::unavailable;
    if(radio==Radio::cc1101)return Result::invalid_argument;
    auto result=convert(nrf(radio).set_address(value));
    if(result==Result::ok)addresses_[static_cast<unsigned>(radio)-1]=value;
    return result;
}
Result HardwareDevice::transmit(Radio radio,const std::uint8_t* data,std::size_t size) {
    if(sleeping_)return Result::unavailable;
    return radio==Radio::cc1101?convert(cc_.transmit(data,size)):convert(nrf(radio).transmit(data,size));
}
Result HardwareDevice::receive(Radio radio,Packet& packet,std::uint32_t timeout_ms) {
    packet={};if(sleeping_)return Result::unavailable;
    if(radio==Radio::cc1101) {
        Cc1101Packet p{};auto result=convert(cc_.receive(p,timeout_ms));
        if(result==Result::ok){packet.size=p.size;packet.rssi_dbm=p.rssi_dbm;packet.has_rssi=true;std::copy_n(p.data.begin(),p.size,packet.data.begin());}
        return result;
    }
    Nrf24Packet p{};auto result=convert(nrf(radio).receive(p,timeout_ms));
    if(result==Result::ok){packet.size=p.size;std::copy_n(p.data.begin(),p.size,packet.data.begin());}return result;
}
Result HardwareDevice::scan(TypeATag& tag,std::uint32_t timeout_ms){return sleeping_?Result::unavailable:convert(nfc_.scan(tag,timeout_ms));}
Result HardwareDevice::ir_transmit(const IrSignal& signal){if(sleeping_||!ir_ready_)return Result::unavailable;return ir_hal_transmit(signal,250)?Result::ok:Result::io;}
Result HardwareDevice::ir_receive(IrSignal& signal,std::uint32_t timeout_ms){if(sleeping_||!ir_ready_)return Result::unavailable;return ir_hal_receive(signal,timeout_ms)?Result::ok:Result::timeout;}
Result HardwareDevice::sleep() {
    if(sleeping_)return Result::ok;
    Result result=Result::ok;
    auto collect=[&](Result r){if(r!=Result::ok)result=r;};
    if(cc_.initialized())collect(convert(cc_.sleep()));
    if(nrf0_.initialized())collect(convert(nrf0_.sleep()));
    if(nrf1_.initialized())collect(convert(nrf1_.sleep()));
    if(nfc_.initialized())collect(convert(nfc_.field_off()));
    ir_hal_sleep();
    // Enter a logical sleep state even on partial failure: prevent operations
    // on partly suspended hardware until an explicit wake reinitializes it.
    sleeping_=true;return result;
}
Result HardwareDevice::wake() {
    // Re-probe missing devices and preserve successful runtime tuning in RAM.
    init();
    const auto s=status();
    const bool failed=(BZ_CC_CS>=0&&!s.radios[0])||(BZ_NRF0_CS>=0&&BZ_NRF0_CE>=0&&!s.radios[1])||
        (BZ_NRF1_CS>=0&&BZ_NRF1_CE>=0&&!s.radios[2])||(BZ_NFC_SDA>=0&&BZ_NFC_SCL>=0&&!s.nfc)||
        (BZ_IR_TX>=0&&BZ_IR_RX>=0&&!s.infrared);
    return failed?Result::unavailable:Result::ok;
}
} // namespace baconzero
