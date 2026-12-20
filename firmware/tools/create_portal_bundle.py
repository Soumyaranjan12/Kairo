#!/usr/bin/env python3
"""Create a flat, browser-hostable firmware bundle plus matching debug symbols."""
from __future__ import annotations

import hashlib
import json
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
OUT = BUILD / "portal-bundle"
MANIFEST = BUILD / "flasher_args.json"


def main() -> None:
    data = json.loads(MANIFEST.read_text(encoding="utf-8"))
    flash_files = data.get("flash_files")
    if not isinstance(flash_files, dict) or not flash_files:
        raise SystemExit("ESP-IDF flasher_args.json has no flash_files entries")

    if not isinstance(data.get("flash_settings"), dict):
        data["flash_settings"] = {}
    data["flash_settings"]["flash_size"] = "16MB"

    args = data.get("write_flash_args", [])
    if "--flash_size" in args:
        args[args.index("--flash_size") + 1] = "16MB"

    if OUT.exists():
        shutil.rmtree(OUT)
    OUT.mkdir(parents=True)

    normalized: dict[str, str] = {}
    hashes: list[str] = []
    for offset, source_name in flash_files.items():
        source = (BUILD / source_name).resolve()
        if not source.is_relative_to(BUILD.resolve()) or not source.is_file():
            raise SystemExit(f"Missing or unsafe firmware image: {source_name}")
        name = source.name
        destination = OUT / name
        if destination.exists():
            raise SystemExit(f"Duplicate firmware image basename: {name}")
        shutil.copy2(source, destination)
        normalized[offset] = name
        digest = hashlib.sha256(destination.read_bytes()).hexdigest()
        hashes.append(f"{digest}  {name}")

    data["flash_files"] = normalized
    (OUT / "flasher_args.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    (OUT / "SHA256SUMS.txt").write_text("\n".join(hashes) + "\n", encoding="utf-8")

    # The ELF is for symbolication only. It is deliberately excluded from
    # flasher_args.json and SHA256SUMS.txt so no flashing tool can write it.
    elf = BUILD / "kairo_firmware.elf"
    if not elf.is_file():
        raise SystemExit(f"Missing matching ELF debug symbols: {elf}")
    shutil.copy2(elf, OUT / "kairo_firmware.elf")
    elf_hash = hashlib.sha256(elf.read_bytes()).hexdigest()
    (OUT / "DEBUG_SYMBOLS.txt").write_text(
        "kairo_firmware.elf is the exact unstripped ELF from this firmware build.\n"
        f"SHA256: {elf_hash}\n"
        "Use it with xtensa-esp32s3-elf-addr2line; do not flash this file.\n",
        encoding="utf-8",
    )

    archive = OUT / "kairo-esp32s3-firmware.zip"
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for item in sorted(OUT.iterdir()):
            if item.is_file() and item.name != archive.name:
                zf.write(item, item.name)

    print(f"Created browser firmware bundle: {OUT}")
    print(f"Images: {len(normalized)}; flash size: {data['flash_settings']['flash_size']}")
    print(f"Included matching ELF debug symbols: {elf.stat().st_size} bytes")
    print(f"ZIP: {archive} ({archive.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
