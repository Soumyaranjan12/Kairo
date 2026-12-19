#!/usr/bin/env python3
"""Fail fast when the conservative Kairo 8 MiB flash layout is inconsistent."""
from __future__ import annotations

import csv
import sys
from pathlib import Path

PARTITIONS = Path(__file__).resolve().parents[1] / "partitions.csv"
FLASH_LIMIT = 8 * 1024 * 1024
EXPECTED_SPIFFS_OFFSET = 0x620000
EXPECTED_SPIFFS_SIZE = 0x1D0000


def main() -> int:
    rows: list[dict[str, int | str]] = []
    with PARTITIONS.open(encoding="utf-8", newline="") as source:
        for row in csv.reader(line for line in source if not line.lstrip().startswith("#")):
            if not row or len(row) < 5:
                continue
            name, kind, subtype, offset, size = (value.strip() for value in row[:5])
            if not offset or not size:
                raise ValueError(f"{name}: explicit offset and size are required")
            rows.append({
                "name": name,
                "type": kind,
                "subtype": subtype,
                "offset": int(offset, 0),
                "size": int(size, 0),
            })

    if not rows:
        raise ValueError("partition table is empty")
    names = [str(row["name"]) for row in rows]
    if len(names) != len(set(names)):
        raise ValueError("partition names must be unique")

    ordered = sorted(rows, key=lambda row: int(row["offset"]))
    previous_end = 0
    for row in ordered:
        offset, size = int(row["offset"]), int(row["size"])
        if size <= 0 or offset < previous_end:
            raise ValueError(f"{row['name']}: invalid size or overlapping partition")
        if row["type"] == "app" and offset % 0x10000:
            raise ValueError(f"{row['name']}: app partition must be 64 KiB aligned")
        previous_end = offset + size
        if previous_end > FLASH_LIMIT:
            raise ValueError(f"{row['name']}: layout exceeds conservative 8 MiB flash limit")

    by_name = {str(row["name"]): row for row in rows}
    for name in ("ota_0", "ota_1", "spiffs", "coredump"):
        if name not in by_name:
            raise ValueError(f"required partition missing: {name}")

    if by_name["ota_0"]["size"] != by_name["ota_1"]["size"]:
        raise ValueError("OTA slots must have identical sizes")
    if by_name["spiffs"]["offset"] != EXPECTED_SPIFFS_OFFSET:
        raise ValueError("SPIFFS offset must match the firmware image manifest at 0x620000")
    if by_name["spiffs"]["size"] != EXPECTED_SPIFFS_SIZE:
        raise ValueError("SPIFFS size must match the CI image generator (1,900,544 bytes)")

    print("Kairo partition map valid:")
    for row in ordered:
        print(f"  {row['name']:<10} 0x{int(row['offset']):06X} .. 0x{int(row['offset']) + int(row['size']):06X}")
    print(f"  total layout within {FLASH_LIMIT // (1024 * 1024)} MiB conservative flash window")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as exc:
        print(f"partition validation failed: {exc}", file=sys.stderr)
        raise SystemExit(1)
