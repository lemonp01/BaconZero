# BaconZero — Stage 1 Engineering Plan

## 1. Project Overview

**BaconZero** is a portable, low-power wireless experimentation platform designed for learning embedded systems, RF communication, infrared communication, RFID/NFC technologies, FreeRTOS, and custom PCB development.

Stage 1 focuses on building a functional prototype around the **Nordic nRF52840** MCU with three primary wireless subsystems:

1. **RFID / NFC**
2. **CC1101 sub-GHz transceiver**
3. **Two nRF24L01+ 2.4 GHz transceiver modules**
4. **Infrared transmitter and receiver**

The project should remain modular so individual subsystems can be developed, tested, enabled, or disabled independently.

> BaconZero is intended for education, interoperability testing, experimentation with owned devices, and authorized security research. Do not implement features whose primary purpose is unauthorized interference with third-party communications.

---

## 2. Stage 1 Goals

Stage 1 should produce a working handheld prototype capable of:

- Running on an **nRF52840** MCU.
- Running application firmware under **FreeRTOS**.
- Communicating with a **CC1101** over SPI.
- Communicating independently with **two nRF24L01+ modules**.
- Supporting basic 2.4 GHz packet transmission and reception using the nRF24L01+ modules.
- Supporting RFID/NFC read/write experiments using an external RFID/NFC frontend.
- Transmitting and receiving infrared signals.
- Providing a simple local user interface.
- Operating from a rechargeable battery.
- Supporting low-power idle/sleep behavior.
- Keeping hardware drivers separated from application logic.

The first version does **not** need to implement every possible protocol. The priority is to establish a clean and extensible hardware/firmware platform.

---

## 3. Proposed Hardware Architecture

```text
                    ┌──────────────────────────┐
                    │        nRF52840          │
                    │                          │
                    │   Cortex-M4F + FreeRTOS  │
                    └────────────┬─────────────┘
                                 │
           ┌─────────────────────┼─────────────────────┐
           │                     │                     │
           │                     │                     │
        SPI Bus A             SPI Bus B             GPIO/PWM
           │                     │                     │
      ┌────┴─────┐        ┌──────┴──────┐        ┌─────┴─────┐
      │ CC1101   │        │ nRF24L01 #1 │        │ IR TX/RX  │
      │ Sub-GHz  │        └─────────────┘        └───────────┘
      └──────────┘
                                 │
                           ┌─────┴────────┐
                           │ nRF24L01 #2  │
                           └──────────────┘

                Additional peripherals
                ──────────────────────
                RFID/NFC frontend
                Display
                Buttons / encoder
                Battery monitor
                USB
                Debug/SWD
```

The final SPI allocation may change after pin planning. Both nRF24L01+ modules may share SCK/MOSI/MISO if each radio has independent **CSN** and **CE** lines, but separate SPI peripherals may be used during early development to simplify debugging.

---

## 4. Main Components

### 4.1 MCU

Target MCU:

- **Nordic Semiconductor nRF52840**
- ARM Cortex-M4F
- BLE-capable 2.4 GHz SoC
- USB support
- Hardware cryptographic peripherals
- Low-power operating modes

The nRF52840 integrated radio is separate from the two external nRF24L01+ modules and may later be used for BLE configuration, firmware update, diagnostics, or other native nRF52840 wireless functions.

### 4.2 Sub-GHz Radio

Target:

- **Texas Instruments CC1101**

Initial functionality:

- Initialize radio over SPI.
- Read/write CC1101 registers.
- Configure supported frequency/modulation profiles.
- Receive packets.
- Transmit user-defined test packets.
- Read RSSI/LQI where available.
- Expose radio status to the application layer.

RF operation must respect the legal requirements of the region in which BaconZero is used.

### 4.3 2.4 GHz Radios

Target:

- **2 × nRF24L01+**

Purpose:

- Learn Nordic Enhanced ShockBurst.
- Experiment with custom 2.4 GHz packet links.
- Test dual-radio architectures.
- Build point-to-point communication experiments.
- Investigate channel allocation and coexistence in a controlled environment.

Each module requires independent control signals:

```text
nRF24 #1
- CE_1
- CSN_1
- IRQ_1

nRF24 #2
- CE_2
- CSN_2
- IRQ_2
```

The radios should expose a common driver API so the application can address them as `RADIO_24G_1` and `RADIO_24G_2`.

Do not make interference/jamming functionality a Stage 1 requirement.

### 4.4 RFID / NFC

The exact RFID/NFC frontend is not fixed yet.

The software architecture must therefore isolate RFID functionality behind an interface such as:

```c
rfid_init();
rfid_detect();
rfid_read();
rfid_write();
rfid_sleep();
```

Candidate IC/module selection should be treated as a separate hardware decision.

### 4.5 Infrared

Stage 1 IR subsystem:

- IR LED transmitter.
- Suitable transistor/MOSFET driver.
- IR receiver/demodulator.
- Timer/PWM-based carrier generation.
- Timer/input-capture based signal measurement where required.

Initial firmware should support:

- Capture of IR timing data.
- Storage of captured frames.
- Replay of owned/authorized IR commands.
- Basic protocol decoding can be added later.

---

## 5. Firmware Architecture

Use **FreeRTOS**.

Recommended high-level structure:

```text
Application
├── UI
├── RF tools
├── IR tools
├── RFID tools
├── Settings
├── Power management
└── Diagnostics

Services
├── Radio manager
├── Storage manager
├── Event manager
├── Logging
└── Power manager

Drivers
├── nRF24L01+
├── CC1101
├── RFID/NFC
├── IR
├── Display
├── Buttons
└── Battery monitor

Platform
├── nRF52840 HAL / nrfx
├── FreeRTOS
├── GPIO
├── SPI
├── I2C
├── Timers
├── USB
└── Low-power support
```

Avoid placing application behavior directly inside hardware drivers.

---

## 6. Suggested FreeRTOS Tasks

Start with a small number of tasks.

```text
Task_UI
Task_Radio
Task_IR
Task_RFID
Task_Power
Task_Logger
```

Prefer event-driven operation over continuous polling.

Use:

- FreeRTOS queues for commands/events.
- Event groups for subsystem state.
- Mutexes only where shared resources require them.
- Hardware interrupts for radio IRQs and user input.
- Software timers for periodic low-priority work.

Example flow:

```text
Button IRQ
    ↓
Input event queue
    ↓
Task_UI
    ↓
Radio command queue
    ↓
Task_Radio
    ↓
CC1101 / nRF24 driver
```

---

## 7. Repository Structure

Codex should maintain approximately the following structure:

```text
BaconZero/
├── README.md
├── AGENTS.md
├── docs/
│   ├── stage1-plan.md
│   ├── hardware.md
│   ├── pinout.md
│   └── architecture.md
│
├── firmware/
│   ├── app/
│   │   ├── ui/
│   │   ├── radio/
│   │   ├── infrared/
│   │   ├── rfid/
│   │   └── power/
│   │
│   ├── services/
│   ├── drivers/
│   │   ├── cc1101/
│   │   ├── nrf24/
│   │   ├── infrared/
│   │   └── rfid/
│   │
│   ├── platform/
│   ├── config/
│   └── tests/
│
├── hardware/
│   ├── schematic/
│   ├── pcb/
│   ├── datasheets/
│   └── bom/
│
└── tools/
```

Do not create empty complexity merely to match this layout. Add directories when actual code or documentation is introduced.

---

## 8. Driver Design Requirements

### CC1101

Provide a driver interface approximately like:

```c
typedef struct {
    // SPI/GPIO configuration
} cc1101_t;

bool cc1101_init(cc1101_t *dev);
bool cc1101_reset(cc1101_t *dev);
bool cc1101_set_frequency(cc1101_t *dev, uint32_t frequency_hz);
bool cc1101_send(cc1101_t *dev, const uint8_t *data, size_t len);
int  cc1101_receive(cc1101_t *dev, uint8_t *data, size_t max_len);
int16_t cc1101_get_rssi(cc1101_t *dev);
```

### nRF24L01+

The same driver must support multiple instances.

```c
typedef struct {
    // SPI instance
    // CE pin
    // CSN pin
    // IRQ pin
} nrf24_t;

bool nrf24_init(nrf24_t *dev);
bool nrf24_set_channel(nrf24_t *dev, uint8_t channel);
bool nrf24_set_address(nrf24_t *dev, const uint8_t *address);
bool nrf24_send(nrf24_t *dev, const uint8_t *data, size_t len);
int  nrf24_receive(nrf24_t *dev, uint8_t *data, size_t max_len);
```

No driver should depend directly on UI code.

---

## 9. Dual-nRF24 Design Rules

The firmware must treat the two nRF24L01+ radios as independent devices.

Required:

- Separate CE pins.
- Separate CSN pins.
- Prefer separate IRQ pins.
- Independent runtime configuration.
- Independent channel selection.
- Independent TX/RX state.

The application must not assume that both radios always use the same frequency or operating mode.

The initial objective is **normal packet communication and controlled RF experimentation**, not intentional denial-of-service behavior.

---

## 10. Low-Power Design Requirements

Low-power operation is a core BaconZero objective.

Firmware should:

- Avoid busy loops.
- Block tasks on queues/semaphores where possible.
- Disable unused peripherals.
- Allow radios to enter power-down states.
- Allow display power management.
- Use RTC/timers for wake events where practical.
- Keep diagnostic logging optional in production builds.

Create future measurement targets for:

- Active current.
- Idle current.
- Sleep current.
- CC1101 RX current.
- nRF24 RX/TX current.
- Overall battery runtime.

Do not optimize prematurely before functional prototypes can be measured.

---

## 11. Development Stages

### Milestone 0 — Repository Bootstrap

- [ ] Create buildable nRF52840 firmware project.
- [ ] Add FreeRTOS.
- [ ] Add logging/debug output.
- [ ] Add coding conventions.
- [ ] Document selected development board and pin mapping.

### Milestone 1 — Basic MCU Platform

- [ ] GPIO test.
- [ ] SPI test.
- [ ] I2C test.
- [ ] Timer test.
- [ ] Button/input test.
- [ ] FreeRTOS task scheduling test.

### Milestone 2 — nRF24L01+ #1

- [ ] SPI communication verified.
- [ ] Register read/write verified.
- [ ] TX test completed.
- [ ] RX test completed.
- [ ] IRQ operation verified.

### Milestone 3 — Dual nRF24L01+

- [ ] Second radio initialized independently.
- [ ] Both radios can use different channels.
- [ ] Radio selection abstraction implemented.
- [ ] Concurrent/event-driven radio handling tested.

### Milestone 4 — CC1101

- [ ] Register communication verified.
- [ ] Basic RX/TX completed.
- [ ] RSSI measurement exposed.
- [ ] Radio configuration separated from application code.

### Milestone 5 — Infrared

- [ ] IR carrier generation.
- [ ] IR receiver capture.
- [ ] Capture/replay implementation.
- [ ] Basic protocol decoder framework.

### Milestone 6 — RFID/NFC

- [ ] Select frontend hardware.
- [ ] Implement device driver.
- [ ] Detect compatible tags/cards.
- [ ] Read supported data.
- [ ] Add write support only where appropriate and authorized.

### Milestone 7 — Integration

- [ ] All subsystems build together.
- [ ] UI can select subsystem.
- [ ] Device can enter low-power idle state.
- [ ] Subsystems can be independently enabled/disabled.
- [ ] No driver blocks the scheduler for long periods.

---

## 12. Codex Working Instructions

When working on BaconZero, Codex should:

1. Read this file before making architectural changes.
2. Prefer small, testable commits.
3. Do not invent pin numbers; use named configuration constants until the hardware pinout is confirmed.
4. Keep hardware-dependent code inside driver/platform layers.
5. Keep application logic independent from SPI/GPIO implementation details.
6. Ensure the nRF24 driver supports at least two instances.
7. Avoid long blocking delays inside FreeRTOS tasks.
8. Prefer interrupts, queues, notifications, and timers over polling.
9. Add comments explaining non-obvious RF register configuration.
10. Reference the appropriate device datasheet when implementing register-level behavior.
11. Add basic test procedures for every new hardware driver.
12. Do not add unauthorized RF interference/jamming features.
13. Do not change established interfaces unnecessarily.
14. Update documentation when architecture or hardware assumptions change.
15. Keep Stage 1 focused; defer unrelated features to a future roadmap.

---

## 13. Definition of Done for Stage 1

Stage 1 is complete when a prototype can:

1. Boot reliably into FreeRTOS.
2. Present a basic local UI or serial debug interface.
3. Detect and communicate with both nRF24L01+ modules.
4. Independently transmit and receive valid nRF24 packets.
5. Communicate with the CC1101 and perform basic packet RX/TX.
6. Capture and transmit IR commands.
7. Communicate with the selected RFID/NFC frontend.
8. Enter a measurable low-power idle/sleep state.
9. Recover correctly from peripheral errors.
10. Keep each subsystem sufficiently modular for later custom-PCB integration.

---

## 14. Future Work — Not Stage 1

Potential later additions include:

- Custom BaconZero PCB.
- Rechargeable battery management.
- USB-C.
- BLE companion application.
- OTA/DFU.
- External flash or microSD.
- Improved graphical UI.
- RF signal visualization.
- Additional authorized protocol-analysis tools.
- Custom multiband antenna experiments.
- Enclosure design.
- Power profiling and optimization.
- Security hardening.
- Additional wireless modules.

These should not delay completion of the Stage 1 platform.

---

## 15. Current Technical Decisions

| Item | Stage 1 Decision |
|---|---|
| Project | BaconZero |
| Form factor target | Flipper / pocket-radio sized |
| Main MCU | nRF52840 |
| RTOS | FreeRTOS |
| Sub-GHz radio | CC1101 |
| 2.4 GHz external radios | 2 × nRF24L01+ |
| RFID/NFC | External frontend, TBD |
| Infrared | TX + RX |
| PCB | Development modules first; custom PCB later |
| Main priority | Modular, low-power learning platform |

---

## 16. Immediate Next Task

The immediate development goal is:

> **Bring up the nRF52840 + FreeRTOS platform and establish a clean multi-instance SPI driver architecture before integrating the radios.**

Recommended order:

```text
nRF52840
   ↓
FreeRTOS
   ↓
SPI abstraction
   ↓
nRF24L01+ #1
   ↓
nRF24L01+ #2
   ↓
CC1101
   ↓
IR
   ↓
RFID/NFC
   ↓
UI + power integration
```

This order reduces debugging complexity and makes each hardware subsystem independently testable.
