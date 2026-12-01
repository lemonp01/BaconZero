# nRF52840 Platform Port

The Stage 1 hardware target is nice!nano v2 with S140 v6.1.1 and its UF2
bootloader. This directory owns startup, linker, GPIO, timing, logging, and
FreeRTOS configuration for that target.

Expected implementation boundary:

- `bzero_gpio_*` maps directly to nRF52840 GPIO registers.
- `bzero_spi_transfer` remains callback-based until external SPI pins are confirmed.
- `bzero_delay_*` uses the DWT cycle counter and FreeRTOS task delays.
- FreeRTOS task creation should be kept in the app/service layer, with drivers remaining non-blocking except for bounded SPI transactions.

The onboard status LED assignment is documented in `docs/pinout.md`. Do not add
external peripheral pin numbers until their wiring is confirmed.
