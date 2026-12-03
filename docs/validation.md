# Version 1 validation

Local validation performed on the development machine:

- C11 host build with `-Wall -Wextra -Wpedantic -Werror`.
- Eleven standalone test executables: activity monitor, application, buttons, CC1101, display, extensions, handheld, infrared, nRF24L01+, PN532, and battery policy.
- End-to-end CLI tests for command files, output, error exit status, malformed input, radio routing, NFC/IR simulation, and battery/standby behavior.
- AddressSanitizer and UndefinedBehaviorSanitizer runs of the same tests.
- ARM Cortex-M4F compilation and linking using Arm GNU GCC 13.3.1, producing ELF, Intel HEX, binary, and a linker map for the explicit reference configuration.
- Inspection of interrupt-handler symbols, vector table, flash/RAM segments, and stack/heap bounds in the ARM ELF.
- Rejection of duplicate/out-of-range pins and ADC conflicts; a second ARM build with ADC enabled and NFC/status button/LED disabled.
- OLED/button pin/address validation (10 host compile cases), plus an ARM build using an older board header with no OLED macros.
- Checksum-verified extraction of all three pinned dependencies from their upstream archives; repeated setup leaves verified directories intact.

The reference build uses approximately 32 KiB flash and 76 KiB static RAM including the 64 KiB FreeRTOS allocation pool, with separate 4 KiB C-library heap and 4 KiB main-stack reservations. Exact values are printed by the compiler and recorded in the linker map; custom features/configuration can change them.

## What tests cover

Radio fake transports check register programming, payload boundaries, distinct instances, valid and malformed packets, CRC/error flags, timeout cleanup, sleep/wake, and transport failures. PN532 tests validate known command frames, ACK/checksum/length parsing, UID lengths, finite polling, no-target results, and error recovery. NEC tests cover standard and extended frames, repeat frames, timing tolerance, polarity, invalid lengths, and inverse-byte checks. Power tests cover invalid samples, interpolation, threshold transitions, and hysteresis. Application tests check complete input validation before side effects and standby/critical-battery behavior.

The simulator intentionally adds virtual loopback/inboxes and fast timeouts; these are not evidence of a physical radio link. Portable tests do not execute memory-mapped nRF52840 peripherals. The firmware build confirms source/toolchain/linker compatibility, not board operation.

Button tests cover debounce, hold/release suppression, chords, and timer rollover. Display tests verify initialization/page data, clipping, and failed-write recovery. Handheld tests cover nested menus, editing, transmit confirmation/cancel, IR learning/replay, battery checks, and sleep/wake. The separate Wi-Fi example is simulated; extension tests verify bounded output and untrusted SSID handling.

## Still needs the actual hardware

Custom pin assignments, the exact RFID/NFC module, electrical signals, analog calibration, radio matching, IR timing/polarity, watchdog resets, and current consumption must be verified on the PCB. No board was connected or flashed. Hardware bring-up steps are in `hardware.md`. SSD1306/button software is implemented but has not been exercised on the physical PCB. 125 kHz RFID and an external Wi-Fi hardware adapter are not implemented. The included CI workflow has not yet executed on GitHub.

## Pinned dependencies

| Dependency | Version | Purpose | Upstream license |
| --- | --- | --- | --- |
| [Nordic nrfx](https://github.com/NordicSemiconductor/nrfx/tree/v3.10.0) | v3.10.0 | MDK device registers, startup, SystemInit/errata support | See the upstream MDK/source notices and license files |
| [FreeRTOS-Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/V11.2.0) | V11.2.0 | Scheduler, queues, heap_4, GCC ARM_CM4F port | MIT |
| [Arm CMSIS](https://github.com/ARM-software/CMSIS_5/tree/5.9.0) | 5.9.0 | Cortex-M core headers | Apache-2.0 |

SHA-256 hashes are part of `tools/fetch_deps.py`. Sources and their license notices remain in `.deps/` and are not vendored into this repository. The simulator uses the C standard library and POSIX monotonic clock on macOS/Linux. Firmware and host application sources are C11; the firmware links with `arm-none-eabi-gcc` without libstdc++.

Activity monitor tests verify no TX commands or automatic acknowledgements, RX settling, all 84 channel counts, restored channel/power state, and failure injection at every SPI/CE operation, including cleanup. Application/UI/CLI tests verify synthetic labels, limits, scrolling, and unavailable/standby handling. These checks do not establish physical RF sensitivity or calibration.
