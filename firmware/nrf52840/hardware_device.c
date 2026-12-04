#include <string.h>
#include "hardware_device.h"
#include "ir_hal.h"
#include "platform.h"
#include "board_options.h"
#include "nrf.h"
#include "FreeRTOS.h"
#include "task.h"

static Nrf24 *hardware_nrf(HardwareDevice *s,Radio r){return r==Radio_nrf0?&s->nrf0_:&s->nrf1_;}
static void collect(Result *result,Result value){if(value!=Result_ok)*result=value;}
static Result convert_cc(Cc1101Error e) {
    switch(e) {
        case Cc1101Error_none:return Result_ok;
        case Cc1101Error_invalid_argument:return Result_invalid_argument;
        case Cc1101Error_not_initialized:case Cc1101Error_device_not_found:return Result_unavailable;
        case Cc1101Error_timeout:return Result_timeout;
        case Cc1101Error_overflow:return Result_overflow;
        case Cc1101Error_crc_mismatch:return Result_checksum;
        default:return Result_io;
    }
}
static Result convert_nrf(Nrf24Error e) {
    switch(e) {
        case Nrf24Error_none:return Result_ok;
        case Nrf24Error_invalid_argument:return Result_invalid_argument;
        case Nrf24Error_not_initialized:case Nrf24Error_device_not_found:return Result_unavailable;
        case Nrf24Error_timeout:case Nrf24Error_max_retries:return Result_timeout;
        case Nrf24Error_malformed_packet:return Result_checksum;
        default:return Result_io;
    }
}
static Result convert_pn(Pn532Status e) {
    switch(e) {
        case Pn532Status_Ok:return Result_ok;
        case Pn532Status_InvalidArgument:return Result_invalid_argument;
        case Pn532Status_NotInitialized:case Pn532Status_Unsupported:return Result_unavailable;
        case Pn532Status_Timeout:return Result_timeout;
        case Pn532Status_NoTarget:return Result_no_data;
        case Pn532Status_ChecksumError:case Pn532Status_InvalidFrame:return Result_checksum;
        case Pn532Status_Overflow:return Result_overflow;
        default:return Result_io;
    }
}
static bool adc_wait(volatile uint32_t *event){
    const uint64_t deadline=board_now_ms()+20;
    while(!(*event)){if(board_now_ms()>=deadline)return false;vTaskDelay(1);}return true;
}
void hardware_probe(HardwareDevice *self) {
    if(board_spi_init()) {
        if(BZ_CC_CS>=0)(void)cc1101_begin(&self->cc_, self->frequency_);
        if(BZ_NRF0_CS>=0&&BZ_NRF0_CE>=0)(void)nrf24_begin(&self->nrf0_, self->channels_[0],self->addresses_[0]);
        if(BZ_NRF1_CS>=0&&BZ_NRF1_CE>=0)(void)nrf24_begin(&self->nrf1_, self->channels_[1],self->addresses_[1]);
    }
    if(board_pn_init(&self->nfc_bus_))(void)pn532_begin(&self->nfc_,1000);
    self->ir_ready_=ir_hal_init(BZ_IR_TX,BZ_IR_RX);self->sleeping_=false;
}
const char* hardware_name(void *context){HardwareDevice *self=context;(void)self;return "nRF52840 / FreeRTOS";}
DeviceStatus hardware_status(void *context){HardwareDevice *self=context;(void)self;return (DeviceStatus){{self->cc_.initialized_,self->nrf0_.initialized_,self->nrf1_.initialized_},self->nfc_.initialized_,self->ir_ready_,self->sleeping_};}
uint64_t hardware_uptime_ms(void *context){HardwareDevice *self=context;(void)self;return board_now_ms();}
uint16_t hardware_battery_mv(void *context){HardwareDevice *self=context;(void)self;
    if(BZ_BATTERY_AIN<0&&!BZ_BATTERY_VDDH)return 0;
    _Alignas(4) static int16_t sample;
    _Alignas(4) static int16_t calibration_samples[2];
    NRF_SAADC->ENABLE=SAADC_ENABLE_ENABLE_Enabled;
    NRF_SAADC->RESOLUTION=SAADC_RESOLUTION_VAL_12bit;
    NRF_SAADC->OVERSAMPLE=0;
    for(unsigned i=0;i<8;++i){NRF_SAADC->CH[i].PSELP=0;NRF_SAADC->CH[i].PSELN=0;}
#if BZ_BATTERY_VDDH
    NRF_SAADC->CH[0].PSELP=SAADC_CH_PSELP_PSELP_VDDHDIV5;
#else
    NRF_SAADC->CH[0].PSELP=(uint32_t)(BZ_BATTERY_AIN+1);
#endif
    NRF_SAADC->CH[0].CONFIG=(SAADC_CH_CONFIG_GAIN_Gain1_6<<SAADC_CH_CONFIG_GAIN_Pos)|
        (SAADC_CH_CONFIG_REFSEL_Internal<<SAADC_CH_CONFIG_REFSEL_Pos)|
        (SAADC_CH_CONFIG_TACQ_40us<<SAADC_CH_CONFIG_TACQ_Pos);
    NRF_SAADC->INTENCLR=0xFFFFFFFF;
    NRF_SAADC->SAMPLERATE=0; // Task-triggered sampling, no continuous mode.
    NRF_SAADC->RESULT.PTR=(uint32_t)((uintptr_t)(calibration_samples));
    NRF_SAADC->RESULT.MAXCNT=2;
    NRF_SAADC->EVENTS_CALIBRATEDONE=0;NRF_SAADC->TASKS_CALIBRATEOFFSET=1;
    bool ok=adc_wait(&NRF_SAADC->EVENTS_CALIBRATEDONE);
    // Match nrfx_saadc_offset_calibrate's post-calibration START/STOP: latch
    // scratch RAM to catch spurious samples before arming the real result.
    // https://github.com/NordicSemiconductor/nrfx/blob/v3.10.0/drivers/src/nrfx_saadc.c
    if(ok){NRF_SAADC->EVENTS_STARTED=0;NRF_SAADC->TASKS_START=1;ok=adc_wait(&NRF_SAADC->EVENTS_STARTED);}
    NRF_SAADC->EVENTS_STOPPED=0;NRF_SAADC->TASKS_STOP=1;
    const bool calibration_stopped=adc_wait(&NRF_SAADC->EVENTS_STOPPED);
    NRF_SAADC->ENABLE=0;
    if(!ok||!calibration_stopped)return 0;
    NRF_SAADC->ENABLE=SAADC_ENABLE_ENABLE_Enabled;
    NRF_SAADC->RESULT.PTR=(uint32_t)((uintptr_t)(&sample));
    NRF_SAADC->RESULT.MAXCNT=1;
    NRF_SAADC->EVENTS_STARTED=0;NRF_SAADC->TASKS_START=1;ok=adc_wait(&NRF_SAADC->EVENTS_STARTED);
    if(ok){NRF_SAADC->EVENTS_END=0;NRF_SAADC->TASKS_SAMPLE=1;ok=adc_wait(&NRF_SAADC->EVENTS_END);}
    NRF_SAADC->EVENTS_STOPPED=0;NRF_SAADC->TASKS_STOP=1;
    const bool stopped=adc_wait(&NRF_SAADC->EVENTS_STOPPED);NRF_SAADC->ENABLE=0;
    if(!ok||!stopped||sample<=0||sample>=4095)return 0;
    const uint64_t mv=(uint64_t)(sample)*3600*BZ_BATTERY_DIVIDER_MILLI/(4096ULL*1000);
    return mv<=65535?(uint16_t)(mv):0;
}
Result hardware_tune(void *context, Radio radio,uint32_t value){HardwareDevice *self=context;(void)self;
    if(self->sleeping_)return Result_unavailable;
    if(radio==Radio_cc1101){Result result=convert_cc(cc1101_set_frequency(&self->cc_, value));if(result==Result_ok)self->frequency_=value;return result;}
    if(value>125)return Result_invalid_argument;
    Result result=convert_nrf(nrf24_set_channel(hardware_nrf(self,radio), (uint8_t)(value)));
    if(result==Result_ok)self->channels_[(unsigned)(radio)-1]=(uint8_t)(value);
    return result;
}
Result hardware_address(void *context, Radio radio,const uint8_t *value){HardwareDevice *self=context;(void)self;
    if(self->sleeping_)return Result_unavailable;
    if(radio==Radio_cc1101)return Result_invalid_argument;
    Result result=convert_nrf(nrf24_set_address(hardware_nrf(self,radio), value));
    if(result==Result_ok)memcpy(self->addresses_[(unsigned)radio-1],value,5);
    return result;
}
Result hardware_transmit(void *context, Radio radio,const uint8_t* data,size_t size){HardwareDevice *self=context;(void)self;
    if(self->sleeping_)return Result_unavailable;
    return radio==Radio_cc1101?convert_cc(cc1101_transmit(&self->cc_, data,size,500)):convert_nrf(nrf24_transmit(hardware_nrf(self,radio), data,size,100));
}
Result hardware_receive(void *context, Radio radio,Packet *packet,uint32_t timeout_ms){HardwareDevice *self=context;(void)self;
    *packet=(Packet){0};if(self->sleeping_)return Result_unavailable;
    if(radio==Radio_cc1101) {
        Cc1101Packet p = {0};Result result=convert_cc(cc1101_receive(&self->cc_, &p,timeout_ms));
        if(result==Result_ok){(*packet).size=p.size;(*packet).rssi_dbm=p.rssi_dbm;(*packet).has_rssi=true;memcpy(packet->data,p.data,p.size);}
        return result;
    }
    Nrf24Packet p = {0};Result result=convert_nrf(nrf24_receive(hardware_nrf(self,radio), &p,timeout_ms));
    if(result==Result_ok){(*packet).size=p.size;memcpy(packet->data,p.data,p.size);}return result;
}
Result hardware_scan(void *context, TypeATag *tag,uint32_t timeout_ms){HardwareDevice *self=context;(void)self;return self->sleeping_?Result_unavailable:convert_pn(pn532_scan(&self->nfc_, tag,timeout_ms));}
Result hardware_ir_transmit(void *context, const IrSignal *signal){HardwareDevice *self=context;(void)self;if(self->sleeping_||!self->ir_ready_)return Result_unavailable;return ir_hal_transmit(signal,250)?Result_ok:Result_io;}
Result hardware_ir_receive(void *context, IrSignal *signal,uint32_t timeout_ms){HardwareDevice *self=context;(void)self;if(self->sleeping_||!self->ir_ready_)return Result_unavailable;return ir_hal_receive(signal,timeout_ms)?Result_ok:Result_timeout;}
Result hardware_sleep(void *context){HardwareDevice *self=context;(void)self;
    if(self->sleeping_)return Result_ok;
    Result result=Result_ok;
    
    if(self->cc_.initialized_)collect(&result,convert_cc(cc1101_sleep(&self->cc_)));
    if(self->nrf0_.initialized_)collect(&result,convert_nrf(nrf24_sleep(&self->nrf0_)));
    if(self->nrf1_.initialized_)collect(&result,convert_nrf(nrf24_sleep(&self->nrf1_)));
    if(self->nfc_.initialized_)collect(&result,convert_pn(pn532_field_off(&self->nfc_,250)));
    ir_hal_sleep();
    // Enter a logical sleep state even on partial failure: prevent operations
    // on partly suspended hardware until an explicit wake reinitializes it.
    self->sleeping_=true;return result;
}
Result hardware_wake(void *context){HardwareDevice *self=context;(void)self;
    // Re-probe missing devices and preserve successful runtime tuning in RAM.
    hardware_probe(self);
    const DeviceStatus s=hardware_status(self);
    const bool failed=(BZ_CC_CS>=0&&!s.radios[0])||(BZ_NRF0_CS>=0&&BZ_NRF0_CE>=0&&!s.radios[1])||
        (BZ_NRF1_CS>=0&&BZ_NRF1_CE>=0&&!s.radios[2])||(BZ_NFC_SDA>=0&&BZ_NFC_SCL>=0&&!s.nfc)||
        (BZ_IR_TX>=0&&BZ_IR_RX>=0&&!s.infrared);
    return failed?Result_unavailable:Result_ok;
}

static Result hardware_activity(void *context,Radio radio,uint8_t samples,ActivityScan *result){
    HardwareDevice *self=context;
    if(!result)return Result_invalid_argument;
    *result=(ActivityScan){0};
    if((radio!=Radio_nrf0&&radio!=Radio_nrf1)||!samples||samples>ACTIVITY_MAX_SAMPLES)
        return Result_invalid_argument;
    if(self->sleeping_)return Result_unavailable;
    return convert_nrf(nrf24_activity(hardware_nrf(self,radio),samples,result));
}

void hardware_device_init(HardwareDevice *s){
 *s=(HardwareDevice){0};s->frequency_=433920000;s->channels_[0]=s->channels_[1]=40;
 memcpy(s->addresses_[0],nrf24_default_address,5);memcpy(s->addresses_[1],nrf24_default_address,5);
 s->cc_bus_=(BoardCc1101Transport){BZ_CC_CS};
 s->nrf_bus0_=(BoardNrf24Transport){BZ_NRF0_CS,BZ_NRF0_CE};
 s->nrf_bus1_=(BoardNrf24Transport){BZ_NRF1_CS,BZ_NRF1_CE};
 s->nfc_bus_=(BoardPn532Transport){BZ_NFC_SDA,BZ_NFC_SCL,BZ_NFC_RESET,false};
 cc1101_init(&s->cc_,board_cc_transport(&s->cc_bus_));
 nrf24_init(&s->nrf0_,board_nrf_transport(&s->nrf_bus0_));
 nrf24_init(&s->nrf1_,board_nrf_transport(&s->nrf_bus1_));
 pn532_init(&s->nfc_,board_pn_transport(&s->nfc_bus_),board_pn_clock());
 s->device=(Device){s,hardware_name,hardware_status,hardware_uptime_ms,hardware_battery_mv,hardware_tune,hardware_address,hardware_transmit,hardware_receive,hardware_scan,hardware_ir_transmit,hardware_ir_receive,hardware_sleep,hardware_wake,hardware_activity};
}
