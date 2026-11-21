#include "ir_hal.hpp"

#include "FreeRTOS.h"
#include "task.h"
#include "nrf.h"

#include <cstddef>
#include <cstdint>

// Peripheral definitions/behavior: Nordic nRF52840 Product Specification,
// PWM decoder EasyDMA, GPIOTE, PPI and TIMER chapters:
// https://docs-be.nordicsemi.com/bundle/nRF52840_PS_v1.8/raw/resource/enus/nRF52840_PS_v1.8.pdf
namespace baconzero {
namespace {
constexpr std::uint32_t pwm_top = 421; // 16 MHz / 421 = 38004.75 Hz.
constexpr std::size_t dma_capacity = 4096;
constexpr std::uint32_t idle_us = 12000;
constexpr std::uint32_t max_frame_us = 100000;
alignas(4) std::uint16_t tx_samples[dma_capacity];
int tx_gpio = -1;
int rx_gpio = -1;
bool busy = false;

volatile bool rx_active = false;
volatile bool rx_started = false;
volatile bool rx_overflow = false;
volatile bool rx_done = false;
volatile bool rx_previous_mark = false;
volatile std::uint32_t rx_last_edge = 0;
volatile std::size_t rx_count = 0;
volatile std::uint32_t rx_durations[IrSignal::capacity];
volatile bool rx_marks[IrSignal::capacity];

NRF_GPIO_Type* port(int pin) noexcept { return pin < 32 ? NRF_P0 : NRF_P1; }
unsigned pin_index(int pin) noexcept { return static_cast<unsigned>(pin) & 31u; }
bool pin_valid(int pin) noexcept { return pin >= 0 && pin <= 47; }
bool rx_mark() noexcept { return (port(rx_gpio)->IN & (1u << pin_index(rx_gpio))) == 0; }

TickType_t timeout_ticks(std::uint32_t milliseconds) noexcept {
    const auto value = pdMS_TO_TICKS(milliseconds);
    return value ? value : 1;
}

void stop_receiver() noexcept {
    NVIC_DisableIRQ(GPIOTE_IRQn);
    NRF_GPIOTE->INTENCLR = GPIOTE_INTENCLR_IN0_Msk;
    NRF_GPIOTE->CONFIG[0] = 0;
    NRF_PPI->CHENCLR = 1u;
    NRF_TIMER3->TASKS_STOP = 1;
    NRF_TIMER3->TASKS_SHUTDOWN = 1;
    NRF_GPIOTE->EVENTS_IN[0] = 0;
    NVIC_ClearPendingIRQ(GPIOTE_IRQn);
    rx_active = false;
    __DMB();
}

void stop_transmitter() noexcept {
    if (NRF_PWM0->ENABLE) {
        NRF_PWM0->TASKS_STOP = 1;
        // STOP completes at the current carrier period's end (<27 us). The
        // bounded wait also handles a failed peripheral without hanging a task.
        const auto start = xTaskGetTickCount();
        while (!NRF_PWM0->EVENTS_STOPPED &&
               static_cast<TickType_t>(xTaskGetTickCount() - start) < timeout_ticks(2)) {
            vTaskDelay(1);
        }
    }
    NRF_PWM0->ENABLE = 0;
    NRF_PWM0->PSEL.OUT[0] = 0xffffffffu;
    if (pin_valid(tx_gpio)) port(tx_gpio)->OUTCLR = 1u << pin_index(tx_gpio);
}
} // namespace

bool ir_hal_init(int tx_pin, int rx_pin) noexcept {
    if (busy || !pin_valid(tx_pin) || !pin_valid(rx_pin) || tx_pin == rx_pin) return false;
    // Initialization is allowed before the scheduler starts: no running PWM is
    // expected and no RTOS API is needed for this shutdown/configuration path.
    NVIC_DisableIRQ(GPIOTE_IRQn);
    NRF_GPIOTE->INTENCLR = GPIOTE_INTENCLR_IN0_Msk;
    NRF_GPIOTE->CONFIG[0] = 0;
    NRF_PPI->CHENCLR = 1u;
    NRF_TIMER3->TASKS_STOP = 1;
    NRF_TIMER3->TASKS_SHUTDOWN = 1;
    NRF_PWM0->ENABLE = 0;
    NRF_PWM0->PSEL.OUT[0] = 0xffffffffu;
    if (pin_valid(tx_gpio)) port(tx_gpio)->OUTCLR = 1u << pin_index(tx_gpio);
    tx_gpio = tx_pin;
    rx_gpio = rx_pin;
    port(tx_gpio)->OUTCLR = 1u << pin_index(tx_gpio);
    port(tx_gpio)->PIN_CNF[pin_index(tx_gpio)] =
        (GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos) |
        (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos);
    port(rx_gpio)->PIN_CNF[pin_index(rx_gpio)] =
        (GPIO_PIN_CNF_DIR_Input << GPIO_PIN_CNF_DIR_Pos) |
        (GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos) |
        (GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos);
    // Priority 2 is above the FreeRTOS syscall threshold. This ISR deliberately
    // never calls FreeRTOS; PPI captures timestamps even during CPU interrupts.
    NVIC_SetPriority(GPIOTE_IRQn, 2);
    rx_active = false;
    return true;
}

bool ir_hal_transmit(const IrSignal& signal, std::uint32_t timeout_ms) noexcept {
    if (busy || !pin_valid(tx_gpio) || signal.carrier_hz != 38000 ||
        signal.count == 0 || signal.count > signal.pulses.size() ||
        timeout_ms == 0 || timeout_ms > 60000) return false;

    std::uint32_t elapsed_us = 0;
    std::size_t sample_count = 0;
    // Convert cumulative envelope times to carrier periods, avoiding cumulative
    // rounding drift. Timing error is at most one carrier period per edge.
    for (std::size_t i = 0; i < signal.count; ++i) {
        const auto duration = signal.pulses[i].duration_us;
        if (duration == 0 || duration > max_frame_us - elapsed_us) return false;
        elapsed_us += duration;
        const auto end_sample = static_cast<std::size_t>((elapsed_us * 16u + pwm_top / 2u) / pwm_top);
        if (end_sample <= sample_count || end_sample >= dma_capacity) return false;
        const auto value = static_cast<std::uint16_t>(0x8000u |
            (signal.pulses[i].mark ? pwm_top / 3u : 0u));
        while (sample_count < end_sample) tx_samples[sample_count++] = value;
    }
    tx_samples[sample_count++] = 0x8000u; // Final carrier-off period before STOP.
    if (elapsed_us > timeout_ms * 1000u) return false;
    busy = true;
    NRF_PWM0->ENABLE = 0;
    for (unsigned channel = 0; channel < 4; ++channel) NRF_PWM0->PSEL.OUT[channel] = 0xffffffffu;
    NRF_PWM0->PSEL.OUT[0] = static_cast<std::uint32_t>(tx_gpio);
    NRF_PWM0->MODE = PWM_MODE_UPDOWN_Up;
    NRF_PWM0->PRESCALER = PWM_PRESCALER_PRESCALER_DIV_1;
    NRF_PWM0->COUNTERTOP = pwm_top;
    NRF_PWM0->DECODER = (PWM_DECODER_LOAD_Common << PWM_DECODER_LOAD_Pos) |
                        (PWM_DECODER_MODE_RefreshCount << PWM_DECODER_MODE_Pos);
    NRF_PWM0->LOOP = 0;
    NRF_PWM0->SHORTS = PWM_SHORTS_SEQEND0_STOP_Msk;
    NRF_PWM0->INTENCLR = 0xffffffffu;
    NRF_PWM0->SEQ[0].PTR = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(tx_samples));
    NRF_PWM0->SEQ[0].CNT = static_cast<std::uint32_t>(sample_count);
    NRF_PWM0->SEQ[0].REFRESH = 0;
    NRF_PWM0->SEQ[0].ENDDELAY = 0;
    NRF_PWM0->EVENTS_STOPPED = 0;
    NRF_PWM0->EVENTS_SEQEND[0] = 0;
    __DMB();
    NRF_PWM0->ENABLE = PWM_ENABLE_ENABLE_Enabled;
    NRF_PWM0->TASKS_SEQSTART[0] = 1;
    const auto start = xTaskGetTickCount();
    while (!NRF_PWM0->EVENTS_STOPPED &&
           static_cast<TickType_t>(xTaskGetTickCount() - start) < timeout_ticks(timeout_ms)) {
        vTaskDelay(1);
    }
    const bool completed = NRF_PWM0->EVENTS_STOPPED != 0;
    stop_transmitter();
    busy = false;
    return completed;
}

bool ir_hal_receive(IrSignal& signal, std::uint32_t timeout_ms) noexcept {
    signal = {};
    if (busy || !pin_valid(rx_gpio) || timeout_ms == 0 || timeout_ms > 60000) return false;
    busy = true;
    stop_receiver();
    rx_count = 0;
    rx_started = false;
    rx_overflow = false;
    rx_done = false;
    rx_previous_mark = false;
    rx_last_edge = 0;
    NRF_TIMER3->MODE = TIMER_MODE_MODE_Timer;
    NRF_TIMER3->BITMODE = TIMER_BITMODE_BITMODE_32Bit;
    NRF_TIMER3->PRESCALER = 4; // 16 MHz / 2^4 = 1 MHz.
    NRF_TIMER3->INTENCLR = 0xffffffffu;
    NRF_TIMER3->SHORTS = 0;
    NRF_TIMER3->TASKS_CLEAR = 1;
    NRF_PPI->CH[0].EEP = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&NRF_GPIOTE->EVENTS_IN[0]));
    NRF_PPI->CH[0].TEP = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&NRF_TIMER3->TASKS_CAPTURE[0]));
    NRF_GPIOTE->CONFIG[0] =
        (GPIOTE_CONFIG_MODE_Event << GPIOTE_CONFIG_MODE_Pos) |
        (pin_index(rx_gpio) << GPIOTE_CONFIG_PSEL_Pos) |
        ((static_cast<unsigned>(rx_gpio) >> 5) << GPIOTE_CONFIG_PORT_Pos) |
        (GPIOTE_CONFIG_POLARITY_Toggle << GPIOTE_CONFIG_POLARITY_Pos);
    NRF_GPIOTE->EVENTS_IN[0] = 0;
    NVIC_ClearPendingIRQ(GPIOTE_IRQn);
    NRF_TIMER3->TASKS_START = 1;
    NRF_PPI->CHENSET = 1u;
    rx_active = true;
    NRF_GPIOTE->INTENSET = GPIOTE_INTENSET_IN0_Msk;
    NVIC_EnableIRQ(GPIOTE_IRQn);

    const auto start = xTaskGetTickCount();
    while (!rx_overflow && !rx_done &&
           static_cast<TickType_t>(xTaskGetTickCount() - start) < timeout_ticks(timeout_ms)) {
        // Check idle with a coherent interrupt snapshot. If a new edge is
        // pending, let the ISR process it before inferring the frame has ended.
        NVIC_DisableIRQ(GPIOTE_IRQn);
        NRF_TIMER3->TASKS_CAPTURE[1] = 1;
        __DMB();
        if (!NRF_GPIOTE->EVENTS_IN[0] && rx_started && !rx_previous_mark &&
            NRF_TIMER3->CC[1] - rx_last_edge >= idle_us) {
            rx_done = true;
        }
        NVIC_EnableIRQ(GPIOTE_IRQn);
        if (!rx_done) vTaskDelay(1);
    }
    stop_receiver();
    const bool completed = rx_done && !rx_overflow && rx_count > 0;
    if (completed) {
        signal.count = rx_count;
        for (std::size_t i = 0; i < signal.count; ++i) signal.pulses[i] = {rx_durations[i], rx_marks[i]};
    }
    busy = false;
    return completed;
}

void ir_hal_sleep() noexcept {
    if (busy) return;
    stop_receiver();
    stop_transmitter();
}

// Shared IRQ vector is deliberately owned by this target's IR HAL. Other
// buttons use polled GPIO; adding further GPIOTE users requires dispatch here.
extern "C" void GPIOTE_IRQHandler(void) {
    if (!NRF_GPIOTE->EVENTS_IN[0]) return;
    NRF_GPIOTE->EVENTS_IN[0] = 0;
    const auto edge = NRF_TIMER3->CC[0]; // Timestamp latched by PPI, not ISR entry.
    if (!rx_active || rx_done || rx_overflow) return;
    const bool mark = rx_mark();
    if (!rx_started) {
        if (mark) {
            rx_started = true;
            rx_last_edge = edge;
            rx_previous_mark = true;
        }
        return;
    }
    const auto duration = edge - rx_last_edge;
    if (mark == rx_previous_mark || duration == 0) {
        // Missed edges or impossible polarity invalidate this capture.
        rx_overflow = true;
        return;
    }
    if (!rx_previous_mark && duration >= idle_us) {
        rx_done = true;
        return;
    }
    const auto index = rx_count;
    if (index >= IrSignal::capacity) {
        rx_overflow = true;
        return;
    }
    rx_durations[index] = duration;
    rx_marks[index] = rx_previous_mark;
    rx_count = index + 1;
    rx_last_edge = edge;
    rx_previous_mark = mark;
    __DMB();
}
} // namespace baconzero
