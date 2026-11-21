#pragma once
#include "baconzero/device.hpp"
#include <chrono>
#include <deque>

namespace baconzero {
// Deterministic model, not a radio propagation simulator. No physical I/O.
class SimDevice final : public Device {
public:
    const char* name() const override { return "desktop simulator (no physical RF)"; }
    DeviceStatus status() const override { return {{true,true,true},true,true,sleeping_}; }
    std::uint64_t uptime_ms() const override;
    std::uint16_t battery_mv() override { return battery_; }
    Result tune(Radio radio, std::uint32_t value) override;
    Result address(Radio radio, const std::array<std::uint8_t,5>& value) override;
    Result transmit(Radio radio, const std::uint8_t* data, std::size_t size) override;
    Result receive(Radio radio, Packet& packet, std::uint32_t timeout_ms) override;
    Result scan(TypeATag& tag, std::uint32_t timeout_ms) override;
    Result ir_transmit(const IrSignal& signal) override;
    Result ir_receive(IrSignal& signal, std::uint32_t timeout_ms) override;
    Result sleep() override;
    Result wake() override { sleeping_ = false; return Result::ok; }
    Result inject(Radio radio, const std::uint8_t* data, std::size_t size);
    void set_battery(std::uint16_t mv) { battery_ = mv; }
    void set_tag(const TypeATag& tag) { tag_ = tag; }
    const std::array<std::uint32_t,3>& tuning() const { return tuning_; }
private:
    std::chrono::steady_clock::time_point started_{std::chrono::steady_clock::now()};
    std::array<std::deque<Packet>,3> inbox_{};
    std::array<std::uint32_t,3> tuning_{{433920000,40,40}};
    std::array<std::array<std::uint8_t,5>,2> addresses_{{{{'B','A','C','O','N'}},{{'B','A','C','O','N'}}}};
    TypeATag tag_{{{0x04,0xBA,0xC0,0x01}},4,0x0004,0x08};
    IrSignal ir_{};
    bool have_ir_{};
    bool sleeping_{};
    std::uint16_t battery_{3950};
};
} // namespace baconzero
