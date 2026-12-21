# Kairo

**Kairo is an app-first companion portal and app catalog for Cgotchi devices.** It distributes versioned MicroPixel app bundles and installs them directly to a connected device over USB from a desktop browser.

## Repository

- `portal/` — Svelte 5 + Vite app store and device portal.
- `apps/` — versioned Cgotchi app packages, manifests, documentation and release bundles.
- `catalog/` — app catalog metadata consumed by the portal.
- `firmware/` — retained legacy Kairo firmware work; not part of the app installation flow and not currently under active development.
- `docs/` — architecture, device protocol, app distribution and development notes.

## Live portal

https://soumyaranjan12.github.io/Kairo/

Use desktop Chrome or Edge over HTTPS for Web Serial. The browser asks you to select the USB device; the portal then verifies the Cgotchi USB handshake before offering app installation. iOS Safari and Firefox do not support this Web Serial workflow.

## Install apps from the portal

1. Connect the Cgotchi using a USB-C data cable.
2. Open **App store** and select **Connect Cgotchi over USB**.
3. Choose the device's USB serial port in the browser prompt.
4. Choose an app and select **Install & launch**.

The portal downloads the catalogued bundle, verifies its byte size and SHA-256 digest, then transfers it using the Cgotchi USB app-control protocol. Installation and starting an app are separate device operations. This workflow installs an app package; it does not flash ESP32 firmware.

The portal currently uses the USB control protocol implemented by the official Cgotchi CLI. The browser transport is a Kairo implementation and still requires end-to-end validation against the physical device before it should be treated as production-ready. See [docs/app-store.md](docs/app-store.md).

## App package layout

Each app is stored under its stable app ID:

```text
apps/
  <app-id>/
    app.json
    release.json
    README.md
    releases/
      <version>/
        <app-bundle>.bin
catalog/
  apps.json
```

- `app.json` mirrors the app manifest embedded in the official bundle.
- `release.json` records the app ID, version, target, artifact path, size and SHA-256.
- `catalog/apps.json` is the public catalog used by the portal.
- The portal prebuild script copies catalog metadata and app package files into Vite's static public directory.

Preserve released artifacts. Publish changed app binaries under a new version directory and update the catalog and release metadata together.

## Current catalog

- **Buffgotchi 1.0.0** — catalog metadata is present for `com.freebuff.buffgotchi`, ESP32-S3 / Xtensa, 128 KiB.
- The release binary is not currently present in the Git branch. The release validator intentionally blocks portal builds and deployment until the exact previously tested artifact is restored. The original source code has not been supplied.

## Local portal development

```powershell
cd portal
npm install
npm run check
npm run build
npm run dev
```

`npm run build` runs the app/catalog synchronization step before Vite builds the portal.

## Firmware status

The `firmware/` tree and existing firmware workflows are retained as historical Kairo development work. The current direction is to stop independent firmware development and use the official Cgotchi host firmware with guest app bundles. Do not use ESP-IDF, esptool or the Kairo firmware flasher to install a Cgotchi app bundle.

The legacy firmware has not been certified as a production release. Security features and physical peripheral acceptance described in the existing firmware documentation remain incomplete.

## References

- [Official Cgotchi repository](https://github.com/ALTIO-AI-PRIVATE-LIMITED/Cgotchi)
- [Official Cgotchi app SDK quickstart](https://github.com/ALTIO-AI-PRIVATE-LIMITED/Cgotchi/blob/main/guest/sdk/QUICKSTART.md)
- [Kairo app-store implementation notes](docs/app-store.md)
