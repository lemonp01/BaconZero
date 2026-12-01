# BaconZero Stage 1 Hardware Notes

Target MCU:

- Nordic nRF52840
- Stage 1 bring-up board: nice!nano v2
- Bootloader: Adafruit-compatible UF2 0.6.0
- SoftDevice layout: S140 v6.1.1, application starts at `0x26000`

Stage 1 peripherals:

- Two nRF24L01+ 2.4 GHz transceivers
- Texas Instruments CC1101 sub-GHz transceiver
- External RFID/NFC frontend, not selected yet
- Infrared transmitter and receiver
- Display/input, battery monitor, USB/debug interfaces

## Design Constraints

- Both nRF24L01+ modules require separate CE and CSN pins.
- Prefer separate IRQ pins for both nRF24L01+ modules.
- The nRF24L01+ modules may share SCK/MOSI/MISO if CSN handling is clean.
- CC1101 access must remain independent from nRF24 driver logic.
- RFID/NFC code must stay behind a frontend interface until hardware is selected.
- Radio firmware should support normal authorized packet experimentation only.
- Low-power behavior should be designed around sleeping tasks, disabled unused peripherals, and radio power-down states.

## Open Decisions

- Final dependency/toolchain policy after bring-up; the current target uses ARM GNU and FreeRTOS 11.3.0.
- Confirmed pinout.
- RFID/NFC frontend IC or module.
- Display and input hardware.
- Battery charger/fuel gauge choice.
