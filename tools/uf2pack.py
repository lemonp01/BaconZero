#!/usr/bin/env python3
"""Pack a raw application binary into UF2 blocks with address validation."""

from __future__ import annotations

import argparse
import math
import struct
from pathlib import Path

UF2_BLOCK_SIZE = 512
UF2_PAYLOAD_SIZE = 256
UF2_DATA_SIZE = 476
UF2_MAGIC_START0 = 0x0A324655
UF2_MAGIC_START1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30
UF2_FLAG_FAMILY_ID_PRESENT = 0x00002000
UF2_HEADER = struct.Struct("<IIIIIIII")


def integer(value: str) -> int:
    return int(value, 0)


def inspect_uf2(
    image: bytes,
    *,
    expected_base: int | None = None,
    expected_family: int | None = None,
    max_address: int | None = None,
) -> dict[str, int]:
    if not image or len(image) % UF2_BLOCK_SIZE != 0:
        raise ValueError("UF2 size must be a non-zero multiple of 512 bytes")

    block_count = len(image) // UF2_BLOCK_SIZE
    seen_blocks: set[int] = set()
    targets: dict[int, int] = {}
    first_address: int | None = None
    image_end = 0
    family_id: int | None = None

    for offset in range(0, len(image), UF2_BLOCK_SIZE):
        block = image[offset : offset + UF2_BLOCK_SIZE]
        (
            magic0,
            magic1,
            flags,
            target_address,
            payload_size,
            block_number,
            declared_blocks,
            block_family,
        ) = UF2_HEADER.unpack_from(block)
        end_magic = struct.unpack_from("<I", block, UF2_BLOCK_SIZE - 4)[0]

        if (magic0, magic1, end_magic) != (
            UF2_MAGIC_START0,
            UF2_MAGIC_START1,
            UF2_MAGIC_END,
        ):
            raise ValueError(f"invalid UF2 magic in block {block_number}")
        if declared_blocks != block_count:
            raise ValueError("UF2 block-count field does not match file size")
        if payload_size <= 0 or payload_size > UF2_DATA_SIZE:
            raise ValueError(f"invalid payload size in block {block_number}")
        if payload_size != UF2_PAYLOAD_SIZE:
            raise ValueError(f"unexpected payload size in block {block_number}")
        if block_number >= block_count or block_number in seen_blocks:
            raise ValueError(f"invalid or duplicate UF2 block number {block_number}")
        if (flags & UF2_FLAG_FAMILY_ID_PRESENT) == 0:
            raise ValueError("UF2 family-ID flag is missing")
        if family_id is None:
            family_id = block_family
        elif family_id != block_family:
            raise ValueError("UF2 family ID changes between blocks")

        seen_blocks.add(block_number)
        targets[block_number] = target_address
        first_address = target_address if first_address is None else min(first_address, target_address)
        image_end = max(image_end, target_address + payload_size)

    if len(seen_blocks) != block_count:
        raise ValueError("UF2 block sequence is incomplete")
    for block_number, target_address in targets.items():
        expected_address = first_address + block_number * UF2_PAYLOAD_SIZE
        if target_address != expected_address:
            raise ValueError(
                f"UF2 block {block_number} targets 0x{target_address:08X}, "
                f"expected contiguous address 0x{expected_address:08X}"
            )
    if expected_base is not None and first_address != expected_base:
        raise ValueError(
            f"UF2 starts at 0x{first_address:08X}, expected 0x{expected_base:08X}"
        )
    if expected_family is not None and family_id != expected_family:
        raise ValueError(
            f"UF2 family is 0x{family_id:08X}, expected 0x{expected_family:08X}"
        )
    if max_address is not None and image_end > max_address:
        raise ValueError(
            f"UF2 ends at 0x{image_end:08X}, beyond limit 0x{max_address:08X}"
        )

    return {
        "blocks": block_count,
        "base_address": first_address,
        "end_address": image_end,
        "family_id": family_id,
    }


def pack_binary(
    data: bytes,
    *,
    base_address: int,
    family_id: int,
    max_address: int,
) -> bytes:
    if not data:
        raise ValueError("input binary is empty")
    if base_address < 0 or base_address % UF2_PAYLOAD_SIZE != 0:
        raise ValueError("base address must be non-negative and 256-byte aligned")
    if max_address <= base_address:
        raise ValueError("maximum address must be above the base address")

    block_count = math.ceil(len(data) / UF2_PAYLOAD_SIZE)
    padded_end = base_address + block_count * UF2_PAYLOAD_SIZE
    if padded_end > max_address:
        raise ValueError(
            f"padded image ends at 0x{padded_end:08X}, beyond limit 0x{max_address:08X}"
        )

    output = bytearray()
    for block_number in range(block_count):
        source_offset = block_number * UF2_PAYLOAD_SIZE
        payload = data[source_offset : source_offset + UF2_PAYLOAD_SIZE]
        payload = payload.ljust(UF2_PAYLOAD_SIZE, b"\x00")
        header = UF2_HEADER.pack(
            UF2_MAGIC_START0,
            UF2_MAGIC_START1,
            UF2_FLAG_FAMILY_ID_PRESENT,
            base_address + source_offset,
            UF2_PAYLOAD_SIZE,
            block_number,
            block_count,
            family_id,
        )
        block = (
            header
            + payload
            + bytes(UF2_DATA_SIZE - UF2_PAYLOAD_SIZE)
            + struct.pack("<I", UF2_MAGIC_END)
        )
        if len(block) != UF2_BLOCK_SIZE:
            raise AssertionError("internal UF2 block-size error")
        output.extend(block)

    image = bytes(output)
    inspect_uf2(
        image,
        expected_base=base_address,
        expected_family=family_id,
        max_address=max_address,
    )
    return image


def pack_command(args: argparse.Namespace) -> None:
    input_path = Path(args.input)
    output_path = Path(args.output)
    source = input_path.read_bytes()
    image = pack_binary(
        source,
        base_address=args.base_address,
        family_id=args.family_id,
        max_address=args.max_address,
    )
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_bytes(image)
    details = inspect_uf2(
        image,
        expected_base=args.base_address,
        expected_family=args.family_id,
        max_address=args.max_address,
    )
    print(
        f"UF2: {details['blocks']} blocks, "
        f"0x{details['base_address']:08X}-0x{details['end_address'] - 1:08X}, "
        f"family 0x{details['family_id']:08X}"
    )


def inspect_command(args: argparse.Namespace) -> None:
    details = inspect_uf2(
        Path(args.input).read_bytes(),
        expected_base=args.base_address,
        expected_family=args.family_id,
        max_address=args.max_address,
    )
    print(
        f"UF2: {details['blocks']} blocks, "
        f"0x{details['base_address']:08X}-0x{details['end_address'] - 1:08X}, "
        f"family 0x{details['family_id']:08X}"
    )


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description=__doc__)
    commands = result.add_subparsers(dest="command", required=True)

    pack = commands.add_parser("pack", help="pack a raw binary as UF2")
    pack.add_argument("--input", required=True)
    pack.add_argument("--output", required=True)
    pack.add_argument("--base-address", required=True, type=integer)
    pack.add_argument("--max-address", required=True, type=integer)
    pack.add_argument("--family-id", required=True, type=integer)
    pack.set_defaults(function=pack_command)

    inspect = commands.add_parser("inspect", help="validate and describe a UF2 file")
    inspect.add_argument("--input", required=True)
    inspect.add_argument("--base-address", type=integer)
    inspect.add_argument("--max-address", type=integer)
    inspect.add_argument("--family-id", type=integer)
    inspect.set_defaults(function=inspect_command)
    return result


def main() -> None:
    args = parser().parse_args()
    try:
        args.function(args)
    except (OSError, ValueError) as error:
        raise SystemExit(f"uf2pack: {error}") from error


if __name__ == "__main__":
    main()
