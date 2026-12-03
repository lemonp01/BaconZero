#include <string.h>
#include "baconzero/nrf24.h"

// Nordic nRF24L01+ Product Specification v1.0, sections 6-9.
// https://docs-be.nordicsemi.com/bundle/nRF24L01P_PS_v1.0/raw/resource/enus/nRF24L01P_PS_v1.0.pdf

static const uint8_t kConfig = 0x00;
static const uint8_t kStatus = 0x07;
static const uint8_t kFlushTx = 0xE1;
static const uint8_t kFlushRx = 0xE2;
static const uint8_t kTxDone = 0x20;
static const uint8_t kMaxRetry = 0x10;
static const uint8_t kPowerDown = 0x0C;
static const uint8_t kStandby = 0x0E;
static const uint8_t kReceive = 0x0F;
static bool valid_timeout(uint32_t value) { return value > 0 && value <= 60000; }

const char* nrf24_error_name(Nrf24Error error) {
    switch (error) {
    case Nrf24Error_none: return "ok";
    case Nrf24Error_invalid_argument: return "invalid argument";
    case Nrf24Error_not_initialized: return "nRF24 not initialized";
    case Nrf24Error_io: return "nRF24 transport error";
    case Nrf24Error_timeout: return "nRF24 timeout";
    case Nrf24Error_device_not_found: return "nRF24 not found";
    case Nrf24Error_malformed_packet: return "invalid nRF24 packet envelope";
    case Nrf24Error_max_retries: return "nRF24 maximum retries reached";
    }
    return "unknown nRF24 error";
}

static Nrf24Error nrf24_command(Nrf24 *self, uint8_t value, uint8_t* status) {
    uint8_t rx = 0;
    if (!self->transport_.transfer(self->transport_.context, &value, &rx, 1)) return Nrf24Error_io;
    if (status) *status = rx;
    return Nrf24Error_none;
}

static Nrf24Error nrf24_write_register(Nrf24 *self, uint8_t address, uint8_t value) {
    const uint8_t tx[] = {(uint8_t)(0x20 | address), value};
    uint8_t rx[2] = {0};
    return self->transport_.transfer(self->transport_.context, tx, rx, sizeof(tx)) ? Nrf24Error_none : Nrf24Error_io;
}

static Nrf24Error nrf24_read_register(Nrf24 *self, uint8_t address, uint8_t *value) {
    const uint8_t tx[] = {address, 0xFF};
    uint8_t rx[2] = {0};
    if (!self->transport_.transfer(self->transport_.context, tx, rx, sizeof(tx))) return Nrf24Error_io;
    (*value) = rx[1];
    return Nrf24Error_none;
}

static Nrf24Error nrf24_standby(Nrf24 *self) {
    if (!self->transport_.set_ce(self->transport_.context, false)) return Nrf24Error_io;
    return nrf24_write_register(self, kConfig, kStandby);
}

static Nrf24Error nrf24_finish(Nrf24 *self, Nrf24Error result, bool receive_fifo) {
    Nrf24Error error = nrf24_standby(self);
    if (error == Nrf24Error_none) error = nrf24_command(self, receive_fifo ? kFlushRx : kFlushTx, NULL);
    if (error == Nrf24Error_none) error = nrf24_write_register(self, kStatus, 0x70);
    if (error != Nrf24Error_none) {
        self->initialized_ = false;
        return error;
    }
    return result;
}

Nrf24Error nrf24_begin(Nrf24 *self, uint8_t channel, const uint8_t *address) {
    if (channel > 125) return Nrf24Error_invalid_argument;
    self->initialized_ = false;
    self->sleeping_ = false;
    if (!self->transport_.set_ce(self->transport_.context, false)) return Nrf24Error_io;
    // VDD startup can take 100 ms. Also safe when reinitializing an active module.
    self->transport_.sleep_ms(self->transport_.context, 100);
    const uint8_t settings[][2] = {
        {kConfig, kPowerDown}, {0x01, 0x00}, {0x02, 0x01}, {0x03, 0x03},
        {0x04, 0x00}, {0x05, channel}, {0x06, 0x06}, {0x11, 32},
        {0x1C, 0x00}, {0x1D, 0x00}, {kStatus, 0x70},
    };
    for (size_t i=0;i<BZ_COUNT(settings);++i) {
        const uint8_t *setting=settings[i];
        const Nrf24Error error = nrf24_write_register(self, setting[0], setting[1]);
        if (error != Nrf24Error_none) return error;
    }
    Nrf24Error error = nrf24_command(self, kFlushTx, NULL);
    if (error == Nrf24Error_none) error = nrf24_command(self, kFlushRx, NULL);
    if (error != Nrf24Error_none) return error;
    // No device ID exists. Verify writable registers to reject absent/floating SPI.
    for (size_t i=0;i<BZ_COUNT(settings);++i) {
        const uint8_t *setting=settings[i];
        if (setting[0] == kStatus) continue; // Write-one-to-clear status.
        uint8_t value = 0;
        error = nrf24_read_register(self, setting[0], &value);
        if (error != Nrf24Error_none) return error;
        if (value != setting[1]) return Nrf24Error_device_not_found;
    }
    self->initialized_ = true;
    self->sleeping_ = true;
    self->channel_ = channel;
    error = nrf24_set_address(self, address);
    if (error == Nrf24Error_none) error = nrf24_wake(self);
    if (error != Nrf24Error_none) self->initialized_ = false;
    return error;
}

Nrf24Error nrf24_set_channel(Nrf24 *self, uint8_t channel) {
    if (channel > 125) return Nrf24Error_invalid_argument;
    if (!self->initialized_) return Nrf24Error_not_initialized;
    if (!self->transport_.set_ce(self->transport_.context, false)) return Nrf24Error_io;
    const Nrf24Error error = nrf24_write_register(self, 0x05, channel);
    if (error != Nrf24Error_none) {
        self->initialized_ = false;
        return error;
    }
    self->channel_ = channel;
    return Nrf24Error_none;
}

Nrf24Error nrf24_set_address(Nrf24 *self, const uint8_t *address) {
    if (!self->initialized_) return Nrf24Error_not_initialized;
    if (!self->transport_.set_ce(self->transport_.context, false)) return Nrf24Error_io;
    uint8_t tx[6] = {0};
    uint8_t rx[6] = {0};
    memcpy(tx+1,address,5);
    // Multi-byte addresses are transferred least-significant byte first.
    for (unsigned i=0;i<2;++i) {
        const uint8_t reg=i?0x10:0x0a;
        tx[0] = (uint8_t)(0x20 | reg);
        if (!self->transport_.transfer(self->transport_.context, tx, rx, BZ_COUNT(tx))) {
            self->initialized_ = false;
            return Nrf24Error_io;
        }
    }
    memcpy(self->address_,address,5);
    return Nrf24Error_none;
}

Nrf24Error nrf24_transmit(Nrf24 *self, const uint8_t* data, size_t size,
                         uint32_t timeout_ms) {
    if (!data || size == 0 || size > NRF24_MAX_PAYLOAD ||
        !valid_timeout(timeout_ms)) return Nrf24Error_invalid_argument;
    if (!self->initialized_) return Nrf24Error_not_initialized;
    Nrf24Error error = nrf24_wake(self);
    if (error == Nrf24Error_none) error = nrf24_standby(self);
    if (error == Nrf24Error_none) error = nrf24_command(self, kFlushTx, NULL);
    if (error == Nrf24Error_none) error = nrf24_write_register(self, kStatus, 0x70);
    if (error != Nrf24Error_none) return nrf24_finish(self, error, false);
    uint8_t tx[33] = {0};
    uint8_t rx[33] = {0};
    tx[0] = 0xA0; // W_TX_PAYLOAD (static 32-byte envelope).
    tx[1] = (uint8_t)(size);
    memcpy(tx+2,data,size);
    if (!self->transport_.transfer(self->transport_.context, tx, rx, BZ_COUNT(tx))) {
        return nrf24_finish(self, Nrf24Error_io, false);
    }
    if (!self->transport_.set_ce(self->transport_.context, true)) return nrf24_finish(self, Nrf24Error_io, false);
    self->transport_.delay_us(self->transport_.context, 15); // Minimum CE pulse is 10 us.
    if (!self->transport_.set_ce(self->transport_.context, false)) return nrf24_finish(self, Nrf24Error_io, false);
    const uint64_t start = self->transport_.now_ms(self->transport_.context);
    do {
        uint8_t status = 0;
        error = nrf24_command(self, 0xFF, &status);
        if (error != Nrf24Error_none) return nrf24_finish(self, error, false);
        if (status & kMaxRetry) return nrf24_finish(self, Nrf24Error_max_retries, false);
        if (status & kTxDone) return nrf24_finish(self, Nrf24Error_none, false);
        self->transport_.sleep_ms(self->transport_.context, 1);
    } while (self->transport_.now_ms(self->transport_.context) - start < timeout_ms);
    return nrf24_finish(self, Nrf24Error_timeout, false);
}

Nrf24Error nrf24_receive(Nrf24 *self, Nrf24Packet *packet, uint32_t timeout_ms) {
    *packet = (Nrf24Packet){0};
    if (!valid_timeout(timeout_ms)) return Nrf24Error_invalid_argument;
    if (!self->initialized_) return Nrf24Error_not_initialized;
    Nrf24Error error = nrf24_wake(self);
    if (error == Nrf24Error_none) error = nrf24_standby(self);
    if (error == Nrf24Error_none) error = nrf24_command(self, kFlushRx, NULL);
    if (error == Nrf24Error_none) error = nrf24_write_register(self, kStatus, 0x70);
    if (error == Nrf24Error_none) error = nrf24_write_register(self, kConfig, kReceive);
    if (error != Nrf24Error_none) return nrf24_finish(self, error, true);
    if (!self->transport_.set_ce(self->transport_.context, true)) return nrf24_finish(self, Nrf24Error_io, true);
    const uint64_t start = self->transport_.now_ms(self->transport_.context);
    do {
        uint8_t fifo = 0;
        error = nrf24_read_register(self, 0x17, &fifo);
        if (error != Nrf24Error_none) return nrf24_finish(self, error, true);
        if (!(fifo & 0x01)) {
            if (!self->transport_.set_ce(self->transport_.context, false)) return nrf24_finish(self, Nrf24Error_io, true);
            uint8_t tx[33] = {0};
            uint8_t rx[33] = {0};
            tx[0] = 0x61; // R_RX_PAYLOAD: 32 static bytes, includes envelope length.
            if (!self->transport_.transfer(self->transport_.context, tx, rx, BZ_COUNT(tx))) {
                return nrf24_finish(self, Nrf24Error_io, true);
            }
            const uint8_t length = rx[1];
            if (length == 0 || length > NRF24_MAX_PAYLOAD) {
                return nrf24_finish(self, Nrf24Error_malformed_packet, true);
            }
            Nrf24Packet decoded = {0};
            decoded.size = length;
            memcpy(decoded.data,rx+2,length);
            error = nrf24_finish(self, Nrf24Error_none, true);
            if (error == Nrf24Error_none) (*packet) = decoded;
            return error;
        }
        self->transport_.sleep_ms(self->transport_.context, 1);
    } while (self->transport_.now_ms(self->transport_.context) - start < timeout_ms);
    return nrf24_finish(self, Nrf24Error_timeout, true);
}

Nrf24Error nrf24_activity(Nrf24 *self, uint8_t samples, ActivityScan *result) {
    if (!result) return Nrf24Error_invalid_argument;
    *result = (ActivityScan){0};
    if (!samples || samples > ACTIVITY_MAX_SAMPLES) return Nrf24Error_invalid_argument;
    if (!self->initialized_) return Nrf24Error_not_initialized;

    ActivityScan scan = {0};
    const bool was_sleeping = self->sleeping_;
    const uint8_t saved_channel = self->channel_;
    const uint64_t started = self->transport_.now_ms(self->transport_.context);
    Nrf24Error error = self->transport_.set_ce(self->transport_.context, false)
        ? Nrf24Error_none : Nrf24Error_io;
    /* Set RX mode before ever asserting CE. Auto-ACK must stay disabled:
     * even a valid packet addressed to us must not cause a transmission. */
    if (error == Nrf24Error_none) error = nrf24_write_register(self, kConfig, kReceive);
    if (error == Nrf24Error_none) error = nrf24_write_register(self, 0x01, 0);
    uint8_t config = 0, auto_ack = 0;
    if (error == Nrf24Error_none) error = nrf24_read_register(self, kConfig, &config);
    if (error == Nrf24Error_none) error = nrf24_read_register(self, 0x01, &auto_ack);
    if (error == Nrf24Error_none && (config != kReceive || auto_ack != 0)) error = Nrf24Error_io;
    if (error == Nrf24Error_none && was_sleeping) self->transport_.sleep_ms(self->transport_.context, 2);

    for (unsigned pass = 0; pass < samples && error == Nrf24Error_none; ++pass) {
        for (unsigned channel = 0; channel < ACTIVITY_CHANNELS; ++channel) {
            if (self->transport_.now_ms(self->transport_.context) - started >= 5000) {
                error = Nrf24Error_timeout;
                break;
            }
            error = nrf24_write_register(self, 0x05, (uint8_t)channel);
            if (error == Nrf24Error_none) error = nrf24_command(self, kFlushRx, NULL);
            if (error == Nrf24Error_none && !self->transport_.set_ce(self->transport_.context, true))
                error = Nrf24Error_io;
            if (error != Nrf24Error_none) break;
            /* Specification 6.4: RX settling + AGC needs at least 130+40 us.
             * Explicit delay guarantees this even at an RTOS tick boundary;
             * the subsequent sleep yields to console/button tasks. */
            self->transport_.delay_us(self->transport_.context, 200);
            self->transport_.sleep_ms(self->transport_.context, 1);
            if (!self->transport_.set_ce(self->transport_.context, false)) {
                error = Nrf24Error_io;
                break;
            }
            uint8_t rpd = 0;
            error = nrf24_read_register(self, 0x09, &rpd); // Latched at end of RX.
            if (error == Nrf24Error_none && rpd > 1) error = Nrf24Error_io;
            if (error != Nrf24Error_none) break;
            scan.hits[channel] += rpd;
            if (self->transport_.now_ms(self->transport_.context) - started >= 5000) {
                error = Nrf24Error_timeout;
                break;
            }
        }
    }

    /* Best-effort shutdown on every exit. Power down in RX mode first, so a
     * failed CE deassertion cannot start TX when restoring the normal profile. */
    bool cleaned = self->transport_.set_ce(self->transport_.context, false);
    if (nrf24_write_register(self, kConfig, 0x0D) != Nrf24Error_none) cleaned = false;
    if (nrf24_write_register(self, 0x05, saved_channel) != Nrf24Error_none) cleaned = false;
    if (nrf24_command(self, kFlushRx, NULL) != Nrf24Error_none) cleaned = false;
    if (nrf24_write_register(self, kStatus, 0x70) != Nrf24Error_none) cleaned = false;
    if (cleaned) {
        if (nrf24_write_register(self, kConfig, was_sleeping ? kPowerDown : kStandby) != Nrf24Error_none)
            cleaned = false;
        else if (!was_sleeping) self->transport_.sleep_ms(self->transport_.context, 2);
    }
    if (!cleaned) error = Nrf24Error_io;
    if (error == Nrf24Error_io) self->initialized_ = false;
    if (error == Nrf24Error_none) {
        scan.samples = samples;
        *result = scan;
    }
    return error;
}

Nrf24Error nrf24_sleep(Nrf24 *self) {
    if (!self->initialized_) return Nrf24Error_not_initialized;
    if (!self->transport_.set_ce(self->transport_.context, false)) return Nrf24Error_io;
    const Nrf24Error error = nrf24_write_register(self, kConfig, kPowerDown);
    if (error == Nrf24Error_none) self->sleeping_ = true;
    return error;
}

Nrf24Error nrf24_wake(Nrf24 *self) {
    if (!self->initialized_) return Nrf24Error_not_initialized;
    if (!self->sleeping_) return Nrf24Error_none;
    const Nrf24Error error = nrf24_standby(self);
    if (error != Nrf24Error_none) return error;
    self->transport_.sleep_ms(self->transport_.context, 2); // Power-down -> standby-I maximum is 1.5 ms.
    self->sleeping_ = false;
    return Nrf24Error_none;
}

void nrf24_init(Nrf24 *self,Nrf24Transport transport){*self=(Nrf24){0};self->transport_=transport;}
const uint8_t nrf24_default_address[5]={'B','A','C','O','N'};
