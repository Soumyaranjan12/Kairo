# Kairo app store and USB installation

## Distribution model

Kairo uses the Cgotchi app bundle format. The repository stores each app under `apps/<app-id>/` and publishes catalog metadata through `catalog/apps.json`.

The app's `app.json` mirrors the manifest embedded in the bundle. `release.json` records the app ID, version, target, relative artifact path, byte size and SHA-256. Before every build, `portal/scripts/validate-app-catalog.mjs` verifies the catalog, manifests, bundle path, MPXBNDL signature, exact byte size and SHA-256. The sync script only copies validated app packages into Vite's static public directory. A missing or altered binary blocks the build rather than publishing a broken download link.

The Buffgotchi 1.0.0 catalog and release metadata are present, but the 131,072-byte bundle is currently absent from the Git branch. The exact previously tested binary must be restored at `apps/com.freebuff.buffgotchi/releases/1.0.0/buffgotchi.bin` before the portal can be published. Do not rebuild it from source; the original source was not supplied.

## USB transport

The portal's browser transport follows the USB control protocol implemented by the official Cgotchi CLI in [`tools/micropixel`](https://github.com/ALTIO-AI-PRIVATE-LIMITED/Cgotchi/blob/main/tools/micropixel). The official CLI source is the protocol reference; this document does not claim that the browser app-store source itself is published in that repository.

- Serial baud rate: 115200.
- Initial handshake: `HELLO`; the response identifies protocol version 1 and the device's maximum transfer chunk size.
- Control frames: `MPX1 <request-id> <operation> [arguments]\n`.
- App inventory: `APP_LIST <offset>`.
- Install begin: `APP_INSTALL_BEGIN <app-id> <size-bytes> <sha256>`.
- Install data: `APP_INSTALL_CHUNK <offset> <base64-data>`.
- Install commit: `APP_INSTALL_COMMIT`.
- Failed transfer: `APP_INSTALL_ABORT`.
- Start app: `APP_START <app-id>`.

The device acknowledges every chunk with its next expected byte offset. The portal verifies the catalogued size and SHA-256 before opening an install session, then checks each device acknowledgment and commits only after all bytes have been accepted. It starts the app only after the install operation succeeds.

## Safety boundaries

- App installation is not firmware flashing.
- The app store must never invoke ESP-IDF, esptool-js, ROM bootloader flashing, partition writes or firmware update operations.
- USB permission is requested only after the user presses the connect button.
- A selected serial port is accepted only after the Cgotchi `HELLO` handshake succeeds.
- Bundle size and SHA-256 must match the catalog before any bytes are sent.
- On a transfer failure, the portal attempts `APP_INSTALL_ABORT` and reports the error; it must not claim success.
- Existing Kairo firmware files and firmware-debug work are retained separately and are not part of this app-store branch's install flow.

## Current app

`com.freebuff.buffgotchi` version `1.0.0` is packaged as a prebuilt binary. The binary was supplied already built and previously installed successfully through the official CLI. The original source project was not supplied, so this repository must not claim to reproduce or rebuild it.

The current physical-device portal transport still needs end-to-end validation in desktop Chrome or Edge with the Cgotchi connected over USB.
