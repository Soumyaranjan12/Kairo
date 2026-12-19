# Kairo firmware

Independent ESP-IDF firmware for **Cheeko Gotchi v1.2 (ESP32-S3R2)**.

Kairo is maintained independently in this repository. The company-owned `ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi` repository is reference-only and is never modified by this project.

## Toolchain and target

- ESP-IDF **v5.5.2**
- Target: **ESP32-S3**
- Build system: ESP-IDF CMake / `idf.py`
- Development flash map: conservative first **8 MiB**; physical flash ID must be verified.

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

The firmware build is a **development bring-up image**, not a production-secured release. Driver register sequences, display orientation/color order, touch transform, codec behavior, power sequencing, BLE interoperability and flash capacity still require physical board validation. ANCS is experimental and not yet verified end-to-end with iOS.

## Build locally

Run from this directory in an ESP-IDF 5.5.2 environment:

```bash
idf.py set-target esp32s3
idf.py build
```

The GitHub Actions workflow runs the partition-map validator, builds the firmware and creates the SPIFFS app image. It publishes a `kairo-esp32s3-firmware` artifact containing the binaries and ESP-IDF `flasher_args.json` manifest.

## Hardware reference

See [Cheeko Gotchi v1.2 board reference](BOARD-CHEEKO-GOTCHI-V1.2.md) for GPIO assignments, buses, peripheral addresses and unresolved hardware discrepancies.

## Before production

1. Verify exact flash manufacturer/ID and PSRAM mode on the physical board.
2. Run the complete hardware acceptance checklist and record measured results.
3. Validate display, touch, audio, microphone, accelerometer, power and USB flashing.
4. Complete BLE pairing/security review and test portal compatibility on supported browsers.
5. Generate and protect release signing keys offline; implement and test Secure Boot V2, flash encryption, encrypted NVS and signed OTA/recovery.
6. Complete iOS ANCS interoperability and app package signing/update design.
7. Only after a tested recovery plan exists, provision irreversible eFuses on production hardware.

See [Security and release](SECURITY-AND-RELEASE.md). Never treat a successful CI build as proof of hardware correctness or production security.
