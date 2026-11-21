#pragma once

#include "baconzero/infrared.hpp"

#include <cstdint>

namespace baconzero {

// Single-owner task API; do not call concurrently or from interrupt context.
// Pins use Nordic absolute numbers: 0..31=P0.00..31, 32..47=P1.00..15.
// TX drives an active-high transistor/LED driver; RX is a demodulating receiver
// with an active-low output. Resources reserved: PWM0, TIMER3, GPIOTE0, PPI0,
// and the GPIOTE interrupt handler. No SoftDevice is present in this target.
bool ir_hal_init(int tx_pin, int rx_pin) noexcept;
bool ir_hal_transmit(const IrSignal& signal, std::uint32_t timeout_ms) noexcept;
bool ir_hal_receive(IrSignal& signal, std::uint32_t timeout_ms) noexcept;
// Powers down the reserved peripherals; subsequent transmit/receive re-enable
// them. Pin configuration remains valid; call init again only to change pins.
void ir_hal_sleep() noexcept;

} // namespace baconzero
