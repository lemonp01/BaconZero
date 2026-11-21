#include "baconzero/cc1101.hpp"

#include <algorithm>

// Register definitions, equations and state handling:
// Texas Instruments CC1101 SWRS061, sections 10, 12-15, 17, 19-24, 29.
// https://www.ti.com/lit/ds/symlink/cc1101.pdf
namespace baconzero {
namespace {
constexpr std::uint8_t kIdle = 0x01;
constexpr std::uint8_t kRxOverflow = 0x11;
constexpr std::uint8_t kTxUnderflow = 0x16;
constexpr std::uint8_t kSrx = 0x34;
constexpr std::uint8_t kStx = 0x35;
constexpr std::uint8_t kSidle = 0x36;
constexpr std::uint8_t kSpwd = 0x39;
constexpr std::uint8_t kSfrx = 0x3A;
constexpr std::uint8_t kSftx = 0x3B;
constexpr std::uint8_t kSnop = 0x3D;
constexpr std::uint8_t kMarcstate = 0x35;
constexpr std::uint8_t kTxbytes = 0x3A;
constexpr std::uint8_t kRxbytes = 0x3B;
constexpr std::uint32_t kStateTimeoutMs = 50;

struct Setting { std::uint8_t address; std::uint8_t value; };
constexpr Setting kPacketProfile[] = {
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

bool valid_timeout(std::uint32_t value) { return value > 0 && value <= 60000; }
} // namespace

const char* cc1101_error_name(Cc1101Error error) {
    switch (error) {
    case Cc1101Error::none: return "ok";
    case Cc1101Error::invalid_argument: return "invalid argument";
    case Cc1101Error::not_initialized: return "radio not initialized";
    case Cc1101Error::io: return "radio transport error";
    case Cc1101Error::timeout: return "radio timeout";
    case Cc1101Error::device_not_found: return "CC1101 not found";
    case Cc1101Error::overflow: return "radio FIFO error";
    case Cc1101Error::crc_mismatch: return "packet CRC mismatch";
    }
    return "unknown radio error";
}

bool Cc1101::valid_frequency(std::uint32_t hz) {
    return (hz >= 300000000 && hz <= 348000000) ||
           (hz >= 387000000 && hz <= 464000000) ||
           (hz >= 779000000 && hz <= 928000000);
}

Cc1101Error Cc1101::strobe(std::uint8_t command) {
    std::uint8_t result = 0;
    return transport_.transfer(&command, &result, 1) ? Cc1101Error::none
                                                    : Cc1101Error::io;
}

Cc1101Error Cc1101::write_register(std::uint8_t address, std::uint8_t value) {
    const std::uint8_t tx[] = {address, value};
    std::uint8_t rx[2]{};
    return transport_.transfer(tx, rx, sizeof(tx)) ? Cc1101Error::none
                                                  : Cc1101Error::io;
}

Cc1101Error Cc1101::read_status(std::uint8_t address, std::uint8_t& value) {
    // Status-register reads MUST set both READ and BURST (not a command strobe).
    const std::uint8_t tx[] = {static_cast<std::uint8_t>(address | 0xC0), 0};
    std::uint8_t rx[2]{};
    if (!transport_.transfer(tx, rx, sizeof(tx))) return Cc1101Error::io;
    value = rx[1];
    return Cc1101Error::none;
}

Cc1101Error Cc1101::stable_status(std::uint8_t address, std::uint8_t& value) {
    // TI SPI synchronization erratum: do not trust a single changing status read.
    std::uint8_t previous = 0;
    auto error = read_status(address, previous);
    if (error != Cc1101Error::none) return error;
    for (unsigned i = 0; i < 8; ++i) {
        error = read_status(address, value);
        if (error != Cc1101Error::none) return error;
        if (previous == value) return Cc1101Error::none;
        previous = value;
    }
    return Cc1101Error::timeout;
}

Cc1101Error Cc1101::idle() {
    auto error = strobe(kSidle);
    if (error != Cc1101Error::none) return error;
    const auto start = transport_.now_ms();
    do {
        std::uint8_t state = 0;
        error = stable_status(kMarcstate, state);
        if (error != Cc1101Error::none) return error;
        if ((state & 0x1F) == kIdle) return Cc1101Error::none;
        transport_.sleep_ms(1);
    } while (transport_.now_ms() - start < kStateTimeoutMs);
    return Cc1101Error::timeout;
}

Cc1101Error Cc1101::finish(Cc1101Error result, bool receive_fifo) {
    // FIFO flush strobes are valid only in IDLE or their respective error state.
    auto error = idle();
    if (error == Cc1101Error::none) error = strobe(receive_fifo ? kSfrx : kSftx);
    if (error != Cc1101Error::none) {
        initialized_ = false; // State is unknown; require begin() to recover.
        return error;
    }
    return result;
}

Cc1101Error Cc1101::begin(std::uint32_t hz) {
    if (!valid_frequency(hz)) return Cc1101Error::invalid_argument;
    initialized_ = false;
    sleeping_ = false;
    frequency_hz_ = 0;
    if (!transport_.reset()) return Cc1101Error::io;
    std::uint8_t part = 0xFF;
    std::uint8_t version = 0xFF;
    auto error = read_status(0x30, part);
    if (error == Cc1101Error::none) error = read_status(0x31, version);
    if (error != Cc1101Error::none) return error;
    if (part != 0 || version == 0 || version == 0xFF) {
        return Cc1101Error::device_not_found;
    }
    error = idle();
    if (error != Cc1101Error::none) return error;
    for (const auto setting : kPacketProfile) {
        error = write_register(setting.address, setting.value);
        if (error != Cc1101Error::none) return error;
    }
    initialized_ = true;
    error = set_frequency(hz);
    if (error != Cc1101Error::none) initialized_ = false;
    return error;
}

Cc1101Error Cc1101::set_frequency(std::uint32_t hz) {
    if (!valid_frequency(hz)) return Cc1101Error::invalid_argument;
    if (!initialized_) return Cc1101Error::not_initialized;
    auto error = wake();
    if (error == Cc1101Error::none) error = idle();
    if (error != Cc1101Error::none) return error;
    const auto word = static_cast<std::uint32_t>(
        (static_cast<std::uint64_t>(hz) * 65536 + 13000000) / 26000000);
    const std::uint8_t tx[] = {0x4D, static_cast<std::uint8_t>(word >> 16),
                             static_cast<std::uint8_t>(word >> 8),
                             static_cast<std::uint8_t>(word)};
    std::uint8_t rx[4]{};
    // Nominal 0 dBm entries for the nearest reference band, TI Table 39.
    // Actual power depends on the matching network and requires measurement.
    const std::uint8_t pa = hz < 350000000 ? 0x51 : hz < 500000000 ? 0x60
                                             : hz < 900000000 ? 0x50 : 0x8E;
    if (!transport_.transfer(tx, rx, sizeof(tx))) error = Cc1101Error::io;
    if (error == Cc1101Error::none) error = write_register(0x3E, pa);
    if (error != Cc1101Error::none) {
        initialized_ = false;
        return error;
    }
    frequency_hz_ = hz;
    return Cc1101Error::none;
}

Cc1101Error Cc1101::transmit(const std::uint8_t* data, std::size_t size,
                           std::uint32_t timeout_ms) {
    if (!data || size == 0 || size > Cc1101Packet::max_payload ||
        !valid_timeout(timeout_ms)) return Cc1101Error::invalid_argument;
    if (!initialized_) return Cc1101Error::not_initialized;
    auto error = wake();
    if (error == Cc1101Error::none) error = idle();
    if (error == Cc1101Error::none) error = strobe(kSftx);
    if (error != Cc1101Error::none) return finish(error, false);

    std::array<std::uint8_t, Cc1101Packet::max_payload + 2> tx{};
    std::array<std::uint8_t, Cc1101Packet::max_payload + 2> rx{};
    tx[0] = 0x7F; // FIFO burst write.
    tx[1] = static_cast<std::uint8_t>(size);
    std::copy_n(data, size, tx.begin() + 2);
    if (!transport_.transfer(tx.data(), rx.data(), size + 2)) {
        return finish(Cc1101Error::io, false);
    }
    error = strobe(kStx);
    if (error != Cc1101Error::none) return finish(error, false);
    const auto start = transport_.now_ms();
    do {
        std::uint8_t state = 0;
        std::uint8_t bytes = 0;
        error = stable_status(kMarcstate, state);
        if (error == Cc1101Error::none) error = stable_status(kTxbytes, bytes);
        if (error != Cc1101Error::none) return finish(error, false);
        if ((bytes & 0x80) || (state & 0x1F) == kTxUnderflow) {
            return finish(Cc1101Error::overflow, false);
        }
        if ((state & 0x1F) == kIdle && bytes == 0) {
            return finish(Cc1101Error::none, false);
        }
        transport_.sleep_ms(1);
    } while (transport_.now_ms() - start < timeout_ms);
    return finish(Cc1101Error::timeout, false);
}

Cc1101Error Cc1101::receive(Cc1101Packet& packet, std::uint32_t timeout_ms) {
    packet = {};
    if (!valid_timeout(timeout_ms)) return Cc1101Error::invalid_argument;
    if (!initialized_) return Cc1101Error::not_initialized;
    auto error = wake();
    if (error == Cc1101Error::none) error = idle();
    if (error == Cc1101Error::none) error = strobe(kSfrx);
    if (error == Cc1101Error::none) error = strobe(kSrx);
    if (error != Cc1101Error::none) return finish(error, true);
    const auto start = transport_.now_ms();
    do {
        std::uint8_t state = 0;
        std::uint8_t bytes = 0;
        error = stable_status(kMarcstate, state);
        if (error == Cc1101Error::none) error = stable_status(kRxbytes, bytes);
        if (error != Cc1101Error::none) return finish(error, true);
        if ((bytes & 0x80) || (state & 0x1F) == kRxOverflow) {
            return finish(Cc1101Error::overflow, true);
        }
        // RXOFF_MODE=IDLE means the packet and its CRC have fully arrived.
        // Waiting avoids draining the final FIFO byte while reception continues.
        if ((state & 0x1F) == kIdle && bytes > 0) {
            if (bytes < 4 || bytes > 64) return finish(Cc1101Error::overflow, true);
            std::array<std::uint8_t, 65> tx{};
            std::array<std::uint8_t, 65> rx{};
            tx[0] = 0xFF; // FIFO burst read.
            if (!transport_.transfer(tx.data(), rx.data(), bytes + 1)) {
                return finish(Cc1101Error::io, true);
            }
            const auto length = rx[1];
            if (length == 0 || length > Cc1101Packet::max_payload ||
                static_cast<unsigned>(length) + 3 != bytes) {
                return finish(Cc1101Error::overflow, true);
            }
            const auto quality = rx[static_cast<std::size_t>(length) + 3];
            if (!(quality & 0x80)) return finish(Cc1101Error::crc_mismatch, true);
            Cc1101Packet decoded{};
            decoded.size = length;
            std::copy_n(rx.begin() + 2, length, decoded.data.begin());
            const auto raw_rssi = rx[static_cast<std::size_t>(length) + 2];
            const int signed_rssi = raw_rssi >= 128 ? static_cast<int>(raw_rssi) - 256
                                                   : raw_rssi;
            decoded.rssi_dbm = static_cast<std::int16_t>(signed_rssi / 2 - 74);
            decoded.lqi = quality & 0x7F;
            error = finish(Cc1101Error::none, true);
            if (error == Cc1101Error::none) packet = decoded;
            return error;
        }
        transport_.sleep_ms(1);
    } while (transport_.now_ms() - start < timeout_ms);
    return finish(Cc1101Error::timeout, true);
}

Cc1101Error Cc1101::sleep() {
    if (!initialized_) return Cc1101Error::not_initialized;
    if (sleeping_) return Cc1101Error::none;
    auto error = idle();
    if (error == Cc1101Error::none) error = strobe(kSpwd);
    if (error == Cc1101Error::none) sleeping_ = true;
    return error;
}

Cc1101Error Cc1101::wake() {
    if (!initialized_) return Cc1101Error::not_initialized;
    if (!sleeping_) return Cc1101Error::none;
    auto error = strobe(kSnop); // CS wakes the oscillator; transport awaits SO.
    if (error == Cc1101Error::none) error = idle();
    if (error == Cc1101Error::none) sleeping_ = false;
    return error;
}

} // namespace baconzero
