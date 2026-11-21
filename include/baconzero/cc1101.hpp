#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace baconzero {

enum class Cc1101Error {
    none,
    invalid_argument,
    not_initialized,
    io,
    timeout,
    device_not_found,
    overflow,
    crc_mismatch,
};

// Implementations own CS and must impose a finite hardware timeout. SPI mode 0,
// MSB first, <= 4 MHz. transfer() asserts CS, waits for SO low, clocks the entire
// transaction and releases CS, including on failure. tx and rx are never null.
// reset() performs the manual reset sequence from TI SWRS061 section 19.1.2:
// SCLK high / SI low; CS low then high; wait >= 40 us; CS low; await SO low;
// send SRES; await SO low again; release CS. It must not wait indefinitely.
class Cc1101Transport {
public:
    virtual ~Cc1101Transport() = default;
    virtual bool reset() = 0;
    virtual bool transfer(const std::uint8_t* tx, std::uint8_t* rx,
                          std::size_t size) = 0;
    virtual std::uint64_t now_ms() const = 0;
    virtual void sleep_ms(std::uint32_t milliseconds) = 0;
};

struct Cc1101Packet {
    // Length + payload + two appended status bytes must fit the 64-byte FIFO.
    static constexpr std::size_t max_payload = 61;
    std::array<std::uint8_t, max_payload> data{};
    std::size_t size = 0;
    std::int16_t rssi_dbm = 0; // Approximate, using a 74 dB RSSI offset.
    std::uint8_t lqi = 0;
};

// Single-owner synchronous driver. An RTOS task should serialize calls.
// 26 MHz crystal; 38.38 kbit/s 2-FSK; +/-20.63 kHz deviation; 101.56 kHz RX
// bandwidth; four preamble bytes; D391 repeated sync; variable length + CRC16;
// no whitening or address filtering. Both peers need this same packet profile.
// This is a packet link, not an arbitrary waveform recorder/replayer.
class Cc1101 {
public:
    explicit Cc1101(Cc1101Transport& transport) : transport_(transport) {}

    Cc1101Error begin(std::uint32_t frequency_hz = 433920000);
    static bool valid_frequency(std::uint32_t frequency_hz);
    Cc1101Error set_frequency(std::uint32_t frequency_hz);
    std::uint32_t frequency_hz() const { return frequency_hz_; }
    bool initialized() const { return initialized_; }

    // Deadlines are 1..60000 ms, excluding bounded transport and cleanup time.
    // Both calls return to IDLE, including after a timeout. Each receive call
    // opens a new listen window and discards any previous incomplete packet.
    Cc1101Error transmit(const std::uint8_t* data, std::size_t size,
                         std::uint32_t timeout_ms = 500);
    Cc1101Error receive(Cc1101Packet& packet, std::uint32_t timeout_ms = 1000);
    Cc1101Error sleep();
    Cc1101Error wake();

private:
    Cc1101Transport& transport_;
    bool initialized_ = false;
    bool sleeping_ = false;
    std::uint32_t frequency_hz_ = 0;

    Cc1101Error strobe(std::uint8_t command);
    Cc1101Error write_register(std::uint8_t address, std::uint8_t value);
    Cc1101Error read_status(std::uint8_t address, std::uint8_t& value);
    Cc1101Error stable_status(std::uint8_t address, std::uint8_t& value);
    Cc1101Error idle();
    Cc1101Error finish(Cc1101Error result, bool receive_fifo);
};

const char* cc1101_error_name(Cc1101Error error);

} // namespace baconzero
