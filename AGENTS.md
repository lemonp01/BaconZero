# BaconZero Working Notes

- Keep Stage 1 focused on nRF52840, FreeRTOS architecture, normal packet communication, IR capture/replay, RFID/NFC frontend integration, and low-power foundations.
- Do not invent board pin numbers. Use named constants until `docs/pinout.md` is confirmed.
- Keep platform-specific GPIO/SPI/timing code inside `firmware/platform/`.
- Keep hardware drivers independent from UI and application behavior.
- The two nRF24L01+ modules must be separate runtime instances with independent CE, CSN, IRQ, channel, and TX/RX state.
- Do not add unauthorized RF interference or jamming functionality.
- Add or update smoke tests for new driver behavior.
