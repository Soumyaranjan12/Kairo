# Samochi Apps

The central app and firmware ecosystem for **Cheeko Gotchi (Cgotchi)**.

This repository is intended to hold:
- Installable Cgotchi apps and their source code
- Firmware builds and release metadata
- Shared SDKs, device APIs, and reusable components
- The browser-based device portal
- App and firmware manifests used by the portal

## Product direction

The portal is the control center for a connected Cgotchi. It should discover and identify the device, show installed apps and available compatible apps, install/update/remove apps, and offer compatible firmware releases with safe update flows.

## Repository status

This repository is being initialized. No existing app or firmware projects have been migrated yet.

## Key constraints

- Direct browser-to-device connection should use Web Bluetooth where supported.
- Firmware flashing from desktop browsers should use Web Serial with a supported Chromium browser and HTTPS.
- Wi-Fi OTA can be offered only when the installed firmware implements a secure OTA service.
- iOS Safari does not support the Web Serial flashing workflow. The portal must show this clearly rather than implying that every browser can flash firmware.
- An app is installable only when the device firmware exposes a compatible app runtime/installer. A catalog entry alone does not make arbitrary app binaries executable.

See [docs/architecture.md](docs/architecture.md) for the initial architecture and phased implementation plan.
