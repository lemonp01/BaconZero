# BaconZero Stage 1 Pinout

The Stage 1 bring-up board is nice!nano v2. Radio and infrared assignments are
confirmed for the first wired prototype. All signals use 3.3 V logic.

| Signal | Module pin | nice!nano label | nRF52840 pin |
|---|---|---|---|
| `BZERO_PIN_SPI_SCK` | SCK (shared) | D2 | P0.17 |
| `BZERO_PIN_SPI_MOSI` | MOSI (shared) | D3 | P0.20 |
| `BZERO_PIN_SPI_MISO` | MISO (shared) | D4 | P0.22 |
| `BZERO_PIN_NRF24_1_CE` | nRF24 #1 CE | D5 | P0.24 |
| `BZERO_PIN_NRF24_1_CSN` | nRF24 #1 CSN | D6 | P1.00 |
| `BZERO_PIN_NRF24_1_IRQ` | nRF24 #1 IRQ | D7 | P0.11 |
| `BZERO_PIN_NRF24_2_CE` | nRF24 #2 CE | D8 | P1.04 |
| `BZERO_PIN_NRF24_2_CSN` | nRF24 #2 CSN | D9 | P1.06 |
| `BZERO_PIN_NRF24_2_IRQ` | nRF24 #2 IRQ | D19 | P0.02 |
| `BZERO_PIN_CC1101_CSN` | CC1101 CSN | D14 | P1.11 |
| `BZERO_PIN_CC1101_GDO0` | CC1101 GDO0 | D15 | P1.13 |
| `BZERO_PIN_CC1101_GDO2` | CC1101 GDO2 | D18 | P1.15 |
| `BZERO_PIN_IR_TX` | IR transistor gate/base | D0 | P0.08 |
| `BZERO_PIN_IR_RX` | IR receiver OUT | D1 | P0.06 |
| `BZERO_PIN_I2C_SDA` | I2C SDA | D20 | P0.29 |
| `BZERO_PIN_I2C_SCL` | I2C SCL | D21 | P0.31 |
| `BZERO_BOARD_STATUS_LED_PIN` | onboard LED | internal | P0.15 |

## Module Wiring

All modules share nice!nano `3.3V` and `GND`. Never connect these modules to a
5 V logic signal.

- Both nRF24L01+ modules share D2/D3/D4 for SCK/MOSI/MISO. Add a 10 uF or larger
  capacitor between VCC and GND at each radio module.
- CC1101 shares D2/D3/D4 and uses its own D14 CSN. The GDO lines are separate.
- Drive the IR LED through a transistor or logic-level MOSFET and a current
  limiting resistor. Do not power the IR LED directly from D0.
- Connect a 3.3 V IR demodulator module's OUT pin to D1.
- D20/D21 are reserved as the shared I2C bus. RFID/NFC and display wiring stays
  unassigned until their exact module models are selected.
- Do not use the `BATTERY+` pads to power peripherals. They are for a single-cell
  LiPo battery connection.

Host tests use local `HOST_PIN_*` constants only. They are not hardware assignments.
