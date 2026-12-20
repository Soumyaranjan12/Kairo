# Kairo

**Kairo** is an independently developed firmware and companion portal for Cheeko Gotchi v1.2 / ESP32-S3R2.

## Repository

- `portal/` — Svelte 5 + Vite device portal, BLE management client and browser USB firmware flasher.
- `firmware/` — ESP-IDF 5.5.2 ESP32-S3 firmware, board drivers and WAMR WebAssembly runtime.
- `apps/` — C/C++ source apps compiled to WebAssembly.
- `catalog/` — portal catalog metadata.
- `docs/` — architecture, device protocol, security notes and acceptance criteria.

## Live portal

https://soumyaranjan12.github.io/Kairo/

Use desktop Chrome or Edge over HTTPS for Web Serial flashing. Web Bluetooth also requires a supported Chromium browser. iOS Safari does not support the Web Serial workflow.

## USB firmware flashing

The portal downloads the latest firmware bundle from its own GitHub Pages deployment. It fetches the ESP-IDF `flasher_args.json` manifest and every referenced image automatically; no GitHub Actions login, manual ZIP extraction or ESP-IDF installation is required. A direct ZIP download and manual bundle override are also provided.

The portal verifies the ESP32-S3 ROM bootloader identity and reads SPI flash capacity before writing. The current physical Cheeko Gotchi v1.2 board was identified as ESP32-S3 revision v0.2 with 8 MiB embedded PSRAM and 16 MiB SPI flash. The firmware is configured for 16 MiB flash while retaining the proven conservative 8 MiB partition map; the remaining flash is intentionally unpartitioned. The portal blocks a bundle whose declared flash requirement exceeds the detected capacity.

A browser showing “serial port opened” proves only that the browser opened a port; it does not prove a successful ESP32 ROM handshake or a completed flash.

## App model\n\nKairo apps are authored in C/C++ and compiled to WebAssembly. Lua is not part of the target app architecture. The initial WAMR execution layer accepts `main.wasm` under `/apps/<app-id>/`; the stable hardware-import SDK, app package signing, install/update transactions and per-app fuel accounting are still being completed.\n\n## Firmware status and safety

The firmware build includes device bring-up paths for display, touch, motion, audio, BLE management, the WAMR WebAssembly runtime and an optional app filesystem. CI validates the partition map and development safety invariants. Physical peripheral acceptance remains pending.

**This is not yet a production-certified firmware release.** Display orientation/colors, touch calibration, audio, buttons, power, Wi-Fi, BLE interoperability and normal boot after flashing still require physical acceptance testing.

Secure Boot V2, flash encryption, encrypted NVS, authenticated BLE pairing/MITM, production OTA signing and irreversible eFuse provisioning are deliberately not enabled. ANCS and dynamic signed app installation are not end-to-end implemented. See [firmware/SECURITY.md](firmware/SECURITY.md) and [firmware/HARDWARE-ACCEPTANCE.md](firmware/HARDWARE-ACCEPTANCE.md).

## Build and validation

- Portal: `cd portal && npm install && npm run build`
- Firmware: ESP-IDF 5.5.2 container build is defined in GitHub Actions.
- The Pages deployment builds firmware, generates a flat browser bundle and publishes it under `/Kairo/firmware/`.
- The standalone firmware workflow also publishes a 30-day `kairo-esp32s3-firmware` Actions artifact.

See [docs/architecture.md](docs/architecture.md) and [docs/device-protocol.md](docs/device-protocol.md).

The company-owned `ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi` repository is reference-only; all Kairo implementation changes live in this repository.
