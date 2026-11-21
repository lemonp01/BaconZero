#include "baconzero/nrf24.hpp"

#include <algorithm>

// Nordic nRF24L01+ Product Specification v1.0, sections 6-9.
// https://docs-be.nordicsemi.com/bundle/nRF24L01P_PS_v1.0/raw/resource/enus/nRF24L01P_PS_v1.0.pdf
namespace baconzero {
namespace {
constexpr std::uint8_t kConfig = 0x00;
constexpr std::uint8_t kStatus = 0x07;
constexpr std::uint8_t kFlushTx = 0xE1;
constexpr std::uint8_t kFlushRx = 0xE2;
constexpr std::uint8_t kTxDone = 0x20;
constexpr std::uint8_t kMaxRetry = 0x10;
constexpr std::uint8_t kPowerDown = 0x0C;
constexpr std::uint8_t kStandby = 0x0E;
constexpr std::uint8_t kReceive = 0x0F;
bool valid_timeout(std::uint32_t value) { return value > 0 && value <= 60000; }
} // namespace

const char* nrf24_error_name(Nrf24Error error) {
    switch (error) {
    case Nrf24Error::none: return "ok";
    case Nrf24Error::invalid_argument: return "invalid argument";
    case Nrf24Error::not_initialized: return "nRF24 not initialized";
    case Nrf24Error::io: return "nRF24 transport error";
    case Nrf24Error::timeout: return "nRF24 timeout";
    case Nrf24Error::device_not_found: return "nRF24 not found";
    case Nrf24Error::malformed_packet: return "invalid nRF24 packet envelope";
    case Nrf24Error::max_retries: return "nRF24 maximum retries reached";
    }
    return "unknown nRF24 error";
}

Nrf24Error Nrf24::command(std::uint8_t value, std::uint8_t* status) {
    std::uint8_t rx = 0;
    if (!transport_.transfer(&value, &rx, 1)) return Nrf24Error::io;
    if (status) *status = rx;
    return Nrf24Error::none;
}

Nrf24Error Nrf24::write_register(std::uint8_t address, std::uint8_t value) {
    const std::uint8_t tx[] = {static_cast<std::uint8_t>(0x20 | address), value};
    std::uint8_t rx[2]{};
    return transport_.transfer(tx, rx, sizeof(tx)) ? Nrf24Error::none : Nrf24Error::io;
}

Nrf24Error Nrf24::read_register(std::uint8_t address, std::uint8_t& value) {
    const std::uint8_t tx[] = {address, 0xFF};
    std::uint8_t rx[2]{};
    if (!transport_.transfer(tx, rx, sizeof(tx))) return Nrf24Error::io;
    value = rx[1];
    return Nrf24Error::none;
}

Nrf24Error Nrf24::standby() {
    if (!transport_.set_ce(false)) return Nrf24Error::io;
    return write_register(kConfig, kStandby);
}

Nrf24Error Nrf24::finish(Nrf24Error result, bool receive_fifo) {
    auto error = standby();
    if (error == Nrf24Error::none) error = command(receive_fifo ? kFlushRx : kFlushTx);
    if (error == Nrf24Error::none) error = write_register(kStatus, 0x70);
    if (error != Nrf24Error::none) {
        initialized_ = false;
        return error;
    }
    return result;
}

Nrf24Error Nrf24::begin(std::uint8_t channel, const Address& address) {
    if (channel > 125) return Nrf24Error::invalid_argument;
    initialized_ = false;
    sleeping_ = false;
    if (!transport_.set_ce(false)) return Nrf24Error::io;
    // VDD startup can take 100 ms. Also safe when reinitializing an active module.
    transport_.sleep_ms(100);
    const std::uint8_t settings[][2] = {
        {kConfig, kPowerDown}, {0x01, 0x00}, {0x02, 0x01}, {0x03, 0x03},
        {0x04, 0x00}, {0x05, channel}, {0x06, 0x06}, {0x11, 32},
        {0x1C, 0x00}, {0x1D, 0x00}, {kStatus, 0x70},
    };
    for (const auto& setting : settings) {
        const auto error = write_register(setting[0], setting[1]);
        if (error != Nrf24Error::none) return error;
    }
    auto error = command(kFlushTx);
    if (error == Nrf24Error::none) error = command(kFlushRx);
    if (error != Nrf24Error::none) return error;
    // No device ID exists. Verify writable registers to reject absent/floating SPI.
    for (const auto& setting : settings) {
        if (setting[0] == kStatus) continue; // Write-one-to-clear status.
        std::uint8_t value = 0;
        error = read_register(setting[0], value);
        if (error != Nrf24Error::none) return error;
        if (value != setting[1]) return Nrf24Error::device_not_found;
    }
    initialized_ = true;
    sleeping_ = true;
    channel_ = channel;
    error = set_address(address);
    if (error == Nrf24Error::none) error = wake();
    if (error != Nrf24Error::none) initialized_ = false;
    return error;
}

Nrf24Error Nrf24::set_channel(std::uint8_t channel) {
    if (channel > 125) return Nrf24Error::invalid_argument;
    if (!initialized_) return Nrf24Error::not_initialized;
    if (!transport_.set_ce(false)) return Nrf24Error::io;
    const auto error = write_register(0x05, channel);
    if (error != Nrf24Error::none) {
        initialized_ = false;
        return error;
    }
    channel_ = channel;
    return Nrf24Error::none;
}

Nrf24Error Nrf24::set_address(const Address& address) {
    if (!initialized_) return Nrf24Error::not_initialized;
    if (!transport_.set_ce(false)) return Nrf24Error::io;
    std::array<std::uint8_t, 6> tx{};
    std::array<std::uint8_t, 6> rx{};
    std::copy(address.begin(), address.end(), tx.begin() + 1);
    // Multi-byte addresses are transferred least-significant byte first.
    for (const auto reg : {0x0A, 0x10}) {
        tx[0] = static_cast<std::uint8_t>(0x20 | reg);
        if (!transport_.transfer(tx.data(), rx.data(), tx.size())) {
            initialized_ = false;
            return Nrf24Error::io;
        }
    }
    address_ = address;
    return Nrf24Error::none;
}

Nrf24Error Nrf24::transmit(const std::uint8_t* data, std::size_t size,
                         std::uint32_t timeout_ms) {
    if (!data || size == 0 || size > Nrf24Packet::max_payload ||
        !valid_timeout(timeout_ms)) return Nrf24Error::invalid_argument;
    if (!initialized_) return Nrf24Error::not_initialized;
    auto error = wake();
    if (error == Nrf24Error::none) error = standby();
    if (error == Nrf24Error::none) error = command(kFlushTx);
    if (error == Nrf24Error::none) error = write_register(kStatus, 0x70);
    if (error != Nrf24Error::none) return finish(error, false);
    std::array<std::uint8_t, 33> tx{};
    std::array<std::uint8_t, 33> rx{};
    tx[0] = 0xA0; // W_TX_PAYLOAD (static 32-byte envelope).
    tx[1] = static_cast<std::uint8_t>(size);
    std::copy_n(data, size, tx.begin() + 2);
    if (!transport_.transfer(tx.data(), rx.data(), tx.size())) {
        return finish(Nrf24Error::io, false);
    }
    if (!transport_.set_ce(true)) return finish(Nrf24Error::io, false);
    transport_.delay_us(15); // Minimum CE pulse is 10 us.
    if (!transport_.set_ce(false)) return finish(Nrf24Error::io, false);
    const auto start = transport_.now_ms();
    do {
        std::uint8_t status = 0;
        error = command(0xFF, &status);
        if (error != Nrf24Error::none) return finish(error, false);
        if (status & kMaxRetry) return finish(Nrf24Error::max_retries, false);
        if (status & kTxDone) return finish(Nrf24Error::none, false);
        transport_.sleep_ms(1);
    } while (transport_.now_ms() - start < timeout_ms);
    return finish(Nrf24Error::timeout, false);
}

Nrf24Error Nrf24::receive(Nrf24Packet& packet, std::uint32_t timeout_ms) {
    packet = {};
    if (!valid_timeout(timeout_ms)) return Nrf24Error::invalid_argument;
    if (!initialized_) return Nrf24Error::not_initialized;
    auto error = wake();
    if (error == Nrf24Error::none) error = standby();
    if (error == Nrf24Error::none) error = command(kFlushRx);
    if (error == Nrf24Error::none) error = write_register(kStatus, 0x70);
    if (error == Nrf24Error::none) error = write_register(kConfig, kReceive);
    if (error != Nrf24Error::none) return finish(error, true);
    if (!transport_.set_ce(true)) return finish(Nrf24Error::io, true);
    const auto start = transport_.now_ms();
    do {
        std::uint8_t fifo = 0;
        error = read_register(0x17, fifo);
        if (error != Nrf24Error::none) return finish(error, true);
        if (!(fifo & 0x01)) {
            if (!transport_.set_ce(false)) return finish(Nrf24Error::io, true);
            std::array<std::uint8_t, 33> tx{};
            std::array<std::uint8_t, 33> rx{};
            tx[0] = 0x61; // R_RX_PAYLOAD: 32 static bytes, includes envelope length.
            if (!transport_.transfer(tx.data(), rx.data(), tx.size())) {
                return finish(Nrf24Error::io, true);
            }
            const auto length = rx[1];
            if (length == 0 || length > Nrf24Packet::max_payload) {
                return finish(Nrf24Error::malformed_packet, true);
            }
            Nrf24Packet decoded{};
            decoded.size = length;
            std::copy_n(rx.begin() + 2, length, decoded.data.begin());
            error = finish(Nrf24Error::none, true);
            if (error == Nrf24Error::none) packet = decoded;
            return error;
        }
        transport_.sleep_ms(1);
    } while (transport_.now_ms() - start < timeout_ms);
    return finish(Nrf24Error::timeout, true);
}

Nrf24Error Nrf24::sleep() {
    if (!initialized_) return Nrf24Error::not_initialized;
    if (!transport_.set_ce(false)) return Nrf24Error::io;
    const auto error = write_register(kConfig, kPowerDown);
    if (error == Nrf24Error::none) sleeping_ = true;
    return error;
}

Nrf24Error Nrf24::wake() {
    if (!initialized_) return Nrf24Error::not_initialized;
    if (!sleeping_) return Nrf24Error::none;
    const auto error = standby();
    if (error != Nrf24Error::none) return error;
    transport_.sleep_ms(2); // Power-down -> standby-I maximum is 1.5 ms.
    sleeping_ = false;
    return Nrf24Error::none;
}

} // namespace baconzero
