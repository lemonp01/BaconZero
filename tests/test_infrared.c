#include "test_support.h"
#include "baconzero/infrared.h"

int main(void) {
    IrSignal signal;
    NecFrame decoded;
    CHECK(encode_nec(&(NecFrame){0x10, 0x34, false, false}, &signal) == IrStatus_ok);
    CHECK(signal.count == 67 && signal.carrier_hz == 38000);
    CHECK(signal.pulses[0].mark && signal.pulses[0].duration_us == 9000);
    CHECK(!signal.pulses[1].mark && signal.pulses[1].duration_us == 4500);
    // Independently check address 0x10 is sent LSB first (bit 4 set).
    for (size_t bit = 0; bit < 8; ++bit) {
        CHECK(signal.pulses[3 + 2 * bit].duration_us == (bit == 4 ? 1690u : 560u));
    }
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_ok);
    CHECK(decoded.address == 0x10 && decoded.command == 0x34 && !decoded.extended && !decoded.repeat);

    CHECK(encode_nec(&(NecFrame){0x1234, 0xab, true, false}, &signal) == IrStatus_ok);
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_ok);
    CHECK(decoded.address == 0x1234 && decoded.command == 0xab && decoded.extended);
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_standard,25) == IrStatus_checksum_error);
    CHECK(decoded.address == 0 && decoded.command == 0);
    CHECK(encode_nec(&(NecFrame){0xabcd, 0, false, false}, &signal) == IrStatus_invalid_argument);
    CHECK(signal.count == 0);

    // Extended 0xef10 has the same waveform as standard address 0x10.
    CHECK(encode_nec(&(NecFrame){0xef10, 0x55, true, false}, &signal) == IrStatus_ok);
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_ok);
    CHECK(!decoded.extended && decoded.address == 0x10);
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_extended,25) == IrStatus_ok);
    CHECK(decoded.extended && decoded.address == 0xef10);

    CHECK(encode_nec(&(NecFrame){0x42, 0xa5, false, false}, &signal) == IrStatus_ok);
    const IrSignal pristine = signal;
    // Flip one bit in command's complemented byte, with valid timing.
    signal.pulses[3 + 2 * 24].duration_us = 1690;
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_checksum_error);
    signal = pristine;
    signal.pulses[4].mark = false;
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_invalid_polarity);
    signal = pristine;
    signal.pulses[66].duration_us = 40;
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_invalid_timing);
    signal = pristine;
    signal.pulses[3].duration_us = 1000; // Neither zero nor one, even at max tolerance.
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic, 35) == IrStatus_invalid_timing);
    CHECK(decode_nec(NULL, 67, &decoded, NecDecodeMode_automatic,25) == IrStatus_invalid_argument);
    CHECK(decode_nec(pristine.pulses, 66, &decoded, NecDecodeMode_automatic,25) == IrStatus_invalid_length);
    CHECK(decode_nec(pristine.pulses, 67, &decoded, NecDecodeMode_automatic, 36) == IrStatus_invalid_argument);

    // Normal receiver jitter and optional idle timeout must decode successfully.
    signal = pristine;
    for (size_t i = 0; i < signal.count; ++i) {
        signal.pulses[i].duration_us = signal.pulses[i].duration_us * (i % 2 ? 110 : 90) / 100;
    }
    signal.pulses[signal.count++] = (IrPulse){12000, false};
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_ok);
    CHECK(decoded.address == 0x42 && decoded.command == 0xa5);
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic, 0) == IrStatus_invalid_timing);

    CHECK(encode_nec(&(NecFrame){0, 0, false, true}, &signal) == IrStatus_ok);
    CHECK(signal.count == 3 && signal.pulses[1].duration_us == 2250);
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_ok);
    CHECK(decoded.repeat && decoded.address == 0 && decoded.command == 0 && !decoded.extended);
    signal.pulses[signal.count++] = (IrPulse){12000, false};
    CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_ok && decoded.repeat);

    // Exhaust the standard address and command byte ranges with distinct pairs.
    for (unsigned i = 0; i < 256; ++i) {
        const NecFrame input = {(uint16_t)(i), (uint8_t)(255 - i), false, false};
        CHECK(encode_nec(&input, &signal) == IrStatus_ok);
        CHECK(decode_nec(signal.pulses, signal.count, &decoded, NecDecodeMode_automatic,25) == IrStatus_ok);
        CHECK(decoded.address == input.address && decoded.command == input.command);
    }
    printf("infrared tests passed\n");
}
