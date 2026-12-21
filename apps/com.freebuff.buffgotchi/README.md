# Buffgotchi

- **App ID:** `com.freebuff.buffgotchi`
- **Version:** `1.0.0`
- **Target:** ESP32-S3 / Xtensa
- **Bundle format:** MicroPixel Cgotchi app bundle (`MPXBNDL`)
- **Core ABI:** `131072`
- **Minimum display:** 240 × 240

## Release artifact

The release artifact is `releases/1.0.0/buffgotchi.bin` (128 KiB). Its SHA-256 is:

```text
5b6d079da7af21b62ffbf44abcaeb716fb7ac90bdde684204f14b846c2ad0334
```

The exact previously tested 131,072-byte bundle is committed at this path. The portal build verifies the MPXBNDL signature, byte size and SHA-256 and will fail closed if the artifact is missing or differs. The original application source has not been supplied; do not rebuild or replace the binary as part of portal integration. The portal build verifies the MPXBNDL signature, byte size and SHA-256 and will fail closed if the artifact is missing or differs. The original application source has not been supplied; do not rebuild or replace the binary as part of portal integration.

## Install for local testing

Use the official Cgotchi CLI with USB transport:

```powershell
& "$env:USERPROFILE\Documents\Cgotchi-Tools\.venv\Scripts\python.exe" `
  "$env:USERPROFILE\Documents\Cgotchi-Tools\tools\cgotchi" `
  --transport usb app install ".\releases\1.0.0\buffgotchi.bin" --start
```

The `--transport usb` global option must appear before the `app` subcommand.
