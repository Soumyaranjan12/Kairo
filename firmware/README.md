# Kairo firmware

Independent ESP-IDF firmware for **Cheeko Gotchi v1.2 (ESP32-S3R2)**.

Kairo is maintained independently in this repository. The company-owned `ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi` repository is reference-only and is never modified.

## Current bring-up firmware

- ESP-IDF v5.5.2 / ESP32-S3.
- JD9853 296x240 landscape display with LVGL UI.
- CST810 touch with three-point calibration.
- SC7A20-compatible accelerometer identity (WHO_AM_I 0x33).
- GPIO39/40 volume keys; GPIO0 BOOT/service input.
- GPIO3 power key: 3-second hold requests shutdown.
- GPIO2 power latch: held low during normal operation; driven high only by shutdown.
- Optional Wi-Fi and encrypted BLE device-management services.
- WebAssembly Micro Runtime (WAMR) replaces the Lua prototype. Apps are loaded from `/apps/<id>/main.wasm`; the current runtime is an initial WASM execution layer, not yet the complete public hardware SDK.

The app volume is optional. A missing or blank SPIFFS partition must not prevent the core firmware from reaching its ready state. NVS is never automatically erased. Audio is not initialized or played at boot; this avoids unexpected sound and leaves codec bring-up to a deliberate test.

## Build

GitHub Actions builds the ESP32-S3 image and browser flash bundle on pushes and pull requests. For local builds, use ESP-IDF 5.5.2:

```bash
idf.py set-target esp32s3
idf.py build
```

## Hardware validation status

A successful CI build proves compilation and packaging only. It does not prove display orientation/color, touch calibration, battery measurement, audio, radio interoperability, power behavior or USB flashing on the physical watch. Complete `HARDWARE-ACCEPTANCE.md` before calling this a validated release.

Do not enable irreversible eFuses or flash encryption until a tested recovery process and signed release artifacts exist.
