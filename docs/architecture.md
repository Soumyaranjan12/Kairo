# Samochi Apps architecture

## Goals

Create one source of truth for Cgotchi apps, firmware releases, device compatibility, and the browser portal.

## Proposed repository layout

```text
samochi_apps/
├── apps/                    # Installable Cgotchi app projects
│   └── <app-id>/
│       ├── app.json         # App manifest
│       ├── src/
│       ├── assets/
│       └── README.md
├── firmware/
│   ├── releases/            # Published firmware metadata and artifacts
│   └── source/              # Firmware source projects (or submodules if needed)
├── portal/                  # Browser device manager and app store
├── sdk/                     # Public device/app APIs and build tooling
├── catalog/
│   ├── apps.json            # Generated app catalog
│   └── firmware.json        # Generated firmware catalog
├── schemas/                 # JSON schemas for manifests/catalogs
├── docs/
│   ├── architecture.md
│   └── device-protocol.md
└── .github/workflows/       # Validation and release automation
```

## Portal responsibilities

1. Connect: discover Cgotchi over BLE, pair/bond where required, and identify model, hardware revision, firmware version, bootloader and capabilities.
2. Inventory: read installed apps and storage/partition information from a versioned device-management protocol.
3. Catalog: load app and firmware manifests from this repository's published catalog.
4. Compatibility: filter by device model, hardware revision, firmware API level, memory/storage requirements and permissions.
5. Install apps: transfer a validated package, verify its digest/signature, install it through the firmware app manager, then confirm the installed version.
6. Update firmware: show release notes and compatibility, require explicit confirmation, transfer via Web Serial in supported desktop browsers or secure Wi-Fi OTA when available, and verify post-update health.
7. Recovery: provide a documented recovery path and never silently interrupt power-sensitive firmware updates.

## Browser/device transports

### Web Bluetooth

Use for discovery, pairing, device identity, status, app inventory and control messages. The Cgotchi firmware must implement a documented GATT service and protocol. Bluetooth permissions are user-initiated and browser support varies.

### Web Serial

Use for desktop firmware flashing through the ESP32 ROM bootloader or a supported serial bootloader. This requires a secure context (HTTPS or localhost) and a compatible Chromium browser. It is not a universal mobile-browser capability; in particular, do not promise Web Serial flashing from iOS Safari.

### Wi-Fi OTA

Prefer for routine firmware updates after the device is already provisioned. The firmware must expose an authenticated, encrypted OTA endpoint, validate signed images, enforce hardware/version constraints, and support rollback/recovery. Do not expose an unauthenticated firmware upload endpoint.

## Critical dependency: firmware-side runtime

The portal cannot install arbitrary apps until Cgotchi firmware has:
- A defined app package format and ABI/API version
- An app manager/installer and persistent app storage
- A runtime or supported execution model (for example, native components compiled into firmware, or a sandboxed bytecode/runtime)
- Device-side package verification and compatibility checks
- A versioned BLE management protocol and/or authenticated OTA service

The app catalog and UI should be developed against a protocol simulator first, then connected to real firmware as these capabilities land.

## Security baseline

- HTTPS portal origin only (localhost permitted for development).
- No long-lived device secrets embedded in the portal or public catalog.
- Pairing/bonding and authenticated device sessions.
- Signed firmware and app packages; SHA-256 integrity checks are not a substitute for signatures.
- Explicit permission declarations and user confirmation before install/update.
- Firmware anti-rollback policy with a recovery mechanism.
- Strict size, target, version and hardware compatibility validation.
- Do not accept arbitrary URLs or unsigned binary payloads from app metadata.

## Initial implementation phases

1. **Foundation:** repository layout, manifest schemas, catalog validation and protocol specification.
2. **Portal shell:** app store UI, firmware library, device connection screen and simulated device.
3. **Device protocol:** implement BLE discovery/identity/inventory in Cgotchi firmware; add protocol conformance tests.
4. **App lifecycle:** define package format, installer, runtime and install/update/uninstall operations.
5. **Firmware lifecycle:** desktop Web Serial flashing, signed release verification, Wi-Fi OTA and recovery.
6. **Release automation:** build, sign, publish artifacts and update generated catalogs.

## Decisions to lock before shipping

- App execution model and ABI/API compatibility policy.
- BLE GATT service UUIDs, characteristics, framing, MTU/chunking, acknowledgements and reconnect semantics.
- Firmware partition layout, bootloader strategy, OTA slots and rollback.
- Signing key custody and release process.
- Whether firmware source is maintained here directly or linked as a submodule to the existing firmware repository.
