# Kairo

**Kairo** is the companion portal and app ecosystem for Cheeko Gotchi (Cgotchi), a small desk companion built by Samochi.

## What lives here

- `portal/` — browser-based Kairo device portal and app store
- `apps/` — installable Cgotchi app projects
- `firmware/` — firmware source references and published releases
- `catalog/` — app and firmware metadata consumed by the portal
- `docs/` — architecture, device protocol and developer documentation

## Portal

The portal is built with Svelte 5 and Vite. It is designed to:

- Discover and identify a Cgotchi device
- Browse compatible apps and manage installed apps
- Inspect firmware releases and safely update devices
- Provide device settings, status and diagnostics

## Important implementation constraints

- Web Bluetooth requires a compatible browser and a device firmware GATT service.
- Desktop USB serial access uses Web Serial in supported Chromium browsers over HTTPS or localhost; the current portal can request and open a selected serial port at 115200 baud, but firmware flashing is not implemented yet.
- Wi-Fi OTA is only available when firmware implements an authenticated, encrypted update service.
- iOS Safari does not support the Web Serial flashing workflow.
- App installation requires a device-side app runtime, package format and installer. A catalog listing alone does not make an app executable.

The current portal is an initial UI foundation. Device inventory, app lifecycle and firmware update operations remain gated on the firmware-side protocol and runtime.

See [docs/architecture.md](docs/architecture.md) and [docs/device-protocol.md](docs/device-protocol.md).
