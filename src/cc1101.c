#include <string.h>
#include "baconzero/cc1101.h"

// Register definitions, equations and state handling:
// Texas Instruments CC1101 SWRS061, sections 10, 12-15, 17, 19-24, 29.
// https://www.ti.com/lit/ds/symlink/cc1101.pdf

static const uint8_t kIdle = 0x01;
static const uint8_t kRxOverflow = 0x11;
static const uint8_t kTxUnderflow = 0x16;
static const uint8_t kSrx = 0x34;
static const uint8_t kStx = 0x35;
static const uint8_t kSidle = 0x36;
static const uint8_t kSpwd = 0x39;
static const uint8_t kSfrx = 0x3A;
static const uint8_t kSftx = 0x3B;
static const uint8_t kSnop = 0x3D;
static const uint8_t kMarcstate = 0x35;
static const uint8_t kTxbytes = 0x3A;
static const uint8_t kRxbytes = 0x3B;
static const uint32_t kStateTimeoutMs = 50;

typedef struct Setting { uint8_t address; uint8_t value; } Setting;
static const Setting kPacketProfile[] = {
    {0x00, 0x2F}, {0x01, 0x2E}, {0x02, 0x2F}, // Disable GDO clock output.
    {0x03, 0x47}, // ADC retention for the narrow RX bandwidth after sleep.
    {0x04, 0xD3}, {0x05, 0x91}, {0x06, 61},
    {0x07, 0x04}, // Append RSSI/LQI/CRC status, no address filter.
    {0x08, 0x05}, // Variable length, CRC enabled, no whitening.
    {0x09, 0x00}, {0x0A, 0x00},
    {0x0B, 0x06}, {0x0C, 0x00}, // 152.34 kHz intermediate frequency.
    {0x10, 0xCA}, {0x11, 0x83}, // BW=101.56 kHz; rate=38.38 kbit/s.
    {0x12, 0x03}, {0x13, 0x22}, {0x14, 0xF8},
    {0x15, 0x35}, // Deviation=20.63 kHz.
    {0x16, 0x07}, {0x17, 0x00}, // End RX/TX in IDLE; explicit listen windows.
    {0x18, 0x18}, // Auto calibrate on IDLE -> RX/TX.
    {0x19, 0x16}, {0x1A, 0x6C},
    {0x1B, 0x43}, {0x1C, 0x40}, {0x1D, 0x91},
    {0x21, 0x56}, {0x22, 0x10},
    {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F},
    {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09},
};

static bool valid_timeout(uint32_t value) { return value > 0 && value <= 60000; }

const char* cc1101_error_name(Cc1101Error error) {
    switch (error) {
    case Cc1101Error_none: return "ok";
    case Cc1101Error_invalid_argument: return "invalid argument";
    case Cc1101Error_not_initialized: return "radio not initialized";
    case Cc1101Error_io: return "radio transport error";
    case Cc1101Error_timeout: return "radio timeout";
    case Cc1101Error_device_not_found: return "CC1101 not found";
    case Cc1101Error_overflow: return "radio FIFO error";
    case Cc1101Error_crc_mismatch: return "packet CRC mismatch";
    }
    return "unknown radio error";
}

bool cc1101_valid_frequency(uint32_t hz) {
    return (hz >= 300000000 && hz <= 348000000) ||
           (hz >= 387000000 && hz <= 464000000) ||
           (hz >= 779000000 && hz <= 928000000);
}

static Cc1101Error cc1101_strobe(Cc1101 *self, uint8_t command) {
    uint8_t result = 0;
    return self->transport_.transfer(self->transport_.context, &command, &result, 1) ? Cc1101Error_none
                                                    : Cc1101Error_io;
}

static Cc1101Error cc1101_write_register(Cc1101 *self, uint8_t address, uint8_t value) {
    const uint8_t tx[] = {address, value};
    uint8_t rx[2] = {0};
    return self->transport_.transfer(self->transport_.context, tx, rx, sizeof(tx)) ? Cc1101Error_none
                                                  : Cc1101Error_io;
}

static Cc1101Error cc1101_read_status(Cc1101 *self, uint8_t address, uint8_t *value) {
    // Status-register reads MUST set both READ and BURST (not a command strobe).
    const uint8_t tx[] = {(uint8_t)(address | 0xC0), 0};
    uint8_t rx[2] = {0};
    if (!self->transport_.transfer(self->transport_.context, tx, rx, sizeof(tx))) return Cc1101Error_io;
    (*value) = rx[1];
    return Cc1101Error_none;
}

static Cc1101Error cc1101_stable_status(Cc1101 *self, uint8_t address, uint8_t *value) {
    // TI SPI synchronization erratum: do not trust a single changing status read.
    uint8_t previous = 0;
    Cc1101Error error = cc1101_read_status(self, address, &previous);
    if (error != Cc1101Error_none) return error;
    for (unsigned i = 0; i < 8; ++i) {
        error = cc1101_read_status(self, address, value);
        if (error != Cc1101Error_none) return error;
        if (previous == (*value)) return Cc1101Error_none;
        previous = (*value);
    }
    return Cc1101Error_timeout;
}

static Cc1101Error cc1101_idle(Cc1101 *self) {
    Cc1101Error error = cc1101_strobe(self, kSidle);
    if (error != Cc1101Error_none) return error;
    const uint64_t start = self->transport_.now_ms(self->transport_.context);
    do {
        uint8_t state = 0;
        error = cc1101_stable_status(self, kMarcstate, &state);
        if (error != Cc1101Error_none) return error;
        if ((state & 0x1F) == kIdle) return Cc1101Error_none;
        self->transport_.sleep_ms(self->transport_.context, 1);
    } while (self->transport_.now_ms(self->transport_.context) - start < kStateTimeoutMs);
    return Cc1101Error_timeout;
}

static Cc1101Error cc1101_finish(Cc1101 *self, Cc1101Error result, bool receive_fifo) {
    // FIFO flush strobes are valid only in IDLE or their respective error state.
    Cc1101Error error = cc1101_idle(self);
    if (error == Cc1101Error_none) error = cc1101_strobe(self, receive_fifo ? kSfrx : kSftx);
    if (error != Cc1101Error_none) {
        self->initialized_ = false; // State is unknown; require cc1101_begin(self) to recover.
        return error;
    }
    return result;
}

Cc1101Error cc1101_begin(Cc1101 *self, uint32_t hz) {
    if (!cc1101_valid_frequency(hz)) return Cc1101Error_invalid_argument;
    self->initialized_ = false;
    self->sleeping_ = false;
    self->frequency_hz_ = 0;
    if (!self->transport_.reset(self->transport_.context)) return Cc1101Error_io;
    uint8_t part = 0xFF;
    uint8_t version = 0xFF;
    Cc1101Error error = cc1101_read_status(self, 0x30, &part);
    if (error == Cc1101Error_none) error = cc1101_read_status(self, 0x31, &version);
    if (error != Cc1101Error_none) return error;
    if (part != 0 || version == 0 || version == 0xFF) {
        return Cc1101Error_device_not_found;
    }
    error = cc1101_idle(self);
    if (error != Cc1101Error_none) return error;
    for (size_t i=0;i<BZ_COUNT(kPacketProfile);++i) {
        const Setting setting=kPacketProfile[i];
        error = cc1101_write_register(self, setting.address, setting.value);
        if (error != Cc1101Error_none) return error;
    }
    self->initialized_ = true;
    error = cc1101_set_frequency(self, hz);
    if (error != Cc1101Error_none) self->initialized_ = false;
    return error;
}

Cc1101Error cc1101_set_frequency(Cc1101 *self, uint32_t hz) {
    if (!cc1101_valid_frequency(hz)) return Cc1101Error_invalid_argument;
    if (!self->initialized_) return Cc1101Error_not_initialized;
    Cc1101Error error = cc1101_wake(self);
    if (error == Cc1101Error_none) error = cc1101_idle(self);
    if (error != Cc1101Error_none) return error;
    const uint32_t word = (uint32_t)(
        ((uint64_t)(hz) * 65536 + 13000000) / 26000000);
    const uint8_t tx[] = {0x4D, (uint8_t)(word >> 16),
                             (uint8_t)(word >> 8),
                             (uint8_t)(word)};
    uint8_t rx[4] = {0};
    // Nominal 0 dBm entries for the nearest reference band, TI Table 39.
    // Actual power depends on the matching network and requires measurement.
    const uint8_t pa = hz < 350000000 ? 0x51 : hz < 500000000 ? 0x60
                                             : hz < 900000000 ? 0x50 : 0x8E;
    if (!self->transport_.transfer(self->transport_.context, tx, rx, sizeof(tx))) error = Cc1101Error_io;
    if (error == Cc1101Error_none) error = cc1101_write_register(self, 0x3E, pa);
    if (error != Cc1101Error_none) {
        self->initialized_ = false;
        return error;
    }
    self->frequency_hz_ = hz;
    return Cc1101Error_none;
}

Cc1101Error cc1101_transmit(Cc1101 *self, const uint8_t* data, size_t size,
                           uint32_t timeout_ms) {
    if (!data || size == 0 || size > CC1101_MAX_PAYLOAD ||
        !valid_timeout(timeout_ms)) return Cc1101Error_invalid_argument;
    if (!self->initialized_) return Cc1101Error_not_initialized;
    Cc1101Error error = cc1101_wake(self);
    if (error == Cc1101Error_none) error = cc1101_idle(self);
    if (error == Cc1101Error_none) error = cc1101_strobe(self, kSftx);
    if (error != Cc1101Error_none) return cc1101_finish(self, error, false);

    uint8_t tx[CC1101_MAX_PAYLOAD + 2] = {0};
    uint8_t rx[CC1101_MAX_PAYLOAD + 2] = {0};
    tx[0] = 0x7F; // FIFO burst write.
    tx[1] = (uint8_t)(size);
    memcpy(tx+2,data,size);
    if (!self->transport_.transfer(self->transport_.context, tx, rx, size + 2)) {
        return cc1101_finish(self, Cc1101Error_io, false);
    }
    error = cc1101_strobe(self, kStx);
    if (error != Cc1101Error_none) return cc1101_finish(self, error, false);
    const uint64_t start = self->transport_.now_ms(self->transport_.context);
    do {
        uint8_t state = 0;
        uint8_t bytes = 0;
        error = cc1101_stable_status(self, kMarcstate, &state);
        if (error == Cc1101Error_none) error = cc1101_stable_status(self, kTxbytes, &bytes);
        if (error != Cc1101Error_none) return cc1101_finish(self, error, false);
        if ((bytes & 0x80) || (state & 0x1F) == kTxUnderflow) {
            return cc1101_finish(self, Cc1101Error_overflow, false);
        }
        if ((state & 0x1F) == kIdle && bytes == 0) {
            return cc1101_finish(self, Cc1101Error_none, false);
        }
        self->transport_.sleep_ms(self->transport_.context, 1);
    } while (self->transport_.now_ms(self->transport_.context) - start < timeout_ms);
    return cc1101_finish(self, Cc1101Error_timeout, false);
}

Cc1101Error cc1101_receive(Cc1101 *self, Cc1101Packet *packet, uint32_t timeout_ms) {
    *packet = (Cc1101Packet){0};
    if (!valid_timeout(timeout_ms)) return Cc1101Error_invalid_argument;
    if (!self->initialized_) return Cc1101Error_not_initialized;
    Cc1101Error error = cc1101_wake(self);
    if (error == Cc1101Error_none) error = cc1101_idle(self);
    if (error == Cc1101Error_none) error = cc1101_strobe(self, kSfrx);
    if (error == Cc1101Error_none) error = cc1101_strobe(self, kSrx);
    if (error != Cc1101Error_none) return cc1101_finish(self, error, true);
    const uint64_t start = self->transport_.now_ms(self->transport_.context);
    do {
        uint8_t state = 0;
        uint8_t bytes = 0;
        error = cc1101_stable_status(self, kMarcstate, &state);
        if (error == Cc1101Error_none) error = cc1101_stable_status(self, kRxbytes, &bytes);
        if (error != Cc1101Error_none) return cc1101_finish(self, error, true);
        if ((bytes & 0x80) || (state & 0x1F) == kRxOverflow) {
            return cc1101_finish(self, Cc1101Error_overflow, true);
        }
        // RXOFF_MODE=IDLE means the (*packet) and its CRC have fully arrived.
        // Waiting avoids draining the final FIFO byte while reception continues.
        if ((state & 0x1F) == kIdle && bytes > 0) {
            if (bytes < 4 || bytes > 64) return cc1101_finish(self, Cc1101Error_overflow, true);
            uint8_t tx[65] = {0};
            uint8_t rx[65] = {0};
            tx[0] = 0xFF; // FIFO burst read.
            if (!self->transport_.transfer(self->transport_.context, tx, rx, bytes + 1)) {
                return cc1101_finish(self, Cc1101Error_io, true);
            }
            const uint8_t length = rx[1];
            if (length == 0 || length > CC1101_MAX_PAYLOAD ||
                (unsigned)(length) + 3 != bytes) {
                return cc1101_finish(self, Cc1101Error_overflow, true);
            }
            const uint8_t quality = rx[(size_t)(length) + 3];
            if (!(quality & 0x80)) return cc1101_finish(self, Cc1101Error_crc_mismatch, true);
            Cc1101Packet decoded = {0};
            decoded.size = length;
            memcpy(decoded.data,rx+2,length);
            const uint8_t raw_rssi = rx[(size_t)(length) + 2];
            const int signed_rssi = raw_rssi >= 128 ? (int)(raw_rssi) - 256
                                                   : raw_rssi;
            decoded.rssi_dbm = (int16_t)(signed_rssi / 2 - 74);
            decoded.lqi = quality & 0x7F;
            error = cc1101_finish(self, Cc1101Error_none, true);
            if (error == Cc1101Error_none) (*packet) = decoded;
            return error;
        }
        self->transport_.sleep_ms(self->transport_.context, 1);
    } while (self->transport_.now_ms(self->transport_.context) - start < timeout_ms);
    return cc1101_finish(self, Cc1101Error_timeout, true);
}

Cc1101Error cc1101_sleep(Cc1101 *self) {
    if (!self->initialized_) return Cc1101Error_not_initialized;
    if (self->sleeping_) return Cc1101Error_none;
    Cc1101Error error = cc1101_idle(self);
    if (error == Cc1101Error_none) error = cc1101_strobe(self, kSpwd);
    if (error == Cc1101Error_none) self->sleeping_ = true;
    return error;
}

Cc1101Error cc1101_wake(Cc1101 *self) {
    if (!self->initialized_) return Cc1101Error_not_initialized;
    if (!self->sleeping_) return Cc1101Error_none;
    Cc1101Error error = cc1101_strobe(self, kSnop); // CS wakes the oscillator; transport awaits SO.
    if (error == Cc1101Error_none) error = cc1101_idle(self);
    if (error == Cc1101Error_none) self->sleeping_ = false;
    return error;
}

void cc1101_init(Cc1101 *self,Cc1101Transport transport){*self=(Cc1101){0};self->transport_=transport;}
