#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace baconzero {

enum class Pn532Status {
    Ok,
    NoTarget,
    NotInitialized,
    Timeout,
    IoError,
    InvalidFrame,
    ChecksumError,
    Unsupported,
    Overflow,
    InvalidArgument,
};

const char* pn532_status_name(Pn532Status status);

enum class Pn532ReadResult { Ready, NotReady, IoError, Overflow };

// I2C address is 0x24 (7-bit). The manual's 0x48 is the write address byte.
// read_frame must consume status AND the complete frame in one transaction.
// Never STOP after a READY status byte and start a second frame read: that loses
// the frame. Return NotReady after status=0, excluding the status byte from data.
// Adapters may use active-low IRQ to wait for readiness before the transaction.
// Both operations must honor timeout_ms, including bus/clock-stretch timeouts.
class Pn532Transport {
public:
    static constexpr std::uint8_t i2c_address = 0x24;
    virtual ~Pn532Transport() = default;
    virtual bool write_frame(const std::uint8_t* data, std::size_t size,
                             std::uint32_t timeout_ms) = 0;
    virtual Pn532ReadResult read_frame(std::uint8_t* data, std::size_t capacity,
                                      std::size_t& size,
                                      std::uint32_t timeout_ms) = 0;
};

class Pn532Clock {
public:
    virtual ~Pn532Clock() = default;
    virtual std::uint64_t now_ms() const = 0;
    virtual void sleep_ms(std::uint32_t milliseconds) = 0;
};

struct Pn532Firmware {
    std::uint8_t chip = 0;
    std::uint8_t major = 0;
    std::uint8_t minor = 0;
    std::uint8_t support = 0;
};

struct TypeATag {
    std::array<std::uint8_t, 10> uid{};
    std::uint8_t uid_size = 0;
    std::uint16_t atqa = 0;
    std::uint8_t sak = 0;
};

// PN532 User Manual UM0701-02, sections 6.2, 7.2 and 7.3:
// https://www.nxp.com/docs/en/user-guide/141520.pdf
// Single-owner, synchronous driver. Call from one task, not an ISR.
class Pn532 {
public:
    Pn532(Pn532Transport& transport, Pn532Clock& clock);

    // Board must reset/wake the module before begin(). Configures normal SAM,
    // Type-A UID-only scanning (automatic RATS off), and finite RF retries.
    // timeout_ms is the limit for EACH initialization exchange.
    Pn532Status begin(std::uint32_t timeout_ms = 1000);
    Pn532Status scan(TypeATag& tag, std::uint32_t timeout_ms = 1000);
    Pn532Status field_off(std::uint32_t timeout_ms = 250);
    bool initialized() const { return initialized_; }
    const Pn532Firmware& firmware() const { return firmware_; }

private:
    static constexpr std::size_t max_frame_size = 262;
    Pn532Status exchange(std::uint8_t command, const std::uint8_t* parameters,
                        std::size_t parameter_size, std::uint8_t* response,
                        std::size_t capacity, std::size_t& response_size,
                        std::uint32_t timeout_ms);
    Pn532Status read_ready(std::uint8_t* data, std::size_t& size,
                          std::uint64_t started_ms, std::uint32_t timeout_ms);
    void abort_exchange();
    std::uint32_t remaining(std::uint64_t started_ms,
                            std::uint32_t timeout_ms) const;

    Pn532Transport& transport_;
    Pn532Clock& clock_;
    bool initialized_ = false;
    Pn532Firmware firmware_{};
};

} // namespace baconzero
