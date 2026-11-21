#include "baconzero/infrared.hpp"

// Timings and LSB-first bit order follow Espressif's NEC transceiver example:
// https://github.com/espressif/esp-idf/tree/v5.4.2/examples/peripherals/rmt/ir_nec_transceiver
// Carrier/envelope format: https://www.vishay.com/docs/80071/dataform.pdf
namespace baconzero {
namespace {
constexpr std::uint32_t leader_mark = 9000;
constexpr std::uint32_t leader_space = 4500;
constexpr std::uint32_t repeat_space = 2250;
constexpr std::uint32_t bit_mark = 560;
constexpr std::uint32_t zero_space = 560;
constexpr std::uint32_t one_space = 1690;

bool matches(std::uint32_t actual, std::uint32_t expected,
             std::uint8_t tolerance) noexcept {
    const auto margin = expected * tolerance / 100;
    return actual >= expected - margin && actual <= expected + margin;
}
} // namespace

IrStatus encode_nec(const NecFrame& frame, IrSignal& signal) noexcept {
    signal = {};
    if (!frame.repeat && !frame.extended && frame.address > 0xff) {
        return IrStatus::invalid_argument;
    }
    auto append = [&signal](std::uint32_t duration, bool mark) {
        signal.pulses[signal.count++] = {duration, mark};
    };
    append(leader_mark, true);
    append(frame.repeat ? repeat_space : leader_space, false);
    if (!frame.repeat) {
        const auto address_lo = static_cast<std::uint8_t>(frame.address);
        const std::array<std::uint8_t, 4> bytes{
            address_lo,
            frame.extended ? static_cast<std::uint8_t>(frame.address >> 8)
                           : static_cast<std::uint8_t>(~address_lo),
            frame.command,
            static_cast<std::uint8_t>(~frame.command),
        };
        for (const auto byte : bytes) {
            for (unsigned bit = 0; bit < 8; ++bit) {
                append(bit_mark, true);
                append((byte & (1u << bit)) ? one_space : zero_space, false);
            }
        }
    }
    append(bit_mark, true);
    return IrStatus::ok;
}

IrStatus decode_nec(const IrPulse* pulses, std::size_t count, NecFrame& frame,
                    NecDecodeMode mode, std::uint8_t tolerance_percent) noexcept {
    frame = {};
    if (!pulses || tolerance_percent > 35 ||
        (mode != NecDecodeMode::automatic && mode != NecDecodeMode::standard &&
         mode != NecDecodeMode::extended)) {
        return IrStatus::invalid_argument;
    }
    if (count != 3 && count != 4 && count != 67 && count != 68) {
        return IrStatus::invalid_length;
    }
    const bool has_idle = (count % 2) == 0;
    if (has_idle) {
        if (pulses[count - 1].mark) return IrStatus::invalid_polarity;
        // A longer capture may include the peripheral's idle timeout. A short
        // trailing space is also valid; its only requirement is positive time.
        if (pulses[count - 1].duration_us == 0) return IrStatus::invalid_timing;
        --count;
    }
    for (std::size_t i = 0; i < count; ++i) {
        if (pulses[i].mark != ((i % 2) == 0)) return IrStatus::invalid_polarity;
    }
    if (!matches(pulses[0].duration_us, leader_mark, tolerance_percent) ||
        !matches(pulses[count - 1].duration_us, bit_mark, tolerance_percent)) {
        return IrStatus::invalid_timing;
    }
    if (count == 3) {
        if (!matches(pulses[1].duration_us, repeat_space, tolerance_percent)) {
            return IrStatus::invalid_timing;
        }
        frame.repeat = true;
        return IrStatus::ok;
    }
    if (!matches(pulses[1].duration_us, leader_space, tolerance_percent)) {
        return IrStatus::invalid_timing;
    }
    std::array<std::uint8_t, 4> bytes{};
    for (unsigned bit = 0; bit < 32; ++bit) {
        const auto pulse = 2 + bit * 2;
        if (!matches(pulses[pulse].duration_us, bit_mark, tolerance_percent)) {
            return IrStatus::invalid_timing;
        }
        if (matches(pulses[pulse + 1].duration_us, one_space, tolerance_percent)) {
            bytes[bit / 8] |= static_cast<std::uint8_t>(1u << (bit % 8));
        } else if (!matches(pulses[pulse + 1].duration_us, zero_space, tolerance_percent)) {
            return IrStatus::invalid_timing;
        }
    }
    if (static_cast<std::uint8_t>(bytes[2] ^ bytes[3]) != 0xff) {
        return IrStatus::checksum_error;
    }
    const bool complemented_address = static_cast<std::uint8_t>(bytes[0] ^ bytes[1]) == 0xff;
    if (mode == NecDecodeMode::standard && !complemented_address) {
        return IrStatus::checksum_error;
    }
    frame.extended = mode == NecDecodeMode::extended ||
                     (mode == NecDecodeMode::automatic && !complemented_address);
    frame.address = frame.extended
        ? static_cast<std::uint16_t>(bytes[0] | (static_cast<std::uint16_t>(bytes[1]) << 8))
        : bytes[0];
    frame.command = bytes[2];
    return IrStatus::ok;
}

const char* ir_status_name(IrStatus status) noexcept {
    switch (status) {
    case IrStatus::ok: return "ok";
    case IrStatus::invalid_argument: return "invalid argument";
    case IrStatus::invalid_length: return "invalid pulse count";
    case IrStatus::invalid_timing: return "invalid pulse timing";
    case IrStatus::invalid_polarity: return "invalid mark/space polarity";
    case IrStatus::checksum_error: return "NEC complement mismatch";
    }
    return "unknown infrared error";
}
} // namespace baconzero
