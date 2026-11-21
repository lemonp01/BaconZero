#pragma once
#include "baconzero/device.hpp"
#include "spi_hal.hpp"
#include "pn532_hal.hpp"
namespace baconzero {
class HardwareDevice final : public Device {
public:
    HardwareDevice();
    void init();
    const char* name()const override;
    DeviceStatus status()const override;
    std::uint64_t uptime_ms()const override;
    std::uint16_t battery_mv() override;
    Result tune(Radio radio,std::uint32_t value) override;
    Result address(Radio radio,const std::array<std::uint8_t,5>& value) override;
    Result transmit(Radio radio,const std::uint8_t* data,std::size_t size) override;
    Result receive(Radio radio,Packet& packet,std::uint32_t timeout_ms) override;
    Result scan(TypeATag& tag,std::uint32_t timeout_ms) override;
    Result ir_transmit(const IrSignal& signal) override;
    Result ir_receive(IrSignal& signal,std::uint32_t timeout_ms) override;
    Result sleep() override;
    Result wake() override;
private:
    Nrf24& nrf(Radio radio){return radio==Radio::nrf0?nrf0_:nrf1_;}
    BoardCc1101Transport cc_bus_;
    BoardNrf24Transport nrf_bus0_,nrf_bus1_;
    Cc1101 cc_;
    Nrf24 nrf0_,nrf1_;
    BoardPn532Transport nfc_bus_;
    BoardPn532Clock nfc_clock_;
    Pn532 nfc_;
    bool ir_ready_=false,sleeping_=false;
    std::uint32_t frequency_=433920000;
    std::array<std::uint8_t,2> channels_{{40,40}};
    std::array<Nrf24::Address,2> addresses_{{Nrf24::default_address,Nrf24::default_address}};
};
} // namespace baconzero
