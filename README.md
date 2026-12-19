# Kairo

**Kairo** is an independently developed firmware and companion portal for Cheeko Gotchi v1.2 / ESP32-S3R2.

## Repository

- `portal/` — Svelte 5 + Vite device portal, BLE management client and browser USB firmware flasher.
- `firmware/` — ESP-IDF 5.5.2 ESP32-S3 firmware, drivers, Lua runtime and bundled apps.
- `apps/` — sample Kairo apps.
- `catalog/` — portal catalog metadata.
- `docs/` — hardware reference, device protocol, security notes and acceptance criteria.

## Live portal

https://soumyaranjan12.github.io/Kairo/

Use desktop Chrome or Edge over HTTPS for Web Serial flashing. Web Bluetooth also requires a supported Chromium browser. iOS Safari does not support the Web Serial workflow.

## USB firmware flashing

The portal uses Web Serial and `esptool-js` to communicate with the ESP32-S3 ROM bootloader. It validates the target chip and flash information, then flashes the ESP-IDF `flasher_args.json` bundle and verifies the written images. A browser showing “serial port opened” proves only that the browser opened a port; it does not prove a successful ESP32 ROM handshake or a completed flash.

If automatic firmware retrieval is unavailable, download the firmware bundle from the successful GitHub Actions firmware build and select its `flasher_args.json` manifest in the portal. Do not mix binaries from different builds.

## Firmware status and safety

The firmware builds in CI and includes device discovery, display/touch/motion/audio bring-up paths, BLE management, a bounded Lua runtime and a conservative 8 MiB partition map. The actual board must be validated before treating any peripheral as working.

**This is not yet a production-certified firmware release.** Physical board acceptance is pending, including the ROM bootloader handshake, actual flash JEDEC capacity, display orientation/colors, touch calibration, audio, buttons, power, Wi-Fi and BLE interoperability. Board references disagree on flash capacity; do not change partition offsets until the physical chip is identified.

Secure Boot V2, flash encryption, encrypted NVS, authenticated BLE pairing/MITM, production OTA signing and irreversible eFuse provisioning are deliberately not enabled. ANCS and dynamic signed app installation are not end-to-end implemented. See [firmware/SECURITY.md](firmware/SECURITY.md) and [firmware/HARDWARE-ACCEPTANCE.md](firmware/HARDWARE-ACCEPTANCE.md).

## Build and validation

- Portal: `cd portal && npm install && npm run build`
- Firmware: ESP-IDF 5.5.2 container build is defined in GitHub Actions.
- CI validates the partition map and development safety invariants before building the firmware.

See [docs/architecture.md](docs/architecture.md) and [docs/device-protocol.md](docs/device-protocol.md).

The company-owned `ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi` repository is reference-only; all Kairo implementation changes live in this repository.
