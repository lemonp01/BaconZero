#pragma once
#include "baconzero/common.h"
typedef enum { IrStatus_ok, IrStatus_invalid_argument, IrStatus_invalid_length, IrStatus_invalid_timing, IrStatus_invalid_polarity, IrStatus_checksum_error } IrStatus;
typedef enum { NecDecodeMode_automatic, NecDecodeMode_standard, NecDecodeMode_extended } NecDecodeMode;

#define IR_CAPACITY 68
/* mark=true means carrier present; hardware demodulator output is active-low. */
typedef struct { uint32_t duration_us; bool mark; } IrPulse;
typedef struct { IrPulse pulses[IR_CAPACITY]; size_t count; uint32_t carrier_hz; } IrSignal;
typedef struct { uint16_t address; uint8_t command; bool extended, repeat; } NecFrame;
IrStatus encode_nec(const NecFrame *frame, IrSignal *signal);
IrStatus decode_nec(const IrPulse *pulses, size_t count, NecFrame *frame, NecDecodeMode mode, uint8_t tolerance_percent);
const char *ir_status_name(IrStatus status);
