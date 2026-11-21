#!/usr/bin/env python3
"""Fetch pinned upstream firmware dependencies; no system-wide installation."""
import argparse
import hashlib
import pathlib
import shutil
import tarfile
import tempfile
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEPENDENCIES = (
    ("nrfx", "https://codeload.github.com/NordicSemiconductor/nrfx/tar.gz/refs/tags/v3.10.0",
     "a9e6e04d65fc666561135445755c2ce42425d56250fc817a8598850a8015762f"),
    ("freertos", "https://codeload.github.com/FreeRTOS/FreeRTOS-Kernel/tar.gz/refs/tags/V11.2.0",
     "e148d3a442ac7652c998e0a932c4cc2a3c6abff66a3a0a96a7678c0cd092d41c"),
    ("cmsis", "https://codeload.github.com/ARM-software/CMSIS_5/tar.gz/refs/tags/5.9.0",
     "9ce693dd15c41f02506adda79323c077912b3211303ca0d9b28b8ebe735a7031"),
)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache-dir", type=pathlib.Path, help="optional existing NAME.tar.gz archives")
    args = parser.parse_args()
    base = ROOT / ".deps"
    base.mkdir(exist_ok=True)
    for name, url, digest in DEPENDENCIES:
        destination = base / name
        marker = destination / ".baconzero-sha256"
        if marker.exists() and marker.read_text().strip() == digest:
            print(f"{name}: already verified")
            continue
        if destination.exists():
            raise SystemExit(f"{destination} exists without matching checksum marker; move it aside before fetching.")
        print(f"Fetching {name}...", flush=True)
        with tempfile.TemporaryDirectory(dir=base, prefix=name + "-") as temporary:
            temp = pathlib.Path(temporary)
            archive = temp / "source.tar.gz"
            cached = args.cache_dir / (name + ".tar.gz") if args.cache_dir else None
            if cached and cached.exists():
                shutil.copyfile(cached, archive)
            else:
                with urllib.request.urlopen(url, timeout=60) as response, archive.open("wb") as target:
                    shutil.copyfileobj(response, target)
            if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
                raise SystemExit(f"Checksum mismatch for {name}")
            unpacked = temp / "unpacked"
            unpacked.mkdir()
            with tarfile.open(archive) as source:
                # Archives are checksum-pinned; also reject unsafe paths/links.
                for member in source.getmembers():
                    path = pathlib.PurePosixPath(member.name)
                    if path.is_absolute() or ".." in path.parts or not (member.isfile() or member.isdir()):
                        raise SystemExit(f"Unsafe archive entry: {member.name}")
                source.extractall(unpacked)
            roots = list(unpacked.iterdir())
            if len(roots) != 1 or not roots[0].is_dir():
                raise SystemExit(f"Unexpected archive layout for {name}")
            roots[0].rename(destination)
            marker.write_text(digest + "\n")
        print(f"{name}: verified and ready")

if __name__ == "__main__":
    main()
