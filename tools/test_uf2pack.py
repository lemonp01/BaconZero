#!/usr/bin/env python3

import tempfile
import struct
import unittest
from pathlib import Path

import uf2pack


class Uf2PackTests(unittest.TestCase):
    def test_pack_and_inspect(self) -> None:
        source = bytes((value % 251 for value in range(300)))
        image = uf2pack.pack_binary(
            source,
            base_address=0x26000,
            family_id=0xADA52840,
            max_address=0xEC000,
        )

        details = uf2pack.inspect_uf2(
            image,
            expected_base=0x26000,
            expected_family=0xADA52840,
            max_address=0xEC000,
        )
        self.assertEqual(details["blocks"], 2)
        self.assertEqual(details["end_address"], 0x26200)
        self.assertEqual(len(image), 1024)

    def test_rejects_bootloader_overlap_after_padding(self) -> None:
        with self.assertRaisesRegex(ValueError, "beyond limit"):
            uf2pack.pack_binary(
                bytes(257),
                base_address=0xEBF00,
                family_id=0xADA52840,
                max_address=0xEC000,
            )

    def test_cli_output_can_be_read_back(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "firmware.uf2"
            output.write_bytes(
                uf2pack.pack_binary(
                    b"BaconZero",
                    base_address=0x26000,
                    family_id=0xADA52840,
                    max_address=0xEC000,
                )
            )
            details = uf2pack.inspect_uf2(output.read_bytes())
            self.assertEqual(details["family_id"], 0xADA52840)

    def test_rejects_non_contiguous_target_address(self) -> None:
        image = bytearray(
            uf2pack.pack_binary(
                bytes(300),
                base_address=0x26000,
                family_id=0xADA52840,
                max_address=0xEC000,
            )
        )
        struct.pack_into("<I", image, uf2pack.UF2_BLOCK_SIZE + 12, 0xF4000)
        with self.assertRaisesRegex(ValueError, "expected contiguous address"):
            uf2pack.inspect_uf2(bytes(image))


if __name__ == "__main__":
    unittest.main()
