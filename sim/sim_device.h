#pragma once
#include "baconzero/device.h"
typedef struct {
 Device device; uint64_t started_;
 /* Synthetic threshold-hit percentages, independent for each virtual radio. */
 uint8_t activity_percent_[2][ACTIVITY_CHANNELS];
 Packet inbox_[3][3]; unsigned counts_[3];
 uint32_t tuning_[3]; uint8_t addresses_[2][5];
 TypeATag tag_; IrSignal ir_; bool have_ir_,sleeping_; uint16_t battery_;
} SimDevice;
void sim_device_init(SimDevice *self);
Result sim_inject(SimDevice*,Radio,const uint8_t*,size_t);
