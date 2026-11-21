#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace baconzero {

enum class Nrf24Error {
    none, invalid_argument, not_initialized, io, timeout, device_not_found,
    malformed_packet, max_retries,
};

// Each module owns a distinct CSN and CE. A shared SPI controller must serialize
// whole transactions. SPI mode 0, MSB first, <= 8 MHz. transfer() controls CSN
// and releases it on failure; hardware waits must have finite timeouts.
class Nrf24Transport {
public:
    virtual ~Nrf24Transport() = default;
    virtual bool transfer(const std::uint8_t* tx, std::uint8_t* rx,
                          std::size_t size) = 0;
    virtual bool set_ce(bool high) = 0;
    virtual std::uint64_t now_ms() const = 0;
    virtual void sleep_ms(std::uint32_t milliseconds) = 0;
    virtual void delay_us(std::uint32_t microseconds) = 0;
};

struct Nrf24Packet {
    static constexpr std::size_t max_payload = 31;
    std::array<std::uint8_t, max_payload> data{};
    std::size_t size = 0;
};

// Independent, single-owner instances support the two BaconZero radios. Profile:
// 1 Mbit/s, 0 dBm, CRC16, five-byte address, pipe 0, no auto-ack/retries. Air
// payloads are always 32 bytes: length (1..31), data, then zero padding. Matching
// peers must use this envelope. TX success means emitted, not acknowledged.
class Nrf24 {
public:
    using Address = std::array<std::uint8_t, 5>;
    inline static constexpr Address default_address{{'B', 'A', 'C', 'O', 'N'}};
    explicit Nrf24(Nrf24Transport& transport) : transport_(transport) {}
    Nrf24Error begin(std::uint8_t channel = 40,
                     const Address& address = default_address);
    Nrf24Error set_channel(std::uint8_t channel);
    Nrf24Error set_address(const Address& address);
    std::uint8_t channel() const { return channel_; }
    const Address& address() const { return address_; }
    bool initialized() const { return initialized_; }

    // 1..60000 ms timeout. RX is a new listen window, ending in standby-I.
    Nrf24Error transmit(const std::uint8_t* data, std::size_t size,
                        std::uint32_t timeout_ms = 500);
    Nrf24Error receive(Nrf24Packet& packet, std::uint32_t timeout_ms = 1000);
    Nrf24Error sleep();
    Nrf24Error wake();

private:
    Nrf24Transport& transport_;
    bool initialized_ = false;
    bool sleeping_ = false;
    std::uint8_t channel_ = 40;
    Address address_ = default_address;

    Nrf24Error command(std::uint8_t value, std::uint8_t* status = nullptr);
    Nrf24Error write_register(std::uint8_t address, std::uint8_t value);
    Nrf24Error read_register(std::uint8_t address, std::uint8_t& value);
    Nrf24Error standby();
    Nrf24Error finish(Nrf24Error result, bool receive_fifo);
};

const char* nrf24_error_name(Nrf24Error error);

} // namespace baconzero
