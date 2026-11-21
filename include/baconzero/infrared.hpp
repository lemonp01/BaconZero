#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace baconzero {

// Logical carrier envelopes: mark=true means IR carrier present. Typical
// demodulating receivers output LOW during a mark; board adapters invert that.
struct IrPulse {
    std::uint32_t duration_us{};
    bool mark{};
};

struct IrSignal {
    static constexpr std::size_t capacity = 68;
    std::array<IrPulse, capacity> pulses{};
    std::size_t count{};
    std::uint32_t carrier_hz{38000};
};

struct NecFrame {
    std::uint16_t address{};
    std::uint8_t command{};
    bool extended{};
    // A repeat has no address/command on the wire. The caller may associate it
    // with a recent full frame; the stateless decoder leaves those fields zero.
    bool repeat{};
};

enum class IrStatus {
    ok,
    invalid_argument,
    invalid_length,
    invalid_timing,
    invalid_polarity,
    checksum_error,
};

enum class NecDecodeMode { automatic, standard, extended };

// Produces 67 pulses for a full frame or 3 for a repeat, ending in a mark.
// The adapter must leave the carrier off afterwards and pace repeat starts
// approximately 108 ms apart. This function does not send anything.
IrStatus encode_nec(const NecFrame& frame, IrSignal& signal) noexcept;

// Accepts exactly a full frame/repeat, with an optional trailing idle space.
// tolerance_percent must be 0..35. Output is cleared on failure. Automatic
// mode recognizes a complemented address byte as standard NEC; otherwise it
// accepts a 16-bit extended address. These wire formats cannot distinguish an
// extended address whose bytes happen to be complements from standard NEC.
IrStatus decode_nec(const IrPulse* pulses, std::size_t count, NecFrame& frame,
                    NecDecodeMode mode = NecDecodeMode::automatic,
                    std::uint8_t tolerance_percent = 25) noexcept;

const char* ir_status_name(IrStatus status) noexcept;

} // namespace baconzero
