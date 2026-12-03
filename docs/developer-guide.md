# BaconZero developer guide

This guide covers building your own nRF52840 firmware, adding a command/application, making it accessible from the OLED, and designing a Wi-Fi reader extension. Start with the working `hello` application, then replace its behavior with your feature.

## 1. Build and run the source

For the desktop target, install a C11 compiler, Make, and Python 3.9+. Run from the repository root:

```sh
make -j4 test
make demo
make ui
```

`make ui` runs the same menu state machine used on the handheld. Type `prev`, `next`, `select`, or `back`; `back` represents holding Select on hardware. Other lines execute normal console commands, so `ir tx 16 32` can put a virtual NEC frame into the simulator before trying **Infrared → Learn NEC remote**. Use `quit` to exit. The simulator does not access radios or GPIOs.

For the actual MCU, install the Arm GNU `arm-none-eabi` toolchain, then fetch the checksum-pinned FreeRTOS/CMSIS/Nordic dependencies:

```sh
python3 tools/fetch_deps.py
python3 tools/build_firmware.py --reference-board
```

If the compiler is not on PATH, append `--toolchain /path/to/toolchain/bin`. A successful build produces `baconzero.elf`, `.hex`, `.bin`, `.map`, and `board.txt` under `build/nrf52840/reference/`. It does not program a board.

For custom hardware:

```sh
cp firmware/nrf52840/board_reference.h firmware/nrf52840/board_custom.h
# Edit board_custom.h to match your schematic.
python3 tools/build_firmware.py --board firmware/nrf52840/board_custom.h
```

Custom builds go under `build/nrf52840/custom/`. Check `board.txt` alongside the image to confirm which wiring was compiled. Use your board's SWD programming procedure with the reviewed HEX. The linker starts at flash address zero, without a bootloader or SoftDevice reservation; adapt the layout first if your board needs one. Debug with the ELF, not the raw BIN. Detailed connections and peripheral ownership are in [hardware.md](hardware.md).

## 2. Find the right layer

| Change | Source location |
| --- | --- |
| Add a user command/app | `src/user_commands.c`, `include/baconzero/user_commands.h` |
| Extension contract | `include/baconzero/command_extension.h` |
| Built-in command parser and policies | `src/application.c` |
| OLED menu actions and navigation | `src/handheld.c`, `include/baconzero/handheld.h` |
| Button debounce/short/long presses | `src/buttons.c` |
| Text layout / SSD1306 framebuffer | `src/screen.c`, `src/ssd1306.c` |
| Hardware-neutral device contract | `include/baconzero/device.h` |
| Receive-only energy snapshots | `nrf24_activity()` in `src/nrf24.c`; `ActivityScan` and `Device.activity` |
| Radio/NFC/IR protocol behavior | Matching files under `src/` and `include/baconzero/` |
| nRF52840 peripheral adapters | `firmware/nrf52840/*_hal.c` |
| Task creation, queues, input and watchdog | `firmware/nrf52840/platform.c` |
| Board options and validation | `board_reference.h`, `board_options.h`, `board_validate.h` |
| Desktop device behavior | `sim/sim_device.c` |
| Tests | `tests/test_*.c`, `tests/test_cli.py` |

Both build systems automatically compile `src/*.c`. The firmware script also compiles `firmware/nrf52840/*.c`. Keep desktop-only code out of these paths; the embedded target has no exceptions, RTTI, POSIX process APIs, or network stack. The `examples/` directory is not linked into the firmware automatically.

## 3. Add a new function

### Copy the C template

`examples/function_template/my_app.h` and `my_app.c` form a complete, tested command template. Copy the header to `include/baconzero/my_app.h`, copy the source to `src/my_app.c`, and change its include to `"baconzero/my_app.h"`. Both builds discover the new source automatically. Register it in the device task and simulator startup:

```c
#include "baconzero/my_app.h"

/* After initializing the hardware or simulated Device: */
static MyApp state;
static CommandExtension extension;
static Application application;
extension = my_app_init(&state);
application_init(&application, &device.device, &extension);
```

This replaces the default `hello` extension. To keep both, dispatch between their callback tables as described below. Run `myapp` from the console; add `{"My app", "myapp", Action_command, 0, false}` to `apps[]` to expose it on the OLED. The template's call counter demonstrates per-instance state.

C interfaces use structs and function pointers. Constructors are explicit `_init` functions; call them before use. Transport tables are copied by value, but their `context` pointers are borrowed. Keep state at a stable address and do not copy an initialized hardware/simulator aggregate: its callbacks point back to that aggregate. `Buttons` and `PowerMonitor` start with `{0}`. Pointer parameters must refer to valid objects and buffers for the duration of a call. Driver calls use explicit timeouts in milliseconds; there are no default arguments, classes, dynamic dispatch via inheritance, or C++ runtime dependency.

### Extend the built-in example

The included **User apps → Hello example** calls `hello`, implemented in `src/user_commands.c`. Try it from either the serial console or desktop executable first. `Application` tokenizes a bounded command line and passes unknown command names to the injected `CommandExtension`.

Add a branch before the existing `hello` handling in the `execute` callback in `src/user_commands.c`. This example adds `uptime`:

```c
if (argc && strcmp(argv[0], "uptime") == 0) {
    if (argc != 1) {
        output_write(out, "ERROR usage: uptime\n");
        return ExtensionResult_error;
    }
    char text[48];
    snprintf(text, sizeof(text), "Uptime: %llu ms\n",
        (unsigned long long)device_uptime_ms(device));
    output_write(out, text);
    return ExtensionResult_ok;
}
```

Add the usage line to its `help` callback. Return `not_handled` for command names that belong to another extension, `ok` only after success, and `error` after writing an actionable failure. Validate every argument before touching hardware. Token pointers live only for the duration of the call; do not retain them.

`user_commands()` returns the default callback table in the firmware device task and desktop `main`. For a separate extension, initialize its state and pass its callback table to `application_init(&application, device, &extension)`. The application retains these pointers; the state, device and callback table must outlive it. To combine several, have your dispatcher try each until one returns something other than `not_handled`. Built-ins take precedence, and `Application` blocks extensions while peripherals are sleeping.

### Expose the function on the OLED

Add an entry to the `apps[]` table in `src/handheld.c`:

```c
{"Uptime", "uptime", Action_command, 0, false},
```

Menu lengths are derived from the arrays automatically. Each item contains a label, command string, action kind, submenu index, and transmit-confirmation flag. Keep labels at most 19 characters so the cursor and label fit one row. Use `true` for an action that should ask the operator before transmitting. Ordinary command results are wrapped into a bounded 32-line log; Previous/Next scroll, Select returns to the menu.

Simple actions should use the command path so serial and menu behavior match. Stateful workflows can add an `Action`, state fields in `Handheld`, and a handler, as the existing NEC learn/replay flow does. Avoid accessing hardware from display rendering or button interrupts. Keep your feature's state in its owner struct; avoid global variables shared across tasks.

### Add a meaningful test

Create `tests/test_your_feature.c`. Instantiate a `SimDevice` or a small fake transport, the extension, and `Application`; provide an `Output` callback that appends to a bounded buffer. Test valid input, bad arguments without side effects, an unavailable device, and timeouts. `make test` discovers the new executable automatically. Follow `test_extensions.c` and `test_handheld.c` for complete examples.

## 4. Add a hardware module

Keep hardware access behind an interface:

1. Define a bounded operation and return/error types in a portable header. Prefer caller-owned buffers or fixed arrays.
2. Implement the protocol against a small transport interface; keep registers and RTOS calls in the board adapter.
3. Add pin macros to the board header and include the active pins in `board_validate.h`. Add disabled defaults to `board_options.h` if older board files should remain supported.
4. Reserve an unused peripheral and document its ownership. OLED uses TWIM1, NFC uses TWI0, radios use SPI2, and the console uses UART0. TWI/SPI instances can share a hardware peripheral block: do not enable conflicting aliases.
5. Initialize/probe the module on the device task. Missing hardware should report `unavailable`, not freeze startup or pretend to return real data.
6. Implement a simulator/fake backend and test malformed responses, capacity limits, and recovery before physical bring-up.

The device task owns all current peripheral commands and OLED writes. Button sampling runs in a separate task and sends events. It must not call a radio or modify the menu directly. The UI drops button activity while a command is busy and requires release before accepting a new action. This prevents a queued press from unexpectedly firing after a long scan. Synchronous operations cannot be cancelled by Back while they are running; use finite deadlines.

The device watchdog is 15 seconds. Keep the whole command, including initialization/recovery, comfortably shorter. A feature needing longer work should use a nonblocking state machine serviced by the owner task, with explicit busy/progress/cancel states. Do not solve this by removing the watchdog or spawning concurrent accesses to the same driver. IRQs above the FreeRTOS syscall threshold must not call queue/task APIs.

Battery protection in this project is software policy, not electrical protection. Built-in TX commands enforce the existing critical-battery check. A new extension that transmits directly through `Device` must explicitly apply equivalent policy; extension dispatch does not automatically inspect arbitrary module operations.

## 5. Example: Wi-Fi network reader

Here, “reader” means listing nearby access-point SSIDs, RSSI and channels. **The present hardware cannot do this by itself.** nRF52840 supports Bluetooth/802.15.4/proprietary radio protocols, while the nRF24L01+ uses its own packet format. Receiving energy in the 2.4 GHz band is not decoding 802.11 frames. Add a Wi-Fi-capable module, such as an ESP32 running compatible ESP-AT firmware, for this feature. [Nordic nRF52840 specifications](https://www.nordicsemi.com/Products/nRF52840), [nRF24L01+ specification](https://docs-be.nordicsemi.com/bundle/nRF24L01P_PS_v1.0/raw/resource/enus/nRF24L01P_PS_v1.0.pdf).

### Run the included extension example

```sh
make wifi-example
```

Source:

- `examples/wifi_reader/wifi_commands.h` and `.c`: usable `wifi scan` extension, result formatting, capacity/error checks, and `WifiScanner` interface.
- `examples/wifi_reader/demo.c`: explicitly simulated scanner returning `SIMULATED-LAB`.
- `tests/test_extensions.c`: command routing, unavailable/sleep behavior, overflow, and terminal-control-character handling.

The demo performs **no wireless I/O** and is not enabled in the standard firmware menu. It demonstrates where a real scanner is plugged in; it is not a completed ESP-AT transport driver.

### Implement the external scanner

Implement this C callback and register it with `WifiScanner`:

```c
static Result scan(void *context, WifiNetwork *networks,
                   size_t capacity, size_t *count, uint32_t timeout_ms);
```

Set `*count = 0` before starting. The context points to your module state; no global state or inheritance is required.

For an ESP-AT backend, reserve UARTE1 and separate TX/RX pins; do not reuse the console's UART0 or the OLED's TWIM1 peripheral. Add optional module enable/reset pins if needed. Use the module's specified supply, logic levels, baud rate, and flow-control configuration. Establish a known command/response boundary after reset. Buffer incoming bytes in bounded RAM, assemble complete CRLF lines, and implement a transaction deadline that includes all command phases.

A typical ESP-AT scan transaction sets station mode with `AT+CWMODE=1`, configures output fields with the version-appropriate `AT+CWLAPOPT`, then issues `AT+CWLAP`. Parse its `+CWLAP:` records until final `OK`; treat `ERROR`, missing completion, and a lost UART stream as errors. Verify syntax against your module's firmware version: the linked ESP32 documentation uses a reserved first field in `AT+CWLAPOPT=,31`. Do not assume an older example's parameter format. [Espressif Wi-Fi AT command reference](https://docs.espressif.com/projects/esp-at/en/latest/esp32/AT_Command_Set/Wi-Fi_AT_Commands.html).

Store no more than the caller's capacity, but keep consuming the transaction to its completion even after the list fills. Parse quoted/escaped SSIDs correctly instead of splitting blindly at every comma. SSIDs can be empty or contain arbitrary bytes; bound them to 32 bytes plus the terminator in this example. Separate asynchronous module messages from the solicited response. If a timeout leaves a late response in the stream, drain/resynchronize or reset the module before accepting another scan; an old `OK` must never complete a new command.

Return a real error while the module is absent; never substitute demo networks into hardware results. With a real scanner, create `WifiScanner scanner = {&module, scan};`, then `CommandExtension extension = wifi_commands(&state, scanner);`, where `state` is a long-lived `WifiCommands` value. Pass this extension to `application_init`, or forward to it from your dispatcher. Then add this item to `apps[]`:

```c
{"Wi-Fi scan", "wifi scan", Action_command, 0, false},
```

For a production feature, move the portable interface/command into `include/baconzero/` and `src/`, and put the UARTE1 adapter under `firmware/nrf52840/` so the existing build discovers them. No Wi-Fi-specific pins or driver are assumed by the current board configuration.

Test zero networks, hidden/escaped/long SSIDs, many results, fragmented lines, timeout followed by retry, malformed numbers, absent module, and UART overflow. Test the parser with recorded module responses before running it on a board. The supplied command caps output at 16 records and gives the backend a 5000 ms budget; a real scanner must respect that or expose a nonblocking scan workflow.

## 6. Build a custom firmware variant

Use the current runtime as a base: keep `platform.c`'s startup/task ownership and add your extensions, or replace the menu tables and dispatcher to build a dedicated instrument. If you replace the whole runtime, retain the Cortex-M startup/linker contract, FreeRTOS interrupt handlers, error hooks, and appropriate peripheral initialization. Avoid adding a second `baconzero_main` or IRQ handler with the same symbol.

Before distributing an image:

```sh
make -j4 test wifi-example
make -j4 sanitize
python3 tools/build_firmware.py --board firmware/nrf52840/board_custom.h
```

Review memory usage and the map, validate your wiring, and exercise real hardware failures. The simulator proves application/protocol behavior; compilation proves that the embedded image links. Neither proves analog timing, RF performance, display wiring, power consumption, or PCB operation. Keep your board configuration, build toolchain version, and firmware source revision with each released image.
