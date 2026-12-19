#!/usr/bin/env python3
"""Guard development firmware against unsafe bring-up regressions."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
MAIN = (ROOT / "main/main.c").read_text(encoding="utf-8")
BLE = (ROOT / "main/drivers/kairo_ble.c").read_text(encoding="utf-8")
CONFIG = (ROOT / "sdkconfig.defaults").read_text(encoding="utf-8")
SECURITY = (ROOT / "SECURITY-AND-RELEASE.md").read_text(encoding="utf-8")
OTA = (ROOT / "main/ota/kairo_ota.c").read_text(encoding="utf-8")

checks = {
    "boot must not erase NVS automatically": "nvs_flash_erase(" not in MAIN,
    "NVS init failure must stop startup explicitly": "refusing automatic erase" in MAIN,
    "BLE session state must remain single-client": re.search(
        r"^CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1(?:\s|$)", CONFIG, re.MULTILINE
    ) is not None,
    "BLE Secure Connections must stay enabled": "CONFIG_BT_NIMBLE_SM_SC=y" in CONFIG,
    "development config must not enable Secure Boot": not re.search(
        r"^CONFIG_SECURE_BOOT(?:_V[12])?=y$", CONFIG, re.MULTILINE
    ),
    "development config must not enable flash encryption": not re.search(
        r"^CONFIG_SECURE_FLASH_ENC_ENABLED=y$", CONFIG, re.MULTILINE
    ),
    "OTA must remain unavailable in non-secure builds": "ESP_ERR_NOT_SUPPORTED" in OTA,
    "release documentation must disclose missing MITM protection": "man-in-the-middle (MITM) protection" in SECURITY,
    "BLE pairing must not claim MITM in this no-I/O configuration": "sm_mitm=0" in BLE,
}

failed = [name for name, passed in checks.items() if not passed]
for name, passed in checks.items():
    print(f"{'PASS' if passed else 'FAIL'}: {name}")
if failed:
    print(f"\n{len(failed)} safety regression(s) detected.", file=sys.stderr)
    raise SystemExit(1)
print(f"\nAll {len(checks)} development-safety checks passed.")
