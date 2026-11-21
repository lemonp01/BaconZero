#pragma once

#include "baconzero/infrared.hpp"
#include "baconzero/pn532.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace baconzero {

enum class Result { ok, invalid_argument, unavailable, timeout, no_data, io, checksum, overflow };
const char* result_name(Result result);
enum class Radio : std::uint8_t { cc1101, nrf0, nrf1 };
struct Packet {
    std::array<std::uint8_t, 61> data{};
    std::size_t size{};
    std::int16_t rssi_dbm{};
    bool has_rssi{};
};
struct DeviceStatus {
    std::array<bool, 3> radios{};
    bool nfc{};
    bool infrared{};
    bool sleeping{};
};

// All operations have one owner (the application task). No peripheral is
// accessed concurrently, even when multiple devices share the SPI bus.
class Device {
public:
    virtual ~Device() = default;
    virtual const char* name() const = 0;
    virtual DeviceStatus status() const = 0;
    virtual std::uint64_t uptime_ms() const = 0;
    virtual std::uint16_t battery_mv() = 0; // 0 means no configured sensor.
    virtual Result tune(Radio radio, std::uint32_t frequency_or_channel) = 0;
    virtual Result address(Radio radio, const std::array<std::uint8_t, 5>& value) = 0;
    virtual Result transmit(Radio radio, const std::uint8_t* data, std::size_t size) = 0;
    virtual Result receive(Radio radio, Packet& packet, std::uint32_t timeout_ms) = 0;
    virtual Result scan(TypeATag& tag, std::uint32_t timeout_ms) = 0;
    virtual Result ir_transmit(const IrSignal& signal) = 0;
    virtual Result ir_receive(IrSignal& signal, std::uint32_t timeout_ms) = 0;
    virtual Result sleep() = 0;
    virtual Result wake() = 0;
};

class Output {
public:
    virtual ~Output() = default;
    virtual void write(const char* text) = 0;
};

} // namespace baconzero
