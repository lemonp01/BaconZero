# BaconZero v1.0.0

Embedded wireless experimentation firmware for **nRF52840 + FreeRTOS + CC1101 + two nRF24L01+ modules + NFC + infrared + OLED/buttons**, with a desktop simulator for development without hardware.

The software builds and its portable tests pass. **Custom PCB wiring and the RFID/NFC reader model are still pending.** The included pin map is an explicit reference configuration, and PN532 is the provisional external NFC reader. The reference firmware has not been flashed or tested on physical hardware.

## Run on your computer

Requires a C11 compiler on macOS or Linux, Make, and Python 3.9 or later. No packages or network access are needed for the simulator.

```sh
make
./build/host/baconzero
# Or run a reproducible demonstration:
make demo
# Preview the on-device menu:
make ui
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
activity 0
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
| 2.4 GHz activity monitor | Receive-only nRF24L01+ threshold-hit snapshots, serial command and scrolling OLED summary |
| PN532 over I2C | Probe/initialize, ISO14443A UID scan (4/7/10 bytes), RF field control, frame validation, bounded recovery |
| Infrared | Standard/extended NEC encode/decode and repeat recognition; PWM transmit and timestamped active-low demodulated receive |
| Power | Optional SAADC battery measurement, approximate single-cell Li-ion percentage, low/critical hysteresis, critical-battery transmit inhibition, peripheral standby |
| Handheld UI | SSD1306 128×64 OLED, three debounced buttons, menus, scrolling results, radio presets, NEC learn/replay and sleep/wake |
| Runtime | FreeRTOS device, serial and button tasks; bounded queues, 115200-baud console, status LED, watchdog and failure hooks |
| Developer apps | Shared serial/menu command extensions, working `hello` app and a separate simulated Wi-Fi example |

NFC support means reading identifiers, not reading protected card contents, cloning, or emulation. A PN532 does not cover 125 kHz RFID. The nRF52840's internal NFC peripheral is not used as a reader. SSD1306 I2C is the reference display; custom PCB display/button pin assignments still require confirmation. BLE, OTA, persistent capture storage, arbitrary RF waveform recording, and deep System OFF are outside this version.

## Wiring: how the nRF52840 connects to each module

The nRF52840 is the only controller. Every module hangs off one of its buses or GPIO pins, and everything shares 3.3 V logic and a common ground.

```text
                                  +---------------------+
   USB-serial adapter <-- UART0 --|                     |-- SPI2 (shared SCK/MOSI/MISO) --+-- CC1101          (own CS)
                                  |                     |                                 +-- nRF24L01+ #0    (own CSN + CE)
   SSD1306 OLED       <-- TWIM1 --|      nRF52840       |                                 +-- nRF24L01+ #1    (own CSN + CE)
                                  |   (FreeRTOS, 1 MCU) |
   PN532 NFC reader   <-- TWI0 ---|                     |-- PWM0 ---------> IR LED driver (transistor + LED)
                                  |                     |<- GPIOTE/TIMER3 - IR receiver   (38 kHz, demodulating)
   3 buttons to GND   --- GPIO -->|                     |
   Status LED         <-- GPIO ---|                     |<- SAADC --------- Battery divider (optional)
                                  +---------------------+
```

The pins below are the **reference wiring** from `firmware/nrf52840/board_reference.h`. It is example wiring for building and testing, not a confirmed PCB layout. To use your own pins, copy that file to `board_custom.h`, change the macros, and build with `--board`; see [Build firmware](#build-firmware). The **nice!nano** column is the built-in `board_promicro.h` (`--promicro`). Pin numbers are written as port.pin, with the firmware's logical number (`port × 32 + pin`) in brackets. `-1` means not connected.

### Serial console (UART0, 115200 8N1)

| nRF52840 | Reference | nice!nano | Connect to | Macro |
| --- | --- | --- | --- | --- |
| UART TX | P0.06 (6) | P0.06 (6) | Adapter RX | `BZ_UART_TX` |
| UART RX | P0.08 (8) | P0.08 (8) | Adapter TX | `BZ_UART_RX` |
| GND | GND | GND | Adapter GND | |

Use a 3.3 V USB-serial adapter, crossing TX to RX. UART is required: the build rejects a board file without it.

### Shared SPI bus (SPI2, mode 0, 1 MHz)

All three radios share SCK, MOSI and MISO. Each radio has its own chip select, and each nRF24 also has its own CE.

| nRF52840 | Reference | nice!nano | Connect to | Macro |
| --- | --- | --- | --- | --- |
| SCK | P1.15 (47) | P0.17 (17) | SCK of all three radios | `BZ_SPI_SCK` |
| MOSI | P1.13 (45) | P0.20 (20) | MOSI / SI of all three radios | `BZ_SPI_MOSI` |
| MISO | P1.14 (46) | P0.22 (22) | MISO / SO of all three radios | `BZ_SPI_MISO` |

### CC1101 sub-GHz radio

| CC1101 pin | Reference | nice!nano | Macro / note |
| --- | --- | --- | --- |
| VCC | 3.3 V | 3.3 V | |
| GND | GND | GND | |
| SCK, MOSI (SI), MISO (SO) | shared SPI bus | shared SPI bus | see above |
| CSN | P0.26 (26) | P1.11 (43) | `BZ_CC_CS` |
| GDO0, GDO2 | not connected | not connected | The driver polls the chip instead |

### nRF24L01+ radio #0 and #1

| nRF24 pin | Radio #0 reference | Radio #1 reference | Radio #0 nice!nano | Radio #1 nice!nano | Macro / note |
| --- | --- | --- | --- | --- | --- |
| VCC | 3.3 V | 3.3 V | 3.3 V | 3.3 V | Add a 10 µF capacitor at each module, more for PA/LNA versions |
| GND | GND | GND | GND | GND | |
| SCK, MOSI, MISO | shared SPI bus | shared SPI bus | shared SPI bus | shared SPI bus | see above |
| CSN | P0.27 (27) | P0.28 (28) | P1.00 (32) | P1.06 (38) | `BZ_NRF0_CS`, `BZ_NRF1_CS` |
| CE | P1.02 (34) | P1.03 (35) | P0.24 (24) | P1.04 (36) | `BZ_NRF0_CE`, `BZ_NRF1_CE` |
| IRQ | not connected | not connected | not connected | not connected | The driver polls status |

### PN532 NFC reader (TWI0 I2C, 100 kHz, address 0x24)

| PN532 pin | Reference | nice!nano | Macro / note |
| --- | --- | --- | --- |
| VCC | per module (3.3 V or 5 V) | | Check your breakout's level shifting |
| GND | GND | | |
| SDA | P0.30 (30) | -1 | `BZ_NFC_SDA`; external pull-up |
| SCL | P0.31 (31) | -1 | `BZ_NFC_SCL`; external pull-up |
| RSTPDN | -1 | -1 | `BZ_NFC_RESET`, optional active-low reset |
| IRQ | not connected | not connected | |

Set the module's mode switches or jumpers to I2C.

### SSD1306 OLED (TWIM1 I2C, 400 kHz, address 0x3C)

| OLED pin | Reference | nice!nano | Macro / note |
| --- | --- | --- | --- |
| VCC, GND | 3.3 V, GND | | |
| SDA | P1.00 (32) | -1 | `BZ_OLED_SDA` |
| SCL | P1.01 (33) | -1 | `BZ_OLED_SCL` |
| RES | -1 | -1 | `BZ_OLED_RESET`, optional |

The OLED has its own bus, separate from the PN532. Most OLED modules already include I2C pull-ups.

### Buttons and status LED

| Part | Reference | nice!nano | Wiring | Macro |
| --- | --- | --- | --- | --- |
| Previous button | P0.24 (24) | -1 | GPIO to button to GND | `BZ_BUTTON_PREVIOUS` |
| Next button | P0.12 (12) | -1 | GPIO to button to GND | `BZ_BUTTON_NEXT` |
| Select / Back button | P0.11 (11) | -1 | GPIO to button to GND | `BZ_BUTTON_SELECT` |
| Status LED | P0.13 (13), active low | P0.15 (15), active high | Through a series resistor | `BZ_STATUS_LED`, `BZ_STATUS_LED_ACTIVE_LOW` |

The firmware enables internal pull-ups on the buttons. With the OLED enabled, all three buttons are required.

### Infrared (38 kHz NEC)

| Part | Reference | nice!nano | Wiring | Macro |
| --- | --- | --- | --- | --- |
| IR transmit | P0.04 (4) | -1 | GPIO to an NPN or MOSFET driver; that stage switches the IR LED and its current-limiting resistor | `BZ_IR_TX` |
| IR receive | P0.05 (5) | -1 | Output of a 38 kHz demodulating receiver (active low), powered from 3.3 V | `BZ_IR_RX` |

Do not drive the IR LED straight from the GPIO. A bare photodiode will not work as the receiver.

### Battery measurement (optional, SAADC)

| Part | Reference | nice!nano | Wiring | Macro |
| --- | --- | --- | --- | --- |
| Battery input | -1 (off) | -1 (off) | Cell + to Rtop to AIN node to Rbottom to GND | `BZ_BATTERY_AIN` (0–7, an analog input number, not a GPIO) |
| Divider ratio | 2000 | 2000 | `(Rtop + Rbottom) / Rbottom × 1000` | `BZ_BATTERY_DIVIDER_MILLI` |

AIN0–AIN7 are P0.02, P0.03, P0.04, P0.05, P0.28, P0.29, P0.30 and P0.31. In the reference wiring, AIN2–AIN4, AIN6 and AIN7 share pins with IR, nRF24 #1 CSN and NFC, so use AIN0, AIN1 or AIN5. Never connect a Li-ion cell straight to an analog pin.

The build checks pins when it compiles. It rejects out-of-range pins, any pin used twice, a battery pin that clashes with another signal, and half-wired buses. It does not know your PCB, so avoid USB, QSPI flash, reset and the NFC antenna pins P0.09/P0.10. [Hardware configuration and bring-up](docs/hardware.md) covers electrical details and the first power-on checks.

## Device controls and developer guide

Use Previous/Next to navigate, short Select to open/apply, and hold Select to go back. The menu operates without a connected computer. [Handheld controls and wiring](docs/handheld.md) describe the supported OLED and buttons.

Copy `examples/function_template/my_app.c` and `.h` for a new C command. See the [developer guide](docs/developer-guide.md) for adding applications, menu actions, hardware drivers, and building your own firmware. Run `make wifi-example` for the compiled extension demonstration; its data is explicitly simulated, and real Wi-Fi scanning requires an additional Wi-Fi module.

## Build firmware

Install the [Arm GNU Toolchain](https://developer.arm.com/Tools%20and%20Software/GNU%20Toolchain) for `arm-none-eabi`. The build was checked with GCC 13.3.1. Dependencies are pinned and verified by SHA-256; they stay under the ignored `.deps/` directory.

```sh
python3 tools/fetch_deps.py
# Compile the example wiring explicitly:
python3 tools/build_firmware.py --reference-board
# If the compiler is not on PATH, add --toolchain /path/to/toolchain/bin
```

Output: `build/nrf52840/reference/baconzero.{elf,hex,bin,map}` and `board.txt`. This image starts at flash address zero and reserves no SoftDevice or bootloader region.

For your PCB, copy `firmware/nrf52840/board_reference.h` to `firmware/nrf52840/board_custom.h`, enter its actual connections, and build with:

```sh
python3 tools/build_firmware.py --board firmware/nrf52840/board_custom.h
```

Read [hardware configuration and bring-up](docs/hardware.md) before programming a board. There is no automatic flash or erase step. Settings live in RAM and reset to their defaults after reboot.

## Verification and internals

```sh
make -j4 test       # Driver, codec, power, application, and CLI checks
make -j4 sanitize   # AddressSanitizer and UndefinedBehaviorSanitizer
```

GitHub Actions is configured to repeat host tests and build the reference firmware. It has not been run remotely as part of this local implementation.

- [Receive-only activity monitor](docs/activity-monitor.md)
- [Developer guide](docs/developer-guide.md)
- [OLED and button controls](docs/handheld.md)
- [Architecture and protocol profiles](docs/architecture.md)
- [Console reference](docs/commands.md)
- [Hardware configuration](docs/hardware.md)
- [Validation and remaining hardware checks](docs/validation.md)

BaconZero is intended for learning, interoperability testing, and authorized research. Use frequency settings, RF modules, and antennas appropriate to your hardware and local transmission rules.

