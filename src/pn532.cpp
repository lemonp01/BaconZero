#include "baconzero/pn532.hpp"

#include <algorithm>

namespace baconzero {
namespace {
constexpr std::array<std::uint8_t, 6> ack{{0x00, 0x00, 0xff, 0x00, 0xff, 0x00}};
constexpr std::uint8_t sam_configuration = 0x14;
constexpr std::uint8_t firmware_version = 0x02;
constexpr std::uint8_t set_parameters = 0x12;
constexpr std::uint8_t rf_configuration = 0x32;
constexpr std::uint8_t list_passive_target = 0x4a;
}

const char* pn532_status_name(Pn532Status status) {
    switch (status) {
    case Pn532Status::Ok: return "ok";
    case Pn532Status::NoTarget: return "no target";
    case Pn532Status::NotInitialized: return "not initialized";
    case Pn532Status::Timeout: return "timeout";
    case Pn532Status::IoError: return "I2C error";
    case Pn532Status::InvalidFrame: return "invalid frame";
    case Pn532Status::ChecksumError: return "checksum error";
    case Pn532Status::Unsupported: return "unsupported device or frame";
    case Pn532Status::Overflow: return "frame too large";
    case Pn532Status::InvalidArgument: return "invalid argument";
    }
    return "unknown";
}

Pn532::Pn532(Pn532Transport& transport, Pn532Clock& clock)
    : transport_(transport), clock_(clock) {}

std::uint32_t Pn532::remaining(std::uint64_t started_ms,
                              std::uint32_t timeout_ms) const {
    const auto elapsed = clock_.now_ms() - started_ms;
    return elapsed >= timeout_ms ? 0 : timeout_ms - static_cast<std::uint32_t>(elapsed);
}

void Pn532::abort_exchange() {
    // A host ACK cancels a pending command and restores frame synchronization.
    // Recovery adds at most 10 ms to the requested operation timeout.
    if (!transport_.write_frame(ack.data(), ack.size(), 10)) initialized_ = false;
}

Pn532Status Pn532::read_ready(std::uint8_t* data, std::size_t& size,
                             std::uint64_t started_ms, std::uint32_t timeout_ms) {
    while (const auto left = remaining(started_ms, timeout_ms)) {
        size = 0;
        switch (transport_.read_frame(data, max_frame_size, size, left)) {
        case Pn532ReadResult::Ready:
            if (size > max_frame_size) return Pn532Status::Overflow;
            return remaining(started_ms, timeout_ms) ? Pn532Status::Ok : Pn532Status::Timeout;
        case Pn532ReadResult::IoError: return Pn532Status::IoError;
        case Pn532ReadResult::Overflow: return Pn532Status::Overflow;
        case Pn532ReadResult::NotReady:
            clock_.sleep_ms(std::min<std::uint32_t>(5, remaining(started_ms, timeout_ms)));
            break;
        }
    }
    return Pn532Status::Timeout;
}

Pn532Status Pn532::exchange(std::uint8_t command, const std::uint8_t* parameters,
                           std::size_t parameter_size, std::uint8_t* response,
                           std::size_t capacity, std::size_t& response_size,
                           std::uint32_t timeout_ms) {
    response_size = 0;
    if (timeout_ms == 0 || parameter_size > 253 ||
        (parameter_size && !parameters) || (capacity && !response)) {
        return Pn532Status::InvalidArgument;
    }
    std::array<std::uint8_t, max_frame_size> frame{};
    frame[2] = 0xff;
    frame[3] = static_cast<std::uint8_t>(parameter_size + 2);
    frame[4] = static_cast<std::uint8_t>(0 - frame[3]);
    frame[5] = 0xd4;
    frame[6] = command;
    std::uint8_t sum = static_cast<std::uint8_t>(0xd4 + command);
    for (std::size_t i = 0; i < parameter_size; ++i) {
        frame[7 + i] = parameters[i];
        sum = static_cast<std::uint8_t>(sum + parameters[i]);
    }
    frame[7 + parameter_size] = static_cast<std::uint8_t>(0 - sum);
    const auto started = clock_.now_ms();
    if (!transport_.write_frame(frame.data(), parameter_size + 9, timeout_ms)) {
        abort_exchange();
        return Pn532Status::IoError;
    }
    const auto failed = [this](Pn532Status status) {
        abort_exchange();
        return status;
    };
    std::size_t size = 0;
    auto status = read_ready(frame.data(), size, started, timeout_ms);
    if (status != Pn532Status::Ok) return failed(status);
    if (size != ack.size() || !std::equal(ack.begin(), ack.end(), frame.begin())) {
        return failed(Pn532Status::InvalidFrame);
    }
    status = read_ready(frame.data(), size, started, timeout_ms);
    if (status != Pn532Status::Ok) return failed(status);
    if (size < 8 || frame[0] != 0 || frame[1] != 0 || frame[2] != 0xff) {
        return failed(Pn532Status::InvalidFrame);
    }
    if (frame[3] == 0xff && frame[4] == 0xff) {
        return failed(Pn532Status::Unsupported); // Extended frames are not needed by this driver.
    }
    if (static_cast<std::uint8_t>(frame[3] + frame[4]) != 0) {
        return failed(Pn532Status::ChecksumError);
    }
    const auto body_size = static_cast<std::size_t>(frame[3]);
    if (size != body_size + 7 || frame[size - 1] != 0) {
        return failed(Pn532Status::InvalidFrame);
    }
    sum = 0;
    for (std::size_t i = 5; i < size - 1; ++i) {
        sum = static_cast<std::uint8_t>(sum + frame[i]);
    }
    if (sum != 0) return failed(Pn532Status::ChecksumError);
    if (body_size == 1 && frame[5] == 0x7f) return failed(Pn532Status::Unsupported);
    if (body_size < 2 || frame[5] != 0xd5 ||
        frame[6] != static_cast<std::uint8_t>(command + 1)) {
        return failed(Pn532Status::InvalidFrame);
    }
    if (body_size - 2 > capacity) return failed(Pn532Status::Overflow);
    response_size = body_size - 2;
    if (response_size) std::copy_n(frame.begin() + 7, response_size, response);
    return Pn532Status::Ok;
}

Pn532Status Pn532::begin(std::uint32_t timeout_ms) {
    initialized_ = false;
    firmware_ = {};
    std::array<std::uint8_t, 4> data{};
    std::size_t size = 0;
    // Normal SAM mode, virtual-card timeout unused, IRQ enabled. This also exits
    // the PN532's power-up LowVbat state after the board has woken the chip.
    const std::uint8_t sam[]{0x01, 0x00, 0x01};
    auto status = exchange(sam_configuration, sam, sizeof sam, nullptr, 0, size, timeout_ms);
    if (status != Pn532Status::Ok) return status;
    status = exchange(firmware_version, nullptr, 0, data.data(), data.size(), size, timeout_ms);
    if (status != Pn532Status::Ok) return status;
    if (size != 4) return Pn532Status::InvalidFrame;
    if (data[0] != 0x32 || !(data[3] & 0x01)) return Pn532Status::Unsupported;
    firmware_ = {data[0], data[1], data[2], data[3]};
    // Preserve default automatic ATR_RES, but disable automatic RATS: v1 only
    // reads Type-A identification, and does not activate ISO14443-4 sessions.
    const std::uint8_t parameters[]{0x04};
    status = exchange(set_parameters, parameters, sizeof parameters, nullptr, 0, size, timeout_ms);
    if (status != Pn532Status::Ok) return status;
    // RFConfiguration item 5: MxRtyATR, MxRtyPSL, MxRtyPassiveActivation.
    // 0x01 bounds passive activation instead of the power-up infinite retry.
    const std::uint8_t retries[]{0x05, 0x00, 0x00, 0x01};
    status = exchange(rf_configuration, retries, sizeof retries, nullptr, 0, size, timeout_ms);
    initialized_ = status == Pn532Status::Ok;
    return status;
}

Pn532Status Pn532::scan(TypeATag& tag, std::uint32_t timeout_ms) {
    tag = {};
    if (!initialized_) return Pn532Status::NotInitialized;
    // InListPassiveTarget turns the RF field on itself, including after field_off().
    const std::uint8_t parameters[]{0x01, 0x00}; // One target, Type A at 106 kbps.
    std::array<std::uint8_t, 16> data{};
    std::size_t size = 0;
    const auto status = exchange(list_passive_target, parameters, sizeof parameters,
                                 data.data(), data.size(), size, timeout_ms);
    if (status != Pn532Status::Ok) return status;
    if (size == 1 && data[0] == 0) return Pn532Status::NoTarget;
    if (size < 6 || data[0] != 1 || data[1] != 1) return Pn532Status::InvalidFrame;
    const auto uid_size = data[5];
    if ((uid_size != 4 && uid_size != 7 && uid_size != 10) || size != 6U + uid_size) {
        return Pn532Status::InvalidFrame;
    }
    tag.uid_size = uid_size;
    tag.atqa = static_cast<std::uint16_t>((data[2] << 8) | data[3]);
    tag.sak = data[4];
    std::copy_n(data.begin() + 6, uid_size, tag.uid.begin());
    return Pn532Status::Ok;
}

Pn532Status Pn532::field_off(std::uint32_t timeout_ms) {
    if (!initialized_) return Pn532Status::NotInitialized;
    const std::uint8_t parameters[]{0x01, 0x00}; // RFConfiguration: RF field off.
    std::size_t size = 0;
    return exchange(rf_configuration, parameters, sizeof parameters, nullptr, 0, size, timeout_ms);
}

} // namespace baconzero
