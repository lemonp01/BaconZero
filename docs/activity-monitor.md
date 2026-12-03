# Receive-only 2.4 GHz activity monitor

The C firmware can use either external **nRF24L01+** as an energy detector. It takes a finite snapshot across 84 center frequencies, from 2400 through 2483 MHz in 1 MHz steps. It does not transmit, identify nearby devices, decode Bluetooth/Wi-Fi traffic, or capture packet contents. The CC1101 and the nRF52840's internal radio are not used by this feature.

## Run a scan

From the serial console or desktop simulator:

```text
activity 0
activity 1 16
```

The first argument selects nRF module `0` or `1`. The optional second argument is the number of samples **per channel**, from 1 to 16; the default is 8. Larger values take longer. A scan normally takes roughly 0.1–2 seconds on the FreeRTOS target, depending on sample count and scheduling. Collection has a 5-second deadline followed by bounded cleanup. This is a snapshot, not a continuous background receiver; run the command again to refresh it. The firmware serializes scans with all other device operations.

On the OLED, open **nRF24 radio 0 → 2.4GHz activity** or the equivalent menu for radio 1. Select starts a default scan. Previous/Next scroll the results; Select returns to the same menu item, and another Select starts a new scan. Holding Select returns to the menu. As with other synchronous operations, buttons do not cancel the active scan; wait for it to finish. The complete summary fits the bounded result log.

`activity` is unavailable while the device is in standby; use `wake` first. Critical-battery TX inhibition does not block this receive-only operation. Missing/uninitialized modules and transport errors produce errors instead of fabricated readings. After a transport/cleanup failure, `wake` re-probes the radios.

## Read the results

The nRF24L01+ Received Power Detector (RPD) is a **one-bit threshold indicator**, nominally above approximately −64 dBm. It is not a calibrated RSSI reading; its threshold varies with temperature. Frequency is `2400 + RF_CH` MHz. See Nordic's [nRF24L01+ Product Specification, section 6.4](https://docs-be.nordicsemi.com/bundle/nRF24L01P_PS_v1.0/raw/resource/enus/nRF24L01P_PS_v1.0.pdf).

Each output row averages four adjacent sampled center frequencies:

```text
2408-2411  75% #####.
```

Here, 75% of the samples across those four frequencies detected energy above the threshold. Six characters provide a rounded bar visualization. These fractions are **sample hit rates**, not measured airtime utilization, signal strength, a Wi-Fi channel number, or proof that Bluetooth is present. Short or weak signals may be missed, and zero hits does not establish that a channel is clear. Center frequencies are observed sequentially, so rows are not simultaneous measurements. Multiple sweeps reduce dependence on one instant but do not eliminate sampling bias.

## Receive-only behavior and state

`nrf24_activity()` in `src/nrf24.c` sets and verifies receive mode and disables automatic acknowledgements before asserting CE. It never loads a TX payload, enables a test carrier, or changes the transmit-power setting. Every sample starts a new receive period, waits at least 200 microseconds for RX/AGC settling, yields for one RTOS tick, then lowers CE and reads the latched RPD value. The specification requires at least 130 + 40 microseconds before a valid measurement.

On completion, the driver restores the configured channel and the previous power state with CE low; addresses remain unchanged. RX FIFO contents are discarded. Auto-ACK remains disabled, as required by BaconZero's normal packet profile. On failure, cleanup attempts to lower CE, power down in receive mode, restore the channel, and flush RX. Failed cleanup or SPI/CE errors invalidate the driver; partial scans are not returned as successful results. The other radio's configuration is untouched.

The portable `ActivityScan` struct holds per-channel counts and a sample count, so another UI can display individual channels without changing the driver. `Device.activity` is an optional callback; implementations without it return `Result_unavailable` through `device_activity()`.

## Simulator and validation

The desktop simulator displays **SIMULATED / NO RF**. Its fixed synthetic profile provides example activity bands; it does not measure your computer's wireless environment. Tests can configure each virtual radio's `activity_percent_` independently. The simulator keeps packet queues and radio settings unchanged during scans.

```sh
make -j4 test
make -j4 sanitize
python3 tools/build_firmware.py --reference-board
```

Tests cover sample limits, both radios, result formatting, malformed backend results, unavailable/standby handling, critical-battery receive access, OLED navigation and scrolling, full-band coverage, settling delay, restoration, deadline expiry, and transport failures at every SPI/CE step. The guarded fake transport rejects TX payload/reuse commands, test-carrier configuration, automatic acknowledgements, and CE assertions outside receive mode.

Physical RF measurements have not been verified on the custom PCB. Use the confirmed board pin map and nRF24L01+ modules; the older non-plus nRF24L01 has a different carrier-detection capability.
