# AmoledOS reference and Cheeko port plan

## Decision

AmoledOS is the selected reference project for Kairo's watch UI, pet behaviour, launcher, app catalogue and browser portal concepts. It is **not** a firmware image to flash directly to Cheeko Gotchi v1.2.

Reference: [charliejgallo/ESP32S3_AmoledOS](https://github.com/charliejgallo/ESP32S3_AmoledOS), inspected at commit `6a55aaee8c96acaebec7a2ffab0c6ea0d17ed975` (MIT License).

## Why it is a reference, not a direct port

- AmoledOS targets Waveshare ESP32-S3-Touch-AMOLED-1.8 (368x448 AMOLED), not Cheeko's JD9853 296x240 LCD.
- Its board layer expects a different BSP, PMU, display, touch and sensor topology.
- Its dynamic native app loader loads ELF shared objects (`.so`) from a microSD card. Kairo's agreed app model is C/C++ compiled to WebAssembly and executed by WAMR.
- The pet face is a good behavioural/design reference: expressive eyes, blink, happy/stroke, sleepy state, motion response and persisted selection/configuration.

We will reimplement the compatible concepts in Kairo rather than transplanting the Waveshare board support or changing the app ABI.

## Cheeko hardware contract

| Subsystem | Cheeko Gotchi v1.2 | Kairo port |
|---|---|---|
| MCU | ESP32-S3R2 | ESP-IDF target esp32s3 |
| Flash / PSRAM | 16 MB / 8 MB | Keep measured hardware config |
| Display | JD9853, 296x240 landscape | Keep Cheeko SPI panel driver |
| Touch | CST810, I2C 0x15 | Keep Cheeko touch driver and calibrate physically |
| Motion | SC7A20-compatible, WHO_AM_I 0x33 at 0x19 | Keep verified accelerometer path |
| Audio | ES8311 + ES7210 | Defer until stable display/pet boot |
| Power | GPIO3 key, GPIO2 power latch | Keep vendor-safe GPIO semantics; GPIO2 low during normal operation |
| App storage | Internal flash SPIFFS currently | Local-first abstraction; cloud backend later |

## App and storage architecture

- Keep C/C++ -> WASM -> WAMR. Do not replace it with AmoledOS's native ELF `.so` loader.
- Keep app files isolated under `/apps/<app-id>/main.wasm` and evolve this into a versioned, signed package format.
- Use the current local SPIFFS volume as the first storage backend, with explicit capacity checks and transactional install/update. Current partition is 0x1D0000 bytes; this is a constrained initial package store, not unlimited app storage.
- Define a storage service boundary so a future cloud backend can sync app packages, pet state and settings. Cloud storage is deliberately out of scope for this hardware bring-up.
- Connector integrations should be permission-scoped services exposed through stable WASM host imports. Do not give apps unrestricted network or credential access.

## Delivery phases

1. **Hardware-safe boot:** fix known GPIO3 input bias, verify power latch stays low, then validate repeated cold boots and stable backlight on Cheeko.
2. **Display and touch:** confirm JD9853 orientation, colour order, full-screen stability and CST810 calibration on the physical watch.
3. **Companion pet:** add an always-visible pet with idle breathing/bobbing, blink and tap-to-happy expression. Then add motion/night/charging/battery reactions only when those inputs are verified.
4. **App platform:** WAMR host API, app manifest/permissions, signed packages, safe install/update/rollback and a portal app catalogue.
5. **Connectors and cloud:** permission-controlled connector service and replaceable storage backend; implement after the local firmware is reliable.

## Current limitations

- The first pet implementation is a UI prototype. It is not a full virtual-pet simulation and has no feeding, health, inventory, cloud sync or persistent state yet.
- Battery level must remain unknown until Cheeko's actual battery measurement path is verified.
- No firmware from this branch is approved for flashing until GitHub Actions passes and the physical acceptance checklist is completed.
