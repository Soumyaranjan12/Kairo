# Kairo firmware

Independent ESP-IDF firmware for **Cheeko Gotchi v1.2 (ESP32-S3R2)**.

Kairo is maintained independently in this repository. The company-owned `ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi` repository is reference-only and is never modified by this project.

## Toolchain and target

- ESP-IDF **v5.5.2**
- Target: **ESP32-S3**
- Build system: ESP-IDF CMake / `idf.py`
- Verified physical flash: **16 MiB SPI flash** (manufacturer ID 0x68, device ID 0x4018)
- Verified embedded PSRAM: **8 MiB octal PSRAM**
- Development partition map: conservative first **8 MiB**; remaining flash is intentionally unpartitioned.

## Current firmware capabilities

- Safe board GPIO initialization and shared 400 kHz I²C bus.
- JD9853 display driver with LVGL home/status UI.
- CST810 touch input and interactive three-point calibration.
- LIS2DH12 accelerometer data acquisition.
- ES8311 playback and ES7210 microphone capture through I²S.
- Physical buttons, charging-state input and long-press power-off handling.
- NimBLE device-management GATT service with encrypted characteristics, pairing, device info/status, app listing/launch, and BOOT-gated Wi-Fi provisioning.
- Lua 5.5 app runtime with bounded execution and a bundled sample app.
- HTTPS OTA entry point deliberately disabled until Secure Boot V2 is provisioned and verified.
- Browser portal for BLE management and Web Serial flashing.

The firmware build is a **development bring-up image**, not a production-secured release. Driver register sequences, display orientation/color order, touch transform, codec behavior, power sequencing and BLE interoperability still require physical board validation. ANCS is experimental and not yet verified end-to-end with iOS.

## Build locally

Run from this directory in an ESP-IDF 5.5.2 environment:

```bash
idf.py set-target esp32s3
idf.py build
```

The GitHub Actions workflow runs the partition-map validator, builds firmware and creates the SPIFFS app image. `firmware/tools/create_portal_bundle.py` flattens the ESP-IDF flash manifest and images into a browser-hostable bundle, creates SHA-256 checksums and packages a ZIP. The portal deployment publishes these assets with the site, so the browser can fetch the latest firmware without requiring GitHub authentication.

The build declares 16 MiB SPI flash to match the measured board. The partition table remains limited to the known-good first 8 MiB; do not expand partition offsets until the resulting firmware has passed board-level validation.

## Hardware reference

See [Cheeko Gotchi v1.2 board reference](BOARD-CHEEKO-GOTCHI-V1.2.md) for GPIO assignments, buses, peripheral addresses and unresolved hardware discrepancies.

## Before production

1. Run the complete hardware acceptance checklist and record measured results.
2. Validate display, touch, audio, microphone, accelerometer, power and USB flashing.
3. Complete BLE pairing/security review and test portal compatibility on supported browsers.
4. Generate and protect release signing keys offline; implement and test Secure Boot V2, flash encryption, encrypted NVS and signed OTA/recovery.
5. Complete iOS ANCS interoperability and app package signing/update design.
6. Only after a tested recovery plan exists, provision irreversible eFuses on production hardware.

See [Security and release](SECURITY-AND-RELEASE.md). Never treat a successful CI build as proof of hardware correctness or production security.
