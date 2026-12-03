# BaconZero v1 architecture

```mermaid
flowchart TD
  UART[UART RX interrupt] --> Ring[512-byte ring]
  Ring --> Console[FreeRTOS console task]
  Console --> Queue[4-command queue]
  Buttons[Three buttons] --> Input[Button task / debounce]
  Input --> Events[Bounded event queue]
  Events --> UI[Handheld menu]
  UI --> App
  UI --> OLED[SSD1306 / TWIM1]
  Queue --> App[Application / single device task]
  App --> Device[Device interface]
  Device --> Hardware[nRF52840 hardware backend]
  Device --> Sim[Desktop simulator]
  Hardware --> CC[CC1101]
  Hardware --> N0[nRF24L01+ 0]
  Hardware --> N1[nRF24L01+ 1]
  Hardware --> NFC[PN532]
  Hardware --> IR[NEC IR]
  Hardware --> ADC[Battery SAADC]
```

`src/` and `include/baconzero/` contain dependency-free C11 application logic, radio/NFC drivers, NEC codecs, and battery policy. `sim/` supplies deterministic virtual devices; `firmware/nrf52840/` supplies board peripherals, startup, and FreeRTOS scheduling. Drivers receive explicit C transport/clock callback tables with caller-owned context so protocol tests run on a desktop without mocking memory-mapped registers.

The device task is the sole owner of peripheral commands and OLED writes; the button task only samples GPIO inputs and queues events. This makes shared SPI access deterministic and prevents conflicting chip-select or NFC transactions. Receive commands are synchronous, bounded windows (1–5000 ms at the console), not continuous background sniffers. The serial task can queue subsequent commands while the device task waits. IRQs at priority 2 never call FreeRTOS; the kernel syscall priority threshold is 5.

Core command lines are limited to 192 bytes, radio packets to their FIFO capacities, NFC frames to 262 bytes, and NEC envelopes to 68 pulses. Oversized serial lines and UART overflow are discarded through a line delimiter. The input ring and four-command queue are bounded. Portable protocol paths use fixed arrays; FreeRTOS allocations come from a 64 KiB heap at task/queue creation. Task stacks are 2 KiB (console), 8 KiB (device), 1 KiB (buttons), and 1 KiB (idle); the separate main/interrupt stack reserves 4 KiB.

The watchdog supervises the device task after initialization with a 15-second interval. Individual peripheral waits and protocol timeouts are shorter. A watchdog reset is recovery from a stall, not a substitute for reporting ordinary module errors. A missing radio/NFC module leaves other modules usable, and `wake` re-probes configured devices while retaining tuning/address changes in RAM.

## Handheld and extensions

`Handheld` maps button events to menu actions and the same command parser used by serial. Its result log is bounded to 32 rows of 21 characters. A transmit action requires a separate Select confirmation; pending button presses are discarded during work. NEC learning stores one decoded command in RAM. `Ssd1306` renders a 1024-byte page framebuffer and transfers it through `OledTransport`; the board adapter owns TWIM1 with bounded I2C waits. No display updates occur from an ISR. A failed display is re-probed every three seconds and recovers at the home menu.

`Application` accepts an optional `CommandExtension`. The shipped `user_commands()` callback table implements `hello`. Extensions receive validated tokens, cannot override built-ins, and are blocked during peripheral sleep. See [developer-guide.md](developer-guide.md) for registration, module integration, and the external Wi-Fi reader example.

## Receive-only activity snapshots

`activity <0|1> [samples]` uses the selected nRF24L01+ RPD bit across 84 center frequencies. The same command serves serial and OLED menus. It sets and verifies RX mode with auto-ACK disabled, bounds samples and duration, restores the previous channel/power state, and discards RX FIFO data. The simulator supplies clearly labeled synthetic readings. See [activity-monitor.md](activity-monitor.md) for timing, output interpretation, and failure behavior.

## RF profiles

CC1101 assumes a **26 MHz crystal**. The fixed modem profile is approximately 38.38 kbit/s 2-FSK, ±20.63 kHz deviation, 101.56 kHz receiver bandwidth, four preamble bytes, sync `D391` repeated for 32-bit sync, variable-length packets, CRC16, no whitening, and no address filtering. Length + at most 61 payload bytes + two appended status bytes fits its 64-byte FIFO. FIFO status is read repeatedly to account for changing status values. RX ends in IDLE before the complete FIFO is read. Frequency changes select a nominal 0 dBm PA-table entry for the nearest reference band; matching networks and actual output power need bench verification. [TI CC1101 datasheet](https://www.ti.com/lit/ds/symlink/cc1101.pdf).

Each nRF24L01+ uses a separate transport instance with its own CSN/CE. The default channel is 40 (2440 MHz), address bytes are `42 41 43 4F 4E` in SPI write order, data rate is 1 Mbit/s, CRC is 16 bits, RF power is nominally 0 dBm, and only pipe 0 is enabled. Auto-ack is disabled. A fixed 32-byte payload contains one length byte (1–31), that many application bytes, and zero padding. A matching peer must use this envelope. TX success confirms radio completion, not reception by a peer. [Nordic nRF24L01+ product specification](https://docs-be.nordicsemi.com/bundle/nRF24L01P_PS_v1.0/raw/resource/enus/nRF24L01P_PS_v1.0.pdf).

## NFC and infrared

PN532 uses I2C address `0x24` (7-bit); the `0x48` in its manual is the shifted write address. A ready byte and the complete response frame are read in one transaction. Initialization configures normal SAM mode, disables automatic RATS for UID-only scans, and sets finite passive-activation retries. Failed exchanges attempt a bounded host-ACK abort before the next command. This does not identify a tag's owner or authenticate its UID. [NXP PN532 user manual](https://www.nxp.com/docs/en/user-guide/141520.pdf).

NEC uses a logical carrier envelope, independent of electrical polarity. Hardware TX expands it into a PWM0 DMA sequence at approximately 38.005 kHz and one-third duty cycle; cumulative rounding bounds edge error to one carrier period. RX requires an active-low demodulating receiver. GPIOTE edges trigger TIMER3 captures through PPI, and a short ISR stores durations. A 12 ms idle space ends a frame. A repeat frame contains no address/command and is reported as such; automatic decoding cannot disambiguate an extended address whose bytes are complements from a standard NEC address. [Nordic nRF52840 product specification](https://docs-be.nordicsemi.com/bundle/nRF52840_PS_v1.8/raw/resource/enus/nRF52840_PS_v1.8.pdf).

## Power behavior

`sleep` powers down the radios, turns off the PN532 RF field, and disables IR timing/PWM resources. The serial interface, buttons, and OLED wake instructions remain available. The CPU idles with WFI between RTOS ticks; this is **peripheral standby, not a measured low-current System OFF mode**. If standby partially fails, the application still blocks operations until `wake` reinitializes devices and reports any unavailable modules.

Battery readings are optional and unknown by default. A configured SAADC channel uses offset calibration, 12-bit sampling, internal 0.6 V reference, 1/6 gain, and a board-specified divider ratio. Only plausible 2500–4350 mV values receive an approximate percentage. Critical starts at ≤3350 mV and clears at ≥3450 mV; low starts at ≤3550 mV and clears at ≥3650 mV. Transmissions are inhibited when the measured state is critical. An unknown sensor value does not prevent USB-powered operation. This software is not a charger, battery protector, or calibrated fuel gauge.
