# Serial and simulator commands

Use a 115200 baud, 8N1 terminal with no hardware flow control. Enable local echo; the firmware prints results but does not echo each input byte. Submit one line at a time. CR, LF, and CRLF are accepted. Backspace is supported on hardware. Commands are case-sensitive; hex digits may use either case. Integers accept decimal or `0x` hexadecimal, while byte payloads are contiguous hex without a `0x` prefix. Settings are volatile.

| Command | Effect |
| --- | --- |
| `help` | Command summary and packet limits |
| `hello` | Working developer-extension example; also available under User apps on the OLED |
| `status` | Firmware/platform, uptime, module initialization state, sleep state, battery reading |
| `sleep` | Peripheral standby; serial stays awake |
| `wake` | Reinitialize configured modules and restore runtime tuning; report unavailable modules |
| `cc1101 freq 433920000` | Set CC1101 frequency in Hz |
| `cc1101 tx 010203` | Transmit 1–61 bytes using the documented packet profile |
| `cc1101 rx 1000` | Receive one packet during the next 1000 ms; print payload and approximate RSSI |
| `nrf 0 channel 40` | Set nRF module 0 channel (0–125); use `1` for the other module |
| `nrf 0 address 4241434F4E` | Set the 5 address bytes in SPI write order; TX and RX pipe 0 use the same address |
| `nrf 0 tx 010203` | Transmit 1–31 bytes in BaconZero's length-prefixed 32-byte envelope |
| `nrf 1 rx 1000` | Open module 1 receive window |
| `activity 0` | Receive-only 2400–2483 MHz energy snapshot on nRF module 0; default 8 samples/channel |
| `activity 1 16` | Use module 1 with 16 samples/channel (accepted range 1–16) |
| `nfc scan 1000` | Scan one ISO14443A UID, ATQA and SAK |
| `ir tx 0x10 0x20` | Send a standard NEC frame (8-bit address, 8-bit command) |
| `ir tx 0x1234 0x20 extended` | Send a NEC extended-address frame |
| `ir rx 1000` | Capture and decode one NEC frame/repeat |

Packet receive and NFC/IR scan timeouts are optional, defaulting to 1000 ms; accepted values are 1–5000 ms. A protocol transaction and its bounded recovery may add a small amount of time beyond the requested listening window. Critical measured battery state blocks TX while keeping status/RX available. An error does not terminate the hardware console. Module status means initialized/configured; GPIO-only IR cannot probe whether an LED/receiver is physically attached.

The firmware operates one hardware command at a time. Two local radios cannot test a live link with sequential `tx` then `rx`: the receiver must already be listening when another device transmits. Use a separate matching peer for physical radio testing. Packets are not buffered continuously by this version.

## Simulator controls

The simulator uses the same application command parser. It replaces hardware operations with deterministic software behavior and returns timeouts immediately when no virtual data is queued. It has a demonstration tag (`04BAC001`) and a simulated 3950 mV battery at startup.

- `sim battery 3300`: change the virtual battery to exercise critical state; `0` means unknown.
- `sim tag 04AABBCCDDEEFF`: set a 4-, 7-, or 10-byte UID.
- `sim tag none`: remove the virtual tag.
- `quit` or `exit`: exit the desktop executable.

Virtual CC1101 TX loops back to its own inbox. Matching nRF channel/address settings route a packet to the peer inbox. Each inbox is limited to three packets. IR TX stores a virtual envelope for the next RX. These shortcuts demonstrate software flows, not radio propagation, real hardware timing, or transmit/receive overlap.

`./build/host/baconzero --script path/to/file.txt` runs a command file; blank lines and lines starting with `#` are ignored. Exit status is 0 if all executed commands succeed, 1 if any command fails, and 2 for invocation/file errors. Scripts continue after command errors so diagnostic commands can still run.

For standalone controls, see [handheld.md](handheld.md). `make ui` previews that menu using `prev`, `next`, `select`, and `back`. For new commands and applications, see [developer-guide.md](developer-guide.md).

See [activity-monitor.md](activity-monitor.md) for the receive-only monitor, threshold-hit percentages, OLED controls, and measurement limitations. Its sample count is not a timeout. Simulator activity results are explicitly synthetic.
