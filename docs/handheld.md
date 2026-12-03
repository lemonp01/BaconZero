# Buttons and OLED operation

The reference firmware now supports an **SSD1306 128×64 I2C OLED** and **three active-low buttons**. The actual custom PCB/display has not been verified. SH1106, SPI OLEDs and 128×32 panels need a different configuration/driver; they are not interchangeable with this default.

## Connections

| Function | Board macro | Reference pin |
| --- | --- | --- |
| OLED SDA | `BZ_OLED_SDA` | P1.00 (32) |
| OLED SCL | `BZ_OLED_SCL` | P1.01 (33) |
| OLED reset, optional | `BZ_OLED_RESET` | `-1` |
| OLED I2C address | `BZ_OLED_ADDRESS` | 7-bit `0x3C`; `0x3D` also accepted |
| Previous | `BZ_BUTTON_PREVIOUS` | P0.24 |
| Next | `BZ_BUTTON_NEXT` | P0.12 |
| Select / Back | `BZ_BUTTON_SELECT` | P0.11, replaces the old status button |

Connect each button between its GPIO and GND; firmware enables internal pullups. Use external I2C pullups to a compatible 3.3 V rail, a common ground, and the display module's correct supply. Many OLED modules include pullups; check their pullup voltage. The display has its own 400 kHz TWIM1 bus, separate from the PN532 bus. If reset is disabled, the OLED module must provide proper power-on reset.

Set both OLED bus pins to `-1` to disable it. Older custom board headers without new macros still compile with OLED disabled, and the old status button remains a serial status shortcut. With OLED enabled, configure all three buttons. Duplicate pins, half-configured OLED buses, invalid addresses and missing navigation buttons are rejected at compile time. See [hardware.md](hardware.md) for the rest of the pin map.

## Controls

- Previous / Next: move through menu items, scroll results, or change an editing value.
- Short Select: open an item or apply a value. Short selection happens on release.
- Hold Select for 700 ms: go back or cancel. A hold never also generates a short Select.
- In standby: Select wakes/re-probes peripherals.
- On a transmit confirmation: Select sends once; Previous/Next or holding Select cancels.

Buttons debounce for 30 ms. Hold does not auto-repeat, and simultaneous button chords are not controls. Operations display a Working screen and use finite timeouts; Back does not interrupt an in-progress driver call. Presses during work are discarded, and buttons must be released before the next action. No computer is needed for menu operation after firmware is programmed and the device is powered.

## Available screens

| Menu | Actions |
| --- | --- |
| Status | Uptime, module status and battery estimate; scroll down for all lines |
| NFC scan | Read one Type A tag during a 1-second window |
| CC1101 | Receive, choose 315/433.92/868.35/915 MHz, send the fixed `BACON` test payload |
| nRF24 0 / 1 | Receive, choose a new channel 0–125, send `BACON`, receive-only 2.4 GHz activity snapshot |
| Infrared | Learn a NEC key, replay it, or send the NEC address `0x10` / command `0x20` test frame |
| Power | Battery/status, sleep, wake/re-probe |
| User apps | Working `hello` extension; entry point for developer applications |

Channel editing starts with a proposed value of 40; it is applied only on Select. It does not claim to display the current setting, which might have been changed through serial. Frequency presets must match your RF hardware. Exact custom payload/address entry remains available through the serial console.

For IR learning, enter the Learn screen, point a NEC remote at the receiver, and press a key within two seconds. A full standard or extended NEC frame is stored in RAM; a repeat-only frame is not a new key. Replay uses the ordinary transmit path and critical-battery policy. A failed learn leaves the last successfully learned key unchanged. The key survives peripheral sleep/wake but not reset or power loss; there is no flash save feature.

For **2.4GHz activity**, Select collects a snapshot; Previous/Next scroll frequency-group hit rates. Select returns to the menu so another Select refreshes the scan. See [activity-monitor.md](activity-monitor.md) for what the readings mean.

Radio receive windows still run one at a time. Use a matching external transmitter during the receive window; sequential local TX then RX is not a physical loopback test.

The display stays on in peripheral standby so it can show wake instructions. This mode is not deep System OFF. A missing or disconnected OLED does not disable serial operation. Firmware retries a failed configured display every three seconds; successful reconnection returns to the home menu and abandons pending transmit confirmation.

## Desktop preview

```sh
make ui
```

Type `prev`, `next`, `select`, `back`, or `quit`. The console draws the same 21-column, 8-row screen contents. The physical OLED renders a 5×7 uppercase font; lowercase output is converted visually to uppercase. Unsupported glyphs display `?`. All result text stays bounded; long results can be scrolled and overflow is explicitly marked.

Tests cover button bounce/hold/rollover, screen clipping, SSD1306 command/page transfers, display failure recovery, menu navigation, transmit confirmation, IR learn/replay, critical battery behavior, and extension dispatch. GPIO timing, OLED electrical behavior, and the physical screen still need verification on the custom board.
