# Custom hardware configuration and bring-up

The confirmed MCU is **nRF52840 with FreeRTOS**. The actual PCB pin map, RFID/NFC reader, battery divider, and clock arrangement have not yet been supplied. The confirmed handheld interface is SSD1306 128×64 I2C with three active-low buttons; its reference wiring is configurable. `board_reference.h` is example wiring used for compilation, not a claim about the user's PCB. No device has been programmed during development.

## Board file

Copy `firmware/nrf52840/board_reference.h` to the git-ignored `board_custom.h` and edit the macros. Logical pin numbers are `port * 32 + pin`: for example, P1.15 is 47. `-1` disables optional connections. UART RX/TX are required by this console implementation. Compile-time checks reject out-of-range pins, duplicate active pins, and battery ADC pin conflicts.

| Signal | Reference example | Notes |
| --- | --- | --- |
| UART TX / RX | P0.06 / P0.08 | 3.3 V serial, 115200 8N1; DK debug interface can expose a virtual COM port |
| Shared SPI SCK / MOSI / MISO | P1.15 / P1.13 / P1.14 | SPI2, mode 0, 1 MHz |
| CC1101 CS | P0.26 | Driver polls MISO readiness and FIFO state; GDO not needed |
| nRF24 #0 CSN / CE | P0.27 / P1.02 | Separate selects from the second module |
| nRF24 #1 CSN / CE | P0.28 / P1.03 | IRQ lines unused; driver polls status |
| PN532 SDA / SCL | P0.30 / P0.31 | TWI0, 100 kHz, external pullups; set module switches/jumpers to I2C |
| PN532 reset | Disabled (`-1`) | Optional active-low reset; without it module power-on reset must have completed |
| IR TX / RX | P0.04 / P0.05 | Active-high LED-driver input / active-low 38 kHz demodulated receiver |
| Status LED | P0.13 | Active low in reference config; awake on, standby off |
| Select / Back button | P0.11 | Short Select / hold Back; replaces the old status button |
| Previous / Next buttons | P0.24 / P0.12 | Active-low to ground, internal pullups |
| OLED SDA / SCL | P1.00 / P1.01 | SSD1306 128×64, TWIM1, 400 kHz; address `0x3C` |
| Battery ADC | Disabled (`-1`) | `BZ_BATTERY_AIN` is analog input index 0–7, not a GPIO number |

If a module is omitted, set both pins of a pair (CE/CS, SDA/SCL, IR TX/RX) to `-1`. SPI requires all three shared bus pins when any radio is enabled. IR TX/RX currently enable together. The firmware assumes a working external high-frequency crystal, as on the DK. Pin validation does not know PCB-level constraints: avoid connected USB, QSPI flash, reset, or other reserved signals. P0.09/P0.10 are dedicated NFC pins unless explicitly reconfigured in UICR; this project does not change UICR automatically.

The PN532 is a provisional external **13.56 MHz Type A reader**. For another reader, supply its exact part/interface and implement the the `Device.scan` callback backend accordingly. A separate 125 kHz reader would need its own driver. See [handheld.md](handheld.md) for the implemented SSD1306 driver, its configurable wiring, and button controls.

## Electrical requirements

Radio modules and MCU signals must use compatible 3.3 V logic. Provide a stable supply, common ground, and local decoupling for all three radios, especially PA/LNA nRF24 variants. Use a CC1101 module/antenna matched to the selected band; chip tuning limits do not imply that every breakout works over all supported bands. PN532 breakout voltage requirements depend on its board and level shifters.

Drive the IR LED through an appropriate transistor/current-limited stage, not directly at high current from the GPIO. RX expects a demodulating IR receiver whose output goes low during the carrier burst. A raw photodiode is not interchangeable.

For the battery, use a protected cell and suitable external charger. Never connect a Li-ion cell directly to an MCU analog input. `BZ_BATTERY_DIVIDER_MILLI` is `(Rtop + Rbottom) / Rbottom * 1000`; 2000 means a 2:1 divider. AIN0..7 map to P0.02, P0.03, P0.04, P0.05, P0.28, P0.29, P0.30, P0.31 respectively. Measure/calibrate the divider and ADC readings before relying on the displayed estimate.

## Resources and firmware layout

| Resource | Owner |
| --- | --- |
| UART0 / UART0 IRQ | Serial console; RX interrupt ring, bounded polling TX |
| SPI2 | Shared radio bus, serialized device task |
| TWI0 | PN532, bytewise receive so status and full frame share one I2C transaction |
| TWIM1 | SSD1306 OLED, bounded EasyDMA writes on a separate I2C bus |
| PWM0 | IR TX DMA envelope |
| TIMER3, GPIOTE channel 0 / IRQ, PPI channel 0 | IR receive timestamps |
| SAADC channel 0 | Optional battery measurement |
| SysTick, PendSV, SVC | FreeRTOS Cortex-M4F port |
| DWT counter | Short bounded delays |
| WDT | Device task supervision |

There is no SoftDevice or BLE stack. The linker places the vector table at flash address `0x00000000`, uses 1 MiB of flash and 256 KiB of RAM, and reserves a separate main stack. This layout is incompatible with a bootloader/SoftDevice image requiring another flash origin until the linker is adapted. The supplied build tool creates artifacts only; it never flashes, erases, or changes board protection settings.

## First physical validation

1. Confirm the schematic, pin map, power rails, HF crystal, reader model, and flash layout. Build with the custom board header, not `--reference-board`.
2. Program the reviewed HEX with the board's SWD tool. Keep the existing bootloader/layout in mind; this image starts at zero. Use UART for the boot report and `status`.
3. Check each radio can be detected; disconnect one at a time and confirm other modules and the console remain usable. `wake` retries initialization.
4. Use a matching external peer to send during `rx`, then reverse the roles. Test maximum packets and timeout recovery. Confirm both nRF modules' CSN/CE lines are independent.
5. Test NFC with known Type A tags, no tag, repeated scans, and sleep/wake. Inspect I2C transactions if the reader differs from the provisional PN532 module.
6. Scope IR carrier/duty/envelope, transmit to a known receiver, and receive a known NEC remote including repeats. Confirm polarity.
7. Check OLED orientation/address, all three buttons, short versus held Select, result scrolling, confirmation/cancel, and display disconnect/reconnect. Use [handheld.md](handheld.md).
8. Calibrate battery readings, test low/critical transitions with a bench supply, and measure idle/peripheral-standby current. Deep sleep and battery life are not characterized yet.
