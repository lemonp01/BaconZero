#pragma once

#include "baconzero/pn532.hpp"

namespace baconzero {

class BoardPn532Clock final : public Pn532Clock {
public:
    std::uint64_t now_ms() const override;
    void sleep_ms(std::uint32_t milliseconds) override;
};

// Owns TWI0 exclusively; do not enable SPI0/SPIM0/TWIM0 alongside this adapter.
// GPIO numbers are P0.00..P0.31 => 0..31, P1.00..P1.15 => 32..47.
// Use external I2C pullups to 3.3 V. Invoke transactions from one FreeRTOS task.
class BoardPn532Transport final : public Pn532Transport {
public:
    BoardPn532Transport(int sda_pin, int scl_pin, int reset_pin = -1);
    // Configures/reset hardware; reader.begin() subsequently probes the module.
    bool init();
    bool write_frame(const std::uint8_t* data, std::size_t size,
                     std::uint32_t timeout_ms) override;
    Pn532ReadResult read_frame(std::uint8_t* data, std::size_t capacity,
                              std::size_t& size, std::uint32_t timeout_ms) override;

private:
    bool wait_event(volatile std::uint32_t& event, std::uint64_t deadline,
                    bool check_error = true);
    bool stop(std::uint64_t deadline);
    void prepare();
    bool next_byte(std::uint8_t& value, bool final_byte, std::uint64_t deadline);
    void reset_peripheral();

    int sda_pin_;
    int scl_pin_;
    int reset_pin_;
    bool initialized_ = false;
};

} // namespace baconzero
