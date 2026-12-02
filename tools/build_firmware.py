#!/usr/bin/env python3
"""Build nRF52840/FreeRTOS firmware with a caller-selected board configuration."""
import argparse
import concurrent.futures
import os
import pathlib
import shutil
import struct
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
UF2_APP_START = 0x26000  # Adafruit nRF52840 bootloader with S140 6.x
UF2_APP_LIMIT = 0xEC000
UF2_NRF52840_FAMILY = 0xADA52840


def write_uf2(binary):
    data = binary.read_bytes()
    payload_size = 256
    block_count = (len(data) + payload_size - 1) // payload_size
    if not block_count or UF2_APP_START + block_count * payload_size > UF2_APP_LIMIT:
        raise ValueError("Application binary does not fit in the UF2 application region")
    with binary.with_suffix(".uf2").open("wb") as output:
        for block in range(block_count):
            offset = block * payload_size
            output.write(struct.pack(
                "<8I476sI", 0x0A324655, 0x9E5D5157, 0x2000,
                UF2_APP_START + offset, payload_size, block, block_count,
                UF2_NRF52840_FAMILY, data[offset:offset + payload_size], 0x0AB16F30,
            ))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    board = parser.add_mutually_exclusive_group(required=True)
    board.add_argument("--reference-board", action="store_true", help="build unconfirmed example wiring only")
    board.add_argument("--promicro", action="store_true", help="build UF2 for the nice!nano v2/S140 6.x layout")
    board.add_argument("--board", type=pathlib.Path, help="custom board header (copy board_reference.h)")
    parser.add_argument("--uf2", action="store_true", help="use the nice!nano v2/S140 6.x flash layout with --board")
    parser.add_argument("--toolchain", type=pathlib.Path, help="Arm GNU Toolchain bin directory")
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 2))
    args = parser.parse_args()
    if args.uf2 and not args.board:
        parser.error("--uf2 requires --board; use --promicro for the built-in board configuration")
    uf2 = args.promicro or args.uf2
    search_path = str(args.toolchain) if args.toolchain else None
    gcc = shutil.which("arm-none-eabi-gcc", path=search_path)
    if not gcc:
        parser.error("arm-none-eabi-gcc is missing; use --toolchain /path/to/bin")
    tool_path = str(pathlib.Path(gcc).parent)
    objcopy = shutil.which("arm-none-eabi-objcopy", path=tool_path)
    size_tool = shutil.which("arm-none-eabi-size", path=tool_path)
    if not objcopy or not size_tool:
        parser.error("arm-none-eabi-objcopy and arm-none-eabi-size must be alongside the compiler")
    base = ROOT / "firmware/nrf52840"
    if args.reference_board:
        board_header = base / "board_reference.h"
        output_name = "reference"
    elif args.promicro:
        board_header = base / "board_promicro.h"
        output_name = "promicro"
    else:
        board_header = args.board.resolve()
        output_name = "custom-uf2" if uf2 else "custom"
    if not board_header.is_file():
        parser.error(f"Board header missing: {board_header}")
    deps = ROOT / ".deps"
    mdk = deps / "nrfx/mdk"
    kernel = deps / "freertos"
    includes = [ROOT / "include", base, mdk, deps / "cmsis/CMSIS/Core/Include",
                kernel / "include", kernel / "portable/GCC/ARM_CM4F"]
    for directory in includes:
        if not directory.is_dir():
            parser.error(f"Missing {directory}; run python3 tools/fetch_deps.py")
    output = ROOT / "build/nrf52840" / output_name
    output.mkdir(parents=True, exist_ok=True)
    common = ["-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=hard", "-mfpu=fpv4-sp-d16",
              "-Os", "-g3", "-ffunction-sections", "-fdata-sections", "-fno-common",
              "-DNRF52840_XXAA", "-D__HEAP_SIZE=4096", "-D__STACK_SIZE=4096",
              "-D__STARTUP_CLEAR_BSS", "-D__START=baconzero_start",
              f'-DBACONZERO_BOARD_HEADER="{board_header.as_posix()}"']
    for path in includes:
        common.extend(["-I", str(path)])
    own = sorted((ROOT / "src").glob("*.c")) + sorted(base.glob("*.c"))
    vendor = [kernel / name for name in ["tasks.c", "queue.c", "list.c",
              "portable/MemMang/heap_4.c", "portable/GCC/ARM_CM4F/port.c"]]
    vendor.extend([mdk / "system_nrf52840.c", mdk / "gcc_startup_nrf52840.S"])
    objects = []
    jobs = []
    for index, source in enumerate(own + vendor):
        obj = output / f"{index}_{source.stem}.o"
        objects.append(obj)
        command = [gcc, *common]
        if source.suffix == ".c":
            command += ["-std=c11", "-Wall", "-Wextra"]
            if source in own: command += ["-Wpedantic", "-Wstrict-prototypes", "-Werror"]
        command += ["-c", str(source), "-o", str(obj)]
        jobs.append((source.name, command))

    def compile_one(job):
        name, command = job
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
        return name, result

    failed = False
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1,args.jobs)) as pool:
        for name, result in pool.map(compile_one, jobs):
            print(f"{'FAIL' if result.returncode else 'CC  '} {name}")
            if result.stdout: print(result.stdout, end="")
            if result.stderr: print(result.stderr, end="", file=sys.stderr)
            failed |= result.returncode != 0
    if failed: return 1
    elf = output / "baconzero.elf"
    link = [gcc, *common, "-nostartfiles", "--specs=nano.specs", "--specs=nosys.specs",
            "-Wl,--gc-sections", f"-Wl,-Map={output / 'baconzero.map'}", "-Wl,--print-memory-usage"]
    if uf2:
        link += [f"-Wl,--defsym=BZ_FLASH_START={UF2_APP_START:#x}",
                 f"-Wl,--defsym=BZ_FLASH_LIMIT={UF2_APP_LIMIT:#x}"]
    link += ["-T", str(base / "linker.ld"),
            *map(str, objects), "-Wl,--start-group", "-lc", "-lm", "-lnosys", "-Wl,--end-group", "-o", str(elf)]
    subprocess.run(link, cwd=ROOT, check=True)
    for form, suffix in [("ihex", "hex"), ("binary", "bin")]:
        subprocess.run([objcopy, "-O", form, str(elf), str(elf.with_suffix("."+suffix))], check=True)
    if uf2:
        write_uf2(elf.with_suffix(".bin"))
    subprocess.run([size_tool, str(elf)], check=True)
    (output / "board.txt").write_text(str(board_header) + "\n" + board_header.read_text())
    print(f"Built {elf.with_suffix('.uf2' if uf2 else '.hex')}")
    if args.reference_board: print("REFERENCE WIRING ONLY: custom PCB pin assignments have not been confirmed.")
    return 0

if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
