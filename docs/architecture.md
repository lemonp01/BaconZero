# BaconZero Stage 1 Architecture

Stage 1 is organized around a narrow hardware abstraction boundary so the radio, IR, RFID, UI, and power logic can be tested before the nRF52840 board support package is finalized.

## Layers

```text
Application
  UI, radio tools, infrared tools, RFID tools, power

Services
  Event queue, logging, RTOS task definitions

Drivers
  nRF24L01+, CC1101, infrared, RFID/NFC frontend interface

Platform
  GPIO, SPI, timing, host emulators, nRF52840 startup/FreeRTOS port
```

Drivers depend on `firmware/platform/include` and must not call UI code directly.

## Current Implementation

- `bzero_spi_device_t` represents one SPI target and supports independent device instances.
- `nrf24_t` supports two or more nRF24L01+ radios with independent CE, CSN, IRQ, channel, address, payload, TX, and RX state.
- `cc1101_t` provides register access, reset, frequency word calculation, basic TX/RX FIFO operations, and RSSI conversion.
- `ir_t` captures edge durations and replays mark/space timing through a platform callback.
- `rfid_t` exposes the frontend boundary while returning `RFID_STATUS_FRONTEND_NOT_SELECTED` until hardware is selected.
- `bzero_event_queue_t` is a small deterministic queue that can later be mapped to FreeRTOS queues.

## Build

The host scaffold remains the default test build:

```powershell
cmake --preset host
cmake --build --preset host
ctest --preset host
```

The `nice-nano` cross target links the application at `0x26000`, starts
FreeRTOS, and packages a guarded nRF52840-family UF2. The application partition
ends at `0xEC000`; both the linker and packer reject images that would enter the
bootloader-owned storage region. External peripheral pins remain unassigned.
