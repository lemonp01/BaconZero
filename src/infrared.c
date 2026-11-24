#include "baconzero/infrared.h"

// Timings and LSB-first bit order follow Espressif's NEC transceiver example:
// https://github.com/espressif/esp-idf/tree/v5.4.2/examples/peripherals/rmt/ir_nec_transceiver
// Carrier/envelope format: https://www.vishay.com/docs/80071/dataform.pdf

static const uint32_t leader_mark = 9000;
static const uint32_t leader_space = 4500;
static const uint32_t repeat_space = 2250;
static const uint32_t bit_mark = 560;
static const uint32_t zero_space = 560;
static const uint32_t one_space = 1690;

static bool matches(uint32_t actual, uint32_t expected,
             uint8_t tolerance)  {
    const uint32_t margin = expected * tolerance / 100;
    return actual >= expected - margin && actual <= expected + margin;
}

static void append(IrSignal *signal,uint32_t duration,bool mark){signal->pulses[signal->count++]=(IrPulse){duration,mark};}

IrStatus encode_nec(const NecFrame *frame, IrSignal *signal)  {
    if(!frame||!signal)return IrStatus_invalid_argument;
    *signal = (IrSignal){.carrier_hz=38000};
    if (!frame->repeat && !frame->extended && frame->address > 0xff) {
        return IrStatus_invalid_argument;
    }

    append(signal, leader_mark, true);
    append(signal, frame->repeat ? repeat_space : leader_space, false);
    if (!frame->repeat) {
        const uint8_t address_lo = (uint8_t)(frame->address);
        const uint8_t bytes[4] = {
            address_lo,
            frame->extended ? (uint8_t)(frame->address >> 8)
                           : (uint8_t)(~address_lo),
            frame->command,
            (uint8_t)(~frame->command),
        };
        for (size_t i=0;i<4;++i) {
            const uint8_t byte=bytes[i];
            for (unsigned bit = 0; bit < 8; ++bit) {
                append(signal, bit_mark, true);
                append(signal, (byte & (1u << bit)) ? one_space : zero_space, false);
            }
        }
    }
    append(signal, bit_mark, true);
    return IrStatus_ok;
}

IrStatus decode_nec(const IrPulse* pulses, size_t count, NecFrame *frame,
                    NecDecodeMode mode, uint8_t tolerance_percent)  {
    if(!frame)return IrStatus_invalid_argument;
    *frame = (NecFrame){0};
    if (!pulses || tolerance_percent > 35 ||
        (mode != NecDecodeMode_automatic && mode != NecDecodeMode_standard &&
         mode != NecDecodeMode_extended)) {
        return IrStatus_invalid_argument;
    }
    if (count != 3 && count != 4 && count != 67 && count != 68) {
        return IrStatus_invalid_length;
    }
    const bool has_idle = (count % 2) == 0;
    if (has_idle) {
        if (pulses[count - 1].mark) return IrStatus_invalid_polarity;
        // A longer capture may include the peripheral's idle timeout. A short
        // trailing space is also valid; its only requirement is positive time.
        if (pulses[count - 1].duration_us == 0) return IrStatus_invalid_timing;
        --count;
    }
    for (size_t i = 0; i < count; ++i) {
        if (pulses[i].mark != ((i % 2) == 0)) return IrStatus_invalid_polarity;
    }
    if (!matches(pulses[0].duration_us, leader_mark, tolerance_percent) ||
        !matches(pulses[count - 1].duration_us, bit_mark, tolerance_percent)) {
        return IrStatus_invalid_timing;
    }
    if (count == 3) {
        if (!matches(pulses[1].duration_us, repeat_space, tolerance_percent)) {
            return IrStatus_invalid_timing;
        }
        frame->repeat = true;
        return IrStatus_ok;
    }
    if (!matches(pulses[1].duration_us, leader_space, tolerance_percent)) {
        return IrStatus_invalid_timing;
    }
    uint8_t bytes[4] = {0};
    for (unsigned bit = 0; bit < 32; ++bit) {
        const unsigned pulse = 2 + bit * 2;
        if (!matches(pulses[pulse].duration_us, bit_mark, tolerance_percent)) {
            return IrStatus_invalid_timing;
        }
        if (matches(pulses[pulse + 1].duration_us, one_space, tolerance_percent)) {
            bytes[bit / 8] |= (uint8_t)(1u << (bit % 8));
        } else if (!matches(pulses[pulse + 1].duration_us, zero_space, tolerance_percent)) {
            return IrStatus_invalid_timing;
        }
    }
    if ((uint8_t)(bytes[2] ^ bytes[3]) != 0xff) {
        return IrStatus_checksum_error;
    }
    const bool complemented_address = (uint8_t)(bytes[0] ^ bytes[1]) == 0xff;
    if (mode == NecDecodeMode_standard && !complemented_address) {
        return IrStatus_checksum_error;
    }
    frame->extended = mode == NecDecodeMode_extended ||
                     (mode == NecDecodeMode_automatic && !complemented_address);
    frame->address = frame->extended
        ? (uint16_t)(bytes[0] | ((uint16_t)(bytes[1]) << 8))
        : bytes[0];
    frame->command = bytes[2];
    return IrStatus_ok;
}

const char* ir_status_name(IrStatus status)  {
    switch (status) {
    case IrStatus_ok: return "ok";
    case IrStatus_invalid_argument: return "invalid argument";
    case IrStatus_invalid_length: return "invalid pulse count";
    case IrStatus_invalid_timing: return "invalid pulse timing";
    case IrStatus_invalid_polarity: return "invalid mark/space polarity";
    case IrStatus_checksum_error: return "NEC complement mismatch";
    }
    return "unknown infrared error";
}
