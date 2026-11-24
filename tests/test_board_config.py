#!/usr/bin/env python3
"""Validate board configuration with the host compiler (no MCU SDK needed)."""
import pathlib
import shlex
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
compiler = shlex.split(sys.argv[1]) if len(sys.argv) > 1 else ["cc"]
reference = (root / "firmware/nrf52840/board_reference.h").read_text()
legacy = "\n".join(line for line in reference.splitlines()
                   if not line.startswith(("#define BZ_OLED_", "#define BZ_BUTTON_")))
cases = [
    ("reference", reference, True),
    ("legacy_no_oled", legacy, True),
    ("alternate_address", reference.replace("BZ_OLED_ADDRESS 0x3c", "BZ_OLED_ADDRESS 0x3d"), True),
    ("disabled", reference.replace("BZ_OLED_SDA 32", "BZ_OLED_SDA -1").replace("BZ_OLED_SCL 33", "BZ_OLED_SCL -1"), True),
    ("shared_pin", reference.replace("BZ_BUTTON_NEXT 12", "BZ_BUTTON_NEXT 24"), False),
    ("out_of_range", reference.replace("BZ_OLED_SDA 32", "BZ_OLED_SDA 48"), False),
    ("half_bus", reference.replace("BZ_OLED_SDA 32", "BZ_OLED_SDA -1"), False),
    ("bad_address", reference.replace("BZ_OLED_ADDRESS 0x3c", "BZ_OLED_ADDRESS 0x78"), False),
    ("missing_button", reference.replace("BZ_BUTTON_NEXT 12", "BZ_BUTTON_NEXT -1"), False),
    ("adc_conflict", reference.replace("BZ_BATTERY_AIN -1", "BZ_BATTERY_AIN 2"), False),
]
with tempfile.TemporaryDirectory(prefix="baconzero-board-test-") as directory:
    base = pathlib.Path(directory)
    source = base / "board.c"
    source.write_text('#include "board_validate.h"\n')
    for name, contents, expected in cases:
        header = base / (name + ".h")
        header.write_text(contents)
        result = subprocess.run(compiler + ["-std=c11", "-fsyntax-only", "-Wall", "-Wextra", "-Werror",
            "-I", str(root / "firmware/nrf52840"), f'-DBACONZERO_BOARD_HEADER="{header}"', str(source)],
            capture_output=True, text=True, timeout=30)
        if (result.returncode == 0) != expected:
            raise AssertionError(f"{name}: unexpected compile result\n{result.stderr}")
        if not expected and "static assertion" not in result.stderr:
            raise AssertionError(f"{name}: failure was not a board validation assertion\n{result.stderr}")
print("board configuration tests passed (10 cases)")
