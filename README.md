# BaconZero

BaconZero is a portable low-power embedded wireless experimentation platform for learning embedded systems, RF communication, infrared communication, RFID/NFC technologies, RTOS-based firmware, and custom PCB development.

Inspired by handheld multi-tool devices such as Flipper Zero, BaconZero focuses on modular hardware, efficient firmware design, and practical wireless experimentation in a compact form factor.

## Stage 1 Features

The first development stage focuses on integrating:

- two nRF24L01+ 2.4 GHz transceivers
- RFID / NFC interaction
- Sub-GHz communication using Texas Instruments CC1101
- Infrared transmit and receive capabilities
- Battery-powered portable operation
- RTOS-based embedded firmware architecture

## Current Stage 1 Scaffold

This repository includes a buildable host firmware scaffold under `firmware/`:

- platform GPIO/SPI/timing interfaces
- host SPI emulators for nRF24L01+ and CC1101
- multi-instance nRF24L01+ driver
- CC1101 register/TX/RX/RSSI driver boundary
- IR capture/replay timing API
- RFID/NFC frontend API placeholder
- event queue, logging, app, radio, UI, and power boundaries
- CTest smoke tests

Build and test:

```powershell
cmake --preset host
cmake --build --preset host
ctest --preset host
```

Run the host smoke executable:

```powershell
.\build-host\firmware\baconzero_host_smoke.exe
```

## nice!nano Hardware Build

The hardware target is nice!nano v2 with its Adafruit-compatible UF2 bootloader,
S140 v6.1.1, and FreeRTOS 11.3.0. ARM GNU Toolchain, Ninja, CMake, Python, and an
internet connection for the first FreeRTOS fetch are required.

```powershell
cmake --preset nice-nano
cmake --build --preset nice-nano
```

The build creates:

```text
build-nice-nano/firmware/artifacts/baconzero_nice_nano.hex
build-nice-nano/firmware/artifacts/baconzero_nice_nano.bin
build-nice-nano/firmware/artifacts/baconzero_nice_nano.uf2
```

Enter the UF2 bootloader by resetting the board twice, then flash the mounted
`NICENANO` volume with the guarded build target:

```powershell
cmake --build --preset nice-nano --target flash-nice-nano
```

The first hardware image starts FreeRTOS and blinks the board status LED every
500 ms. External radio, IR, RFID/NFC, display, and input pins remain unassigned.

## Project Goals

BaconZero is built as a learning platform for exploring:

- Embedded firmware development
- Low-power system design
- RF communication protocols
- Infrared communication systems
- Signal analysis and packet experimentation
- Custom PCB design
- Portable hardware product development

## Planned Hardware Architecture

```text
MCU
|-- RFID / NFC
|-- CC1101 RF module
|-- nRF24L01+ #1
|-- nRF24L01+ #2
|-- Infrared TX/RX
|-- Display & input
|-- Battery management
`-- Expandable interfaces
```

## Future Plans

Future revisions may include:

- BLE connectivity
- Wireless analysis tools
- OTA firmware updates
- Additional radio modules
- Enhanced UI and storage support

## Disclaimer

BaconZero is intended for educational purposes, interoperability testing, and authorized security research only. Users are responsible for complying with local laws and regulations regarding wireless communication and signal transmission.
