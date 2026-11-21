#!/usr/bin/env python3
"""Build nRF52840/FreeRTOS firmware with a caller-selected board configuration."""
import argparse
import concurrent.futures
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    board = parser.add_mutually_exclusive_group(required=True)
    board.add_argument("--reference-board", action="store_true", help="build unconfirmed example wiring only")
    board.add_argument("--board", type=pathlib.Path, help="custom board header (copy board_reference.hpp)")
    parser.add_argument("--toolchain", type=pathlib.Path, help="Arm GNU Toolchain bin directory")
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 2))
    args = parser.parse_args()
    gcc = str(args.toolchain / "arm-none-eabi-gcc") if args.toolchain else shutil.which("arm-none-eabi-gcc")
    if not gcc or not pathlib.Path(gcc).is_file():
        parser.error("arm-none-eabi-gcc is missing; use --toolchain /path/to/bin")
    prefix = gcc[:-3]
    gxx, objcopy, size_tool = prefix + "g++", prefix + "objcopy", prefix + "size"
    base = ROOT / "firmware/nrf52840"
    board_header = (base / "board_reference.hpp") if args.reference_board else args.board.resolve()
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
    output = ROOT / "build/nrf52840" / ("reference" if args.reference_board else "custom")
    output.mkdir(parents=True, exist_ok=True)
    common = ["-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=hard", "-mfpu=fpv4-sp-d16",
              "-Os", "-g3", "-ffunction-sections", "-fdata-sections", "-fno-common",
              "-DNRF52840_XXAA", "-D__HEAP_SIZE=4096", "-D__STACK_SIZE=4096",
              "-D__STARTUP_CLEAR_BSS", "-D__START=baconzero_start",
              f'-DBACONZERO_BOARD_HEADER="{board_header}"']
    for path in includes:
        common.extend(["-I", str(path)])
    own = sorted((ROOT / "src").glob("*.cpp")) + sorted(base.glob("*.cpp"))
    vendor = [kernel / name for name in ["tasks.c", "queue.c", "list.c",
              "portable/MemMang/heap_4.c", "portable/GCC/ARM_CM4F/port.c"]]
    vendor.extend([mdk / "system_nrf52840.c", mdk / "gcc_startup_nrf52840.S"])
    objects = []
    jobs = []
    for index, source in enumerate(own + vendor):
        obj = output / f"{index}_{source.stem}.o"
        objects.append(obj)
        command = [gxx if source.suffix == ".cpp" else gcc, *common]
        if source.suffix == ".cpp":
            command += ["-std=c++17", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics",
                        "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
        elif source.suffix == ".c":
            command += ["-std=c11", "-Wall", "-Wextra"]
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
    link = [gxx, *common, "-nostartfiles", "--specs=nano.specs", "--specs=nosys.specs",
            "-Wl,--gc-sections", f"-Wl,-Map={output / 'baconzero.map'}", "-Wl,--print-memory-usage",
            "-T", str(base / "linker.ld"),
            *map(str, objects), "-Wl,--start-group", "-lc", "-lm", "-lnosys", "-lstdc++", "-Wl,--end-group", "-o", str(elf)]
    subprocess.run(link, cwd=ROOT, check=True)
    for form, suffix in [("ihex", "hex"), ("binary", "bin")]:
        subprocess.run([objcopy, "-O", form, str(elf), str(elf.with_suffix("."+suffix))], check=True)
    subprocess.run([size_tool, str(elf)], check=True)
    (output / "board.txt").write_text(str(board_header) + "\n" + board_header.read_text())
    print(f"Built {elf.with_suffix('.hex')}")
    if args.reference_board: print("REFERENCE WIRING ONLY: custom PCB pin assignments have not been confirmed.")
    return 0

if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
