# Kairo apps

Kairo distributes device applications as versioned Cgotchi app bundles. Each app lives under `apps/<app-id>/`, with an `app.json` manifest, documentation, and release artifacts under `releases/<version>/`.

## Current release

- `com.freebuff.buffgotchi` — Buffgotchi `1.0.0` (prebuilt, tested app bundle).

See the app's own README and manifest for its artifact path, compatibility metadata, and SHA-256. The portal catalog is maintained in `catalog/apps.json`.

## Development policy

- Keep each app isolated in its own directory.
- Preserve released binaries; publish new versions into new versioned directories.
- Record artifact size and SHA-256 in the app manifest and catalog.
- Use the official Cgotchi toolchain and installation protocol. Do not treat an app bundle as firmware or flash it with ESP-IDF/esptool.
- Do not claim source availability when only a compiled bundle has been supplied.
