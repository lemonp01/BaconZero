#include "pn532_hal.h"
bool board_pn_init(BoardPn532Transport *self);
static void board_pn_prepare(BoardPn532Transport *self);
static void board_pn_reset_peripheral(BoardPn532Transport *self);
static bool board_pn_wait_event(BoardPn532Transport *self, volatile uint32_t *event,
                                    uint64_t deadline, bool check_error);
static bool board_pn_stop(BoardPn532Transport *self, uint64_t deadline);
static bool board_pn_write_frame(BoardPn532Transport *self, const uint8_t* data, size_t size,
                                      uint32_t timeout_ms);
static bool board_pn_next_byte(BoardPn532Transport *self, uint8_t *value, bool final_byte,
                                   uint64_t deadline);
static Pn532ReadResult board_pn_read_frame(BoardPn532Transport *self, uint8_t* data, size_t capacity,
                                               size_t *size, uint32_t timeout_ms);
#include "platform.h"

#include "FreeRTOS.h"
#include "task.h"
#include "nrf.h"

// Nordic nRF52840 TWI master receive/STOP sequencing:
// https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/twi.html
// PN532 I2C frame atomicity: UM0701-02 section 6.2.4.

static bool valid_pin(int pin) { return pin >= 0 && pin < 48; }
static NRF_GPIO_Type* port(int pin) { return pin < 32 ? NRF_P0 : NRF_P1; }
static uint32_t mask(int pin) { return 1UL << ((unsigned)(pin) & 31U); }

static void level(int pin, bool high) {
    if (high) port(pin)->OUTSET = mask(pin);
    else port(pin)->OUTCLR = mask(pin);
}

static bool high(int pin) { return (port(pin)->IN & mask(pin)) != 0; }

static void i2c_pin(int pin, bool output) {
    port(pin)->PIN_CNF[(unsigned)(pin) & 31U] =
        ((output ? GPIO_PIN_CNF_DIR_Output : GPIO_PIN_CNF_DIR_Input) << GPIO_PIN_CNF_DIR_Pos) |
        (GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos) |
        (GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos) |
        (GPIO_PIN_CNF_DRIVE_S0D1 << GPIO_PIN_CNF_DRIVE_Pos);
}

static bool clock_released(int scl) {
    // This startup-only wait also works before the scheduler starts.
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        if (high(scl)) return true;
        board_delay_us(5);
    }
    return false;
}

static bool clear_bus(int sda, int scl) {
    // Recover a slave left mid-byte by an MCU reset, with at most nine clocks.
    level(sda, true);
    level(scl, true);
    i2c_pin(sda,false);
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
    i2c_pin(sda,false);
    i2c_pin(scl,false);
    return released && high(sda) && high(scl);
}

static uint64_t clock_now(void *context) { (void)context;return board_now_ms(); }

static void clock_sleep(void *context,uint32_t milliseconds) {
    (void)context;if (!milliseconds) return;
    TickType_t ticks = pdMS_TO_TICKS(milliseconds);
    vTaskDelay(ticks ? ticks : 1);
}

bool board_pn_init(BoardPn532Transport *self) {
    self->initialized_ = false;
    if (!valid_pin(self->sda_pin_) || !valid_pin(self->scl_pin_) || self->sda_pin_ == self->scl_pin_ ||
        (self->reset_pin_ != -1 && (!valid_pin(self->reset_pin_) || self->reset_pin_ == self->sda_pin_ ||
                              self->reset_pin_ == self->scl_pin_))) return false;
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Disabled;
    if (self->reset_pin_ >= 0) {
        level(self->reset_pin_, false);
        port(self->reset_pin_)->PIN_CNF[(unsigned)(self->reset_pin_) & 31U] =
            (GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos) |
            (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos);
        board_delay_us(5000);
        level(self->reset_pin_, true);
        board_delay_us(50000);
    }
    if (!clear_bus(self->sda_pin_, self->scl_pin_)) return false;
    NRF_TWI0->PSEL.SDA = (uint32_t)(self->sda_pin_);
    NRF_TWI0->PSEL.SCL = (uint32_t)(self->scl_pin_);
    NRF_TWI0->FREQUENCY = TWI_FREQUENCY_FREQUENCY_K100;
    NRF_TWI0->ADDRESS = PN532_I2C_ADDRESS;
    NRF_TWI0->INTENCLR = 0xffffffffUL;
    board_pn_prepare(self);
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Enabled;
    self->initialized_ = true;
    return true;
}

static void board_pn_prepare(BoardPn532Transport *self) {(void)self;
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

static void board_pn_reset_peripheral(BoardPn532Transport *self) {
    // If a slave holds SCL indefinitely, do not wait forever for STOPPED.
    // Disable the master to release its pins; board_pn_init(self) can clear a stuck slave.
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Disabled;
    board_pn_prepare(self);
    NRF_TWI0->ENABLE = TWI_ENABLE_ENABLE_Enabled;
}

static bool board_pn_wait_event(BoardPn532Transport *self, volatile uint32_t *event,
                                    uint64_t deadline, bool check_error) {
    (void)self;while (!(*event)) {
        if ((check_error && NRF_TWI0->EVENTS_ERROR) || board_now_ms() >= deadline) return false;
        // Interrupts remain enabled, so the RTOS can preempt and advance time.
        board_delay_us(5);
    }
    return (!check_error || !NRF_TWI0->EVENTS_ERROR) && board_now_ms() < deadline;
}

static bool board_pn_stop(BoardPn532Transport *self, uint64_t deadline) {
    NRF_TWI0->SHORTS = 0;
    if (!NRF_TWI0->EVENTS_STOPPED) {
        // Resume before STOP if BB_SUSPEND is active. Keep these two writes
        // together so preemption cannot clock another complete byte meanwhile.
        const uint32_t saved_primask = __get_PRIMASK();
        __disable_irq();
        NRF_TWI0->TASKS_RESUME = 1;
        NRF_TWI0->TASKS_STOP = 1;
        __set_PRIMASK(saved_primask);
    }
    if (!board_pn_wait_event(self, &NRF_TWI0->EVENTS_STOPPED, deadline, false)) {
        board_pn_reset_peripheral(self);
        return false;
    }
    NRF_TWI0->EVENTS_ERROR = 0;
    NRF_TWI0->ERRORSRC = NRF_TWI0->ERRORSRC;
    return true;
}

static bool board_pn_write_frame(BoardPn532Transport *self, const uint8_t* data, size_t size,
                                      uint32_t timeout_ms) {
    if (!self->initialized_ || !data || size == 0 || size > 262 || timeout_ms == 0) return false;
    const uint64_t deadline = board_now_ms() + timeout_ms;
    while (board_now_ms() < deadline) {
        board_pn_prepare(self);
        NRF_TWI0->TXD = data[0];
        NRF_TWI0->TASKS_STARTTX = 1;
        bool retry_address = false;
        for (size_t i = 0; i < size; ++i) {
            if (!board_pn_wait_event(self, &NRF_TWI0->EVENTS_TXDSENT, deadline,true)) {
                retry_address = i == 0 && (NRF_TWI0->ERRORSRC & TWI_ERRORSRC_ANACK_Msk);
                if (!board_pn_stop(self, deadline) || !retry_address) return false;
                break;
            }
            NRF_TWI0->EVENTS_TXDSENT = 0;
            if (i + 1 < size) NRF_TWI0->TXD = data[i + 1];
        }
        if (!retry_address) return board_pn_stop(self, deadline);
        // PN532 can temporarily NACK its address after a previous exchange.
        // No data was accepted, so a bounded retry cannot duplicate a command.
        if (board_now_ms() + 1 >= deadline) return false;
        vTaskDelay(1);
    }
    return false;
}

static bool board_pn_next_byte(BoardPn532Transport *self, uint8_t *value, bool final_byte,
                                   uint64_t deadline) {
    NRF_TWI0->EVENTS_RXDREADY = 0;
    NRF_TWI0->EVENTS_SUSPENDED = 0;
    NRF_TWI0->SHORTS = final_byte ? TWI_SHORTS_BB_STOP_Msk : TWI_SHORTS_BB_SUSPEND_Msk;
    NRF_TWI0->TASKS_RESUME = 1;
    if (!board_pn_wait_event(self, &NRF_TWI0->EVENTS_RXDREADY, deadline,true)) return false;
    (*value) = (uint8_t)(NRF_TWI0->RXD);
    return true;
}

static Pn532ReadResult board_pn_read_frame(BoardPn532Transport *self, uint8_t* data, size_t capacity,
                                               size_t *size, uint32_t timeout_ms) {
    (*size) = 0;
    if (!self->initialized_ || !data || timeout_ms == 0) return Pn532ReadResult_IoError;
    if (capacity < 6) return Pn532ReadResult_Overflow;
    const uint64_t deadline = board_now_ms() + timeout_ms;
    board_pn_prepare(self);
    NRF_TWI0->SHORTS = TWI_SHORTS_BB_SUSPEND_Msk;
    NRF_TWI0->TASKS_STARTRX = 1;
    if (!board_pn_wait_event(self, &NRF_TWI0->EVENTS_RXDREADY, deadline,true)) {
        const bool not_ready = (NRF_TWI0->ERRORSRC & TWI_ERRORSRC_ANACK_Msk) != 0;
        const bool stopped = board_pn_stop(self, deadline);
        return not_ready && stopped ? Pn532ReadResult_NotReady : Pn532ReadResult_IoError;
    }
    const uint32_t status = (uint8_t)(NRF_TWI0->RXD);
    if (!(status & 1U)) {
        return board_pn_stop(self, deadline) ? Pn532ReadResult_NotReady : Pn532ReadResult_IoError;
    }
    // Status and frame header are read without a STOP/repeated START. RX is
    // suspended at each byte while the CPU determines the remaining length.
    for (size_t i = 0; i < 5; ++i) {
        if (!board_pn_next_byte(self, &data[i], false, deadline)) {
            board_pn_stop(self, deadline);
            return Pn532ReadResult_IoError;
        }
    }
    if (data[3] == 0xff && data[4] == 0xff) {
        // V1 commands do not need extended frames. STOP discards the remainder;
        // the portable driver's host ACK abort then resynchronizes the PN532.
        board_pn_stop(self, deadline);
        return Pn532ReadResult_Overflow;
    }
    const bool ack_or_nack = (data[3] == 0 && data[4] == 0xff) ||
                             (data[3] == 0xff && data[4] == 0);
    const size_t total = ack_or_nack ? 6 : (size_t)(data[3]) + 7;
    if (total > capacity) {
        board_pn_stop(self, deadline);
        return Pn532ReadResult_Overflow;
    }
    for (size_t i = 5; i < total; ++i) {
        if (!board_pn_next_byte(self, &data[i], i + 1 == total, deadline)) {
            board_pn_stop(self, deadline);
            return Pn532ReadResult_IoError;
        }
    }
    // BB_STOP NACKs the known final byte. Wait for physical STOP before a new command.
    if (!board_pn_stop(self, deadline)) return Pn532ReadResult_IoError;
    (*size) = total;
    return Pn532ReadResult_Ready;
}

static bool pn_write(void *ctx,const uint8_t *data,size_t n,uint32_t t){return board_pn_write_frame(ctx,data,n,t);}
static Pn532ReadResult pn_read(void *ctx,uint8_t *data,size_t n,size_t *used,uint32_t t){return board_pn_read_frame(ctx,data,n,used,t);}
Pn532Transport board_pn_transport(BoardPn532Transport *s){return (Pn532Transport){s,pn_write,pn_read};}
Pn532Clock board_pn_clock(void){return (Pn532Clock){NULL,clock_now,clock_sleep};}
