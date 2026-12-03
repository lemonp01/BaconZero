#!/usr/bin/env python3
"""End-to-end CLI tests. Usage: python3 tests/test_cli.py /path/to/baconzero"""

import pathlib
import subprocess
import sys
import tempfile


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    binary = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="baconzero-cli-") as directory:
        script = pathlib.Path(directory) / "commands.txt"

        def run(text, expected=0):
            script.write_text(text, encoding="utf-8")
            result = subprocess.run([str(binary), "--script", str(script)],
                                    capture_output=True, text=True, timeout=10)
            check(result.returncode == expected,
                  f"exit={result.returncode}, expected={expected}\n{result.stdout}\n{result.stderr}")
            return result.stdout

        output = run("""# Reproducible virtual-device session
status
cc1101 freq 433920000
cc1101 tx 48656C6C6F
cc1101 rx 1
nrf 0 channel 65
nrf 1 channel 65
nrf 0 address 0123456789
nrf 1 address 0123456789
nrf 0 tx DEADBEEF
nrf 1 rx 1
sim tag 04AABBCCDDEEFF
nfc scan 1
ir tx 0xABCD 0x12 extended
ir rx 1
sleep
status
wake
status
""")
        for expected in ["desktop simulator", "RX 48656C6C6F RSSI=-47 dBm", "RX DEADBEEF",
                         "UID=04AABBCCDDEEFF", "extended address=0xABCD command=0x12", "standby", "awake"]:
            check(expected in output, f"missing {expected!r}\n{output}")

        output = run("sim battery 3300\ncc1101 tx AA\nstatus\n", expected=1)
        check("battery critical" in output and "3300 mV" in output,
              "script must retain failure status and continue with later commands")
        output = run("sim tag none\nnfc scan 1\n", expected=1)
        check("ERROR no data" in output, "empty NFC field should report no data")
        output = run("nrf 0 channel 1\nnrf 1 channel 2\nnrf 0 tx AA\nnrf 1 rx 1\n", expected=1)
        check("ERROR timeout" in output, "different channels must not exchange packets")
        output = run("cc1101 tx ABC\nstatus\n", expected=1)
        check("ERROR invalid argument" in output and "BaconZero v1" in output,
              "invalid hex must fail without stopping status command")
        output = run("help " + "x" * 193 + "\nstatus\n", expected=1)
        check("ERROR command too long" in output, "oversized command must fail")
        output = run("cc1101 tx AA\x00ignored\ncc1101 rx 1\n", expected=1)
        check("invalid byte" in output and "ERROR timeout" in output,
              "NUL must not execute a truncated command")
        output = run(" \t# comment\r\n\r\nhelp\r\nquit\r\ninvalid\r\n")
        check("commands" in output and "unknown command" not in output, "CRLF/comments/quit handling")
        for invalid in ["sim battery -1", "sim battery 65536", "sim battery 12abc",
                        "sim battery 3700 extra", "sim tag 123", "sim tag GGAABBCC"]:
            check("ERROR" in run(invalid + "\n", expected=1), f"invalid simulation command accepted: {invalid}")

        output = run("activity 0\nactivity 1 16\n")
        for expected in ["ACTIVITY NRF0 RX ONLY", "ACTIVITY NRF1 RX ONLY", "SIMULATED / NO RF",
                         "8 samples/channel", "16 samples/channel", "2480-2483"]:
            check(expected in output, f"missing activity output: {expected}")
        output = run("activity 0 17\nactivity 0 1\n", expected=1)
        check("ERROR invalid argument" in output and "1 samples/channel" in output,
              "invalid monitor input must fail without stopping subsequent commands")

        missing = subprocess.run([str(binary), "--script", str(script) + ".missing"],
                                 capture_output=True, text=True, timeout=10)
        check(missing.returncode == 2 and "Cannot open script" in missing.stderr, "missing script must report exit 2")
        usage = subprocess.run([str(binary), "--bad-option"], capture_output=True, text=True, timeout=10)
        check(usage.returncode == 2 and "Usage:" in usage.stderr, "bad CLI flags must report exit 2")
        interactive = subprocess.run([str(binary)], input="help\nquit\n", capture_output=True, text=True, timeout=10)
        check(interactive.returncode == 0 and "desktop simulator" in interactive.stdout,
              "interactive input through stdin should work")
        handheld = subprocess.run([str(binary), "--ui"], input="next\nselect\nback\nhello\nquit\n",
                                  capture_output=True, text=True, timeout=10)
        check(handheld.returncode == 0 and "UID=04BAC001" in handheld.stdout
              and "Hello from your app!" in handheld.stdout and "|BACONZERO" in handheld.stdout,
              "standalone handheld simulator must navigate, scan and run extensions")
    print("CLI tests passed")


if __name__ == "__main__":
    main()
