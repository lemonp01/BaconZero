# BaconZero v1.0.0

Embedded wireless experimentation firmware for **nRF52840 + FreeRTOS + CC1101 + two nRF24L01+ modules + NFC + infrared**, with a desktop simulator for development without hardware.

The software builds and its portable tests pass. **Custom PCB wiring and the RFID/NFC reader model are still pending.** The included pin map is an explicit reference configuration, and PN532 is the provisional external NFC reader. The reference firmware has not been flashed or tested on physical hardware.

## Run on your computer

Requires a C++17 compiler, Make, and Python 3.9 or later. No packages or network access are needed for the simulator.

```sh
make
./build/host/baconzero
# Or run a reproducible demonstration:
make demo
```

Type `help` for commands, or `quit` to exit the simulator.

```text
status
nfc scan
cc1101 freq 433920000
cc1101 tx 4241434F4E
cc1101 rx 100
nrf 0 channel 40
nrf 1 channel 40
nrf 0 tx 48656C6C6F
nrf 1 rx 100
ir tx 0x10 0x20
ir rx 100
sleep
wake
```

The simulator loops CC1101 and IR transmissions back and delivers matching nRF packets to the other virtual radio. **Those sequential loopback commands are a simulator demonstration.** On hardware, a remote matching transmitter must send during an active receive window. Radio commands are serialized; the firmware does not provide concurrent dual-radio capture or a radio bridge.

## Implemented scope

| Module | Version 1 behavior |
| --- | --- |
| CC1101 | Probe, tune, transmit/receive packets, CRC and FIFO checks, RSSI, sleep; 26 MHz crystal and fixed 2-FSK profile; maximum 61 payload bytes |
| Two nRF24L01+ | Independent channel/address settings, transmit/receive, sleep; 1 Mbit/s, CRC16, fixed 32-byte on-air envelope carrying 1–31 bytes |
| PN532 over I2C | Probe/initialize, ISO14443A UID scan (4/7/10 bytes), RF field control, frame validation, bounded recovery |
| Infrared | Standard/extended NEC encode/decode and repeat recognition; PWM transmit and timestamped active-low demodulated receive |
| Power | Optional SAADC battery measurement, approximate single-cell Li-ion percentage, low/critical hysteresis, critical-battery transmit inhibition, peripheral standby |
| Runtime | FreeRTOS device and serial tasks, bounded command queue, 115200-baud console, optional status button/LED, watchdog, stack/heap failure hooks |

NFC support means reading identifiers, not reading protected card contents, cloning, or emulation. A PN532 does not cover 125 kHz RFID. The nRF52840's internal NFC peripheral is not used as a reader. Display support awaits the actual display specification. BLE, OTA, persistent capture storage, arbitrary RF waveform recording, and deep System OFF are outside this version.

## Build firmware

Install the [Arm GNU Toolchain](https://developer.arm.com/Tools%20and%20Software/GNU%20Toolchain) for `arm-none-eabi`. The build was checked with GCC 13.3.1. Dependencies are pinned and verified by SHA-256; they stay under the ignored `.deps/` directory.

```sh
python3 tools/fetch_deps.py
# Compile the example wiring explicitly:
python3 tools/build_firmware.py --reference-board
# If the compiler is not on PATH, add --toolchain /path/to/toolchain/bin
```

Output: `build/nrf52840/reference/baconzero.{elf,hex,bin,map}` and `board.txt`. This image starts at flash address zero and reserves no SoftDevice or bootloader region.

For your PCB, copy `firmware/nrf52840/board_reference.hpp` to `firmware/nrf52840/board_custom.hpp`, enter its actual connections, and build with:

```sh
python3 tools/build_firmware.py --board firmware/nrf52840/board_custom.hpp
```

Read [hardware configuration and bring-up](docs/hardware.md) before programming a board. There is no automatic flash or erase step. Settings live in RAM and reset to their defaults after reboot.

## Verification and internals

```sh
make -j4 test       # Driver, codec, power, application, and CLI checks
make -j4 sanitize   # AddressSanitizer and UndefinedBehaviorSanitizer
```

GitHub Actions is configured to repeat host tests and build the reference firmware. It has not been run remotely as part of this local implementation.

- [Architecture and protocol profiles](docs/architecture.md)
- [Console reference](docs/commands.md)
- [Hardware configuration](docs/hardware.md)
- [Validation and remaining hardware checks](docs/validation.md)

BaconZero is intended for learning, interoperability testing, and authorized research. Use frequency settings, RF modules, and antennas appropriate to your hardware and local transmission rules.

