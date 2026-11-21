#include "pn532_hal.hpp"
#include "platform.hpp"

#include "FreeRTOS.h"
#include "task.h"
#include "nrf.h"

// Nordic nRF52840 TWI master receive/STOP sequencing:
// https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/twi.html
// PN532 I2C frame atomicity: UM0701-02 section 6.2.4.
namespace baconzero {
namespace {
bool valid_pin(int pin) { return pin >= 0 && pin < 48; }
NRF_GPIO_Type* port(int pin) { return pin < 32 ? NRF_P0 : NRF_P1; }
std::uint32_t mask(int pin) { return 1UL << (static_cast<unsigned>(pin) & 31U); }

void level(int pin, bool high) {
    if (high) port(pin)->OUTSET = mask(pin);
    else port(pin)->OUTCLR = mask(pin);
}

bool high(int pin) { return (port(pin)->IN & mask(pin)) != 0; }

void i2c_pin(int pin, bool output = false) {
    port(pin)->PIN_CNF[static_cast<unsigned>(pin) & 31U] =
        ((output ? GPIO_PIN_CNF_DIR_Output : GPIO_PIN_CNF_DIR_Input) << GPIO_PIN_CNF_DIR_Pos) |
        (GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos) |
        (GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos) |
        (GPIO_PIN_CNF_DRIVE_S0D1 << GPIO_PIN_CNF_DRIVE_Pos);
}

bool clock_released(int scl) {
    // This startup-only wait also works before the scheduler starts.
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        if (high(scl)) return true;
        board_delay_us(5);
    }
    return false;
}

bool clear_bus(int sda, int scl) {
    // Recover a slave left mid-byte by an MCU reset, with at most nine clocks.
    level(sda, true);
    level(scl, true);
    i2c_pin(sda);
    i2c_pin(scl, true);
    bool released = clock_released(scl);
    for (unsigned pulse = 0; released && !high(sda) && pulse < 9; ++pulse) {
        level(scl, false);
        board_delay_us(5);
        level(scl, true);
        released = clock_released(scl);
        board_delay_us(5);
    }
    if (released) {
        // A STOP returns the slave to address recognition, even after recovery.
        level(scl, false);
        level(sda, false);
        i2c_pin(sda, true);
        board_delay_us(5);
        level(scl, true);
        released = clock_released(scl);
        board_delay_us(5);
        level(sda, true);
        board_delay_us(5);
    }
    i2c_pin(sda);
    i2c_pin(scl);
    return released && high(sda) && high(scl);
}
}

std::uint64_t BoardPn532Clock::now_ms() const { return board_now_ms(); }

void BoardPn532Clock::sleep_ms(std::uint32_t milliseconds) {
    if (!milliseconds) return;
    TickType_t ticks = pdMS_TO_TICKS(milliseconds);
    vTaskDelay(ticks ? ticks : 1);
}

BoardPn532Transport::BoardPn532Transport(int sda_pin, int scl_pin, int reset_pin)
    : sda_pin_(sda_pin), scl_pin_(scl_pin), reset_pin_(reset_pin) {}

bool BoardPn532Transport::init() {
    initialized_ = false;
    if (!valid_pin(sda_pin_) || !valid_pin(scl_pin_) || sda_pin_ == scl_pin_ ||
        (reset_pin_ != -1 && (!valid_pin(reset_pin_) || reset_pin_ == sda_pin_ ||
                              reset_pin_ == scl_pin_))) return false;
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Disabled;
    if (reset_pin_ >= 0) {
        level(reset_pin_, false);
        port(reset_pin_)->PIN_CNF[static_cast<unsigned>(reset_pin_) & 31U] =
            (GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos) |
            (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos);
        board_delay_us(5000);
        level(reset_pin_, true);
        board_delay_us(50000);
    }
    if (!clear_bus(sda_pin_, scl_pin_)) return false;
    NRF_TWI0->PSEL.SDA = static_cast<std::uint32_t>(sda_pin_);
    NRF_TWI0->PSEL.SCL = static_cast<std::uint32_t>(scl_pin_);
    NRF_TWI0->FREQUENCY = TWI_FREQUENCY_FREQUENCY_K100;
    NRF_TWI0->ADDRESS = i2c_address;
    NRF_TWI0->INTENCLR = 0xffffffffUL;
    prepare();
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Enabled;
    initialized_ = true;
    return true;
}

void BoardPn532Transport::prepare() {
    NRF_TWI0->SHORTS = 0;
    NRF_TWI0->EVENTS_ERROR = 0;
    NRF_TWI0->EVENTS_STOPPED = 0;
    NRF_TWI0->EVENTS_TXDSENT = 0;
    NRF_TWI0->EVENTS_RXDREADY = 0;
    NRF_TWI0->EVENTS_BB = 0;
    NRF_TWI0->EVENTS_SUSPENDED = 0;
    NRF_TWI0->ERRORSRC = NRF_TWI0->ERRORSRC;
    __DMB();
}

void BoardPn532Transport::reset_peripheral() {
    // If a slave holds SCL indefinitely, do not wait forever for STOPPED.
    // Disable the master to release its pins; init() can clear a stuck slave.
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Disabled;
    prepare();
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Enabled;
}

bool BoardPn532Transport::wait_event(volatile std::uint32_t& event,
                                    std::uint64_t deadline, bool check_error) {
    while (!event) {
        if ((check_error && NRF_TWI0->EVENTS_ERROR) || board_now_ms() >= deadline) return false;
        // Interrupts remain enabled, so the RTOS can preempt and advance time.
        board_delay_us(5);
    }
    return (!check_error || !NRF_TWI0->EVENTS_ERROR) && board_now_ms() < deadline;
}

bool BoardPn532Transport::stop(std::uint64_t deadline) {
    NRF_TWI0->SHORTS = 0;
    if (!NRF_TWI0->EVENTS_STOPPED) {
        // Resume before STOP if BB_SUSPEND is active. Keep these two writes
        // together so preemption cannot clock another complete byte meanwhile.
        const auto saved_primask = __get_PRIMASK();
        __disable_irq();
        NRF_TWI0->TASKS_RESUME = 1;
        NRF_TWI0->TASKS_STOP = 1;
        __set_PRIMASK(saved_primask);
    }
    if (!wait_event(NRF_TWI0->EVENTS_STOPPED, deadline, false)) {
        reset_peripheral();
        return false;
    }
    NRF_TWI0->EVENTS_ERROR = 0;
    NRF_TWI0->ERRORSRC = NRF_TWI0->ERRORSRC;
    return true;
}

bool BoardPn532Transport::write_frame(const std::uint8_t* data, std::size_t size,
                                      std::uint32_t timeout_ms) {
    if (!initialized_ || !data || size == 0 || size > 262 || timeout_ms == 0) return false;
    const auto deadline = board_now_ms() + timeout_ms;
    while (board_now_ms() < deadline) {
        prepare();
        NRF_TWI0->TXD = data[0];
        NRF_TWI0->TASKS_STARTTX = 1;
        bool retry_address = false;
        for (std::size_t i = 0; i < size; ++i) {
            if (!wait_event(NRF_TWI0->EVENTS_TXDSENT, deadline)) {
                retry_address = i == 0 && (NRF_TWI0->ERRORSRC & TWI_ERRORSRC_ANACK_Msk);
                if (!stop(deadline) || !retry_address) return false;
                break;
            }
            NRF_TWI0->EVENTS_TXDSENT = 0;
            if (i + 1 < size) NRF_TWI0->TXD = data[i + 1];
        }
        if (!retry_address) return stop(deadline);
        // PN532 can temporarily NACK its address after a previous exchange.
        // No data was accepted, so a bounded retry cannot duplicate a command.
        if (board_now_ms() + 1 >= deadline) return false;
        vTaskDelay(1);
    }
    return false;
}

bool BoardPn532Transport::next_byte(std::uint8_t& value, bool final_byte,
                                   std::uint64_t deadline) {
    NRF_TWI0->EVENTS_RXDREADY = 0;
    NRF_TWI0->EVENTS_SUSPENDED = 0;
    NRF_TWI0->SHORTS = final_byte ? TWI_SHORTS_BB_STOP_Msk : TWI_SHORTS_BB_SUSPEND_Msk;
    NRF_TWI0->TASKS_RESUME = 1;
    if (!wait_event(NRF_TWI0->EVENTS_RXDREADY, deadline)) return false;
    value = static_cast<std::uint8_t>(NRF_TWI0->RXD);
    return true;
}

Pn532ReadResult BoardPn532Transport::read_frame(std::uint8_t* data, std::size_t capacity,
                                               std::size_t& size, std::uint32_t timeout_ms) {
    size = 0;
    if (!initialized_ || !data || timeout_ms == 0) return Pn532ReadResult::IoError;
    if (capacity < 6) return Pn532ReadResult::Overflow;
    const auto deadline = board_now_ms() + timeout_ms;
    prepare();
    NRF_TWI0->SHORTS = TWI_SHORTS_BB_SUSPEND_Msk;
    NRF_TWI0->TASKS_STARTRX = 1;
    if (!wait_event(NRF_TWI0->EVENTS_RXDREADY, deadline)) {
        const bool not_ready = (NRF_TWI0->ERRORSRC & TWI_ERRORSRC_ANACK_Msk) != 0;
        const bool stopped = stop(deadline);
        return not_ready && stopped ? Pn532ReadResult::NotReady : Pn532ReadResult::IoError;
    }
    const auto status = static_cast<std::uint8_t>(NRF_TWI0->RXD);
    if (!(status & 1U)) {
        return stop(deadline) ? Pn532ReadResult::NotReady : Pn532ReadResult::IoError;
    }
    // Status and frame header are read without a STOP/repeated START. RX is
    // suspended at each byte while the CPU determines the remaining length.
    for (std::size_t i = 0; i < 5; ++i) {
        if (!next_byte(data[i], false, deadline)) {
            stop(deadline);
            return Pn532ReadResult::IoError;
        }
    }
    if (data[3] == 0xff && data[4] == 0xff) {
        // V1 commands do not need extended frames. STOP discards the remainder;
        // the portable driver's host ACK abort then resynchronizes the PN532.
        stop(deadline);
        return Pn532ReadResult::Overflow;
    }
    const bool ack_or_nack = (data[3] == 0 && data[4] == 0xff) ||
                             (data[3] == 0xff && data[4] == 0);
    const std::size_t total = ack_or_nack ? 6 : static_cast<std::size_t>(data[3]) + 7;
    if (total > capacity) {
        stop(deadline);
        return Pn532ReadResult::Overflow;
    }
    for (std::size_t i = 5; i < total; ++i) {
        if (!next_byte(data[i], i + 1 == total, deadline)) {
            stop(deadline);
            return Pn532ReadResult::IoError;
        }
    }
    // BB_STOP NACKs the known final byte. Wait for physical STOP before a new command.
    if (!stop(deadline)) return Pn532ReadResult::IoError;
    size = total;
    return Pn532ReadResult::Ready;
}

} // namespace baconzero
