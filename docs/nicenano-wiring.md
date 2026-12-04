# Wiring BaconZero to a nice!nano v2

This goes with `firmware/nrf52840/board_nicenano.h`. Build it with:

```sh
python3 tools/build_firmware.py --board firmware/nrf52840/board_nicenano.h --uf2
```

Keep `--uf2`. It makes `build/nrf52840/custom-uf2/baconzero.uf2`, placed at 0x26000 after the nice!nano's bootloader. Double-tap RST and drag that file onto the `NICENANO` USB drive.

## How to read the nice!nano labels

Each pin hole has a small three-digit number printed next to it, such as `022` or `104`.

- The first digit is the **port** (0 or 1) and the last two digits are the **pin**. So `022` means P0.22 and `104` means P1.04.
- In the firmware, a pin is written as `port × 32 + pin`. For example, `104` is 1×32+4 = **36**. You never need to work this out when wiring: just match the printed label.
- Along the two long edges there are 12 holes on each side. There are also **3 holes in the middle** (`101`, `102`, `107`) and **2 small square pads on the back** (`012`, `026`).
- `VCC` is the 3.3 V output for your modules. `GND` is ground. There are several GND holes, and you can use any of them.

## Wiring table

Every module also needs **VCC → module VCC/3.3V** and **GND → module GND**. Do not use `RAW` or `B+` to power the modules.

| Module | Module pin | nice!nano label | Where on the board |
| --- | --- | --- | --- |
| SSD1306 OLED | SDA | `017` | Left edge |
| | SCL | `020` | Left edge |
| CC1101 | SCK | `022` | Left edge, shared SPI |
| | MOSI (SI) | `024` | Left edge, shared SPI |
| | MISO (SO / GDO1) | `100` | Left edge, shared SPI |
| | CSN | `104` | Left edge |
| | GDO0 / GDO2 | not connected | |
| nRF24L01 #1 | SCK / MOSI / MISO | `022` / `024` / `100` | Same wires as the CC1101 |
| | CSN | `106` | Left edge |
| | CE | `111` | Right edge |
| | IRQ | not connected | |
| Buttons (other leg to GND) | Previous | `113` | Right edge |
| | Next | `115` | Right edge |
| | Select (hold = Back) | `002` | Right edge |
| IR transmitter | Driver input (transistor base/gate via resistor) | `011` | Left edge |
| IR receiver (38 kHz, e.g. TSOP) | OUT | `029` | Right edge |
| USB-serial adapter (3.3 V) | Adapter RX | `006` | Left edge (nice!nano TX) |
| | Adapter TX | `008` | Left edge (nice!nano RX) |
| nRF24L01 #2 (optional) | SCK / MOSI / MISO | `022` / `024` / `100` | Same wires as above |
| | CSN | `101` | Middle hole |
| | CE | `102` | Middle hole |
| PN532 (optional, I2C mode) | SDA | `012` | Pad on the back |
| | SCL | `026` | Pad on the back |
| Status LED | none | onboard blue LED | Nothing to wire |
| Battery | none | `B+` / `B-` | Read internally (see below) |

Free pins left over: `031` (right edge) and `107` (middle hole).

## Pins left alone on purpose

- `009` and `010`: these are the chip's NFC antenna pins. They need a special setting (UICR) to act as normal pins.
- `RST`: reset.
- P0.13: switches the `VCC` output on and off. It has no hole of its own.
- P0.15: the onboard blue LED. The firmware uses it as the status light.

## Trade-offs

- **Fast and slow pins.** Ten of the edge pins (`104 106 111 113 115 002 029 031 009 010`) and the middle holes are "low-frequency" pins. Nordic recommends keeping signals faster than 10 kHz off them. The SPI clock and data, both I2C buses, the UART and the 38 kHz IR carrier are all on fast pins. Chip selects, CE, buttons and the IR receiver are slow, so they are on low-frequency pins.
- **Only 8 fast pins on the edge.** OLED (2), SPI (3), UART (2) and IR TX (1) use all 8. That is why the PN532 is on the two fast pads on the back, which are harder to solder. If you skip the PN532, set `BZ_NFC_SDA` and `BZ_NFC_SCL` to `-1`.
- **Second nRF24** uses the middle holes. If you skip it, set `BZ_NRF1_CS` and `BZ_NRF1_CE` to `-1`.

## Battery

The nice!nano v2 has no battery-sense pin. It measures the battery inside the chip, on its VDDH supply (ZMK's nice!nano v2 board uses `zmk,battery-nrf-vddh`). The v1 used a divider on P0.04 instead. BaconZero reads it the same way (`BZ_BATTERY_VDDH 1`), so there is nothing to wire. **Never wire the battery to an analog pin.** On USB power with no battery the reading is above 4.35 V, and the firmware shows the battery as "unknown".

## Before you flash: two things to know

1. **VCC switch.** On the nice!nano v2, P0.13 must be driven **high** for the `VCC` pin to output 3.3 V (ZMK's v2 board does this). BaconZero now does this at startup (`BZ_EXT_POWER 13`), so modules wired to `VCC` get power as soon as the firmware runs.
2. **Bootloader.** Always build with `--uf2`. That places the app at 0x26000, after the nice!nano's UF2 bootloader and S140 v6 SoftDevice. A build without `--uf2` starts at flash address 0: it will not work from the USB drive, and flashing it with an SWD probe would **erase the bootloader**.
