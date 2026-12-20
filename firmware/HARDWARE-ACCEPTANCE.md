# Kairo physical hardware acceptance checklist

Board under test: Cheeko Gotchi v1.2 / ESP32-S3R2  
Firmware: record exact Git commit and firmware version for every run.  
Operator/date/unit serial: record locally; do not publish device identifiers.

> CI compilation is not hardware validation. Mark a test PASS only after observing the physical result and saving a serial log/photo or measurement. Use FAIL or BLOCKED otherwise.

## 1. Pre-flash identity and safety

- [ ] Confirm PCB revision is v1.2 and ESP32-S3R2 module marking.
- [ ] Read flash JEDEC ID and capacity; reconcile 8 MiB vs 16 MiB documentation.
- [ ] Confirm PSRAM is detected and report size/mode.
- [ ] Measure USB input and board supply rails; check for abnormal heating.
- [ ] Verify BOOT, RESET, power key, charge detect and volume buttons.
- [ ] Keep Secure Boot / flash-encryption eFuses untouched during bring-up.

## 2. USB and boot

- [ ] Windows Chrome/Edge Web Serial lists the board's USB interface.
- [ ] Browser flasher identifies ESP32-S3, not merely a generic ESP32.
- [ ] Flash only a matching Kairo artifact; verify all offsets against `flasher_args.json`.
- [ ] Cold boot and capture complete serial log.
- [ ] Confirm no boot loop, watchdog reset, brownout or partition-table error.
- [ ] Confirm firmware reports correct model, board revision and version.

## 3. Display and touch

- [ ] LCD initializes repeatedly from cold boot.
- [ ] Confirm 240×296 geometry, rotation, mirroring, RGB/BGR color order and brightness.
- [ ] Inspect solid red/green/blue/white/black screens for artifacts and dead pixels.
- [ ] Confirm backlight is off during safe early initialization and on after display setup.
- [ ] Confirm CST810 touch IRQ and I²C communication.
- [ ] Complete three-point calibration; test all corners and center.
- [ ] Repeat after reboot and confirm calibration persistence/expected behavior.

## 4. Motion, audio and buttons

- [ ] Confirm LIS2DH12 identity and stable X/Y/Z readings at rest.
- [ ] Tilt each axis and verify sign, scale and orientation.
- [ ] Confirm ES8311 and ES7210 ACK at documented addresses.
- [ ] Play startup tone at low volume; check distortion, clipping and speaker heating.
- [ ] Record microphone samples/peak in quiet room and with known sound source.
- [ ] Confirm speaker amplifier remains muted during boot and after audio failure.
- [ ] Test volume up/down, BOOT, charging detect and power key.
- [ ] Verify long-press power-off latch behavior and safe restart.

## 5. BLE and portal

- [ ] Pair from supported desktop Chrome/Edge and accept OS pairing prompt if shown.
- [ ] Read encrypted device info and status immediately after pairing.
- [ ] Run ping repeatedly; verify request IDs and response opcodes match.
- [ ] List apps and launch bundled sample app.
- [ ] Disconnect/reconnect repeatedly; ensure stale requests reject and advertising resumes.
- [ ] Confirm unpaired clients cannot read protected characteristics or issue commands.
- [ ] Test Wi-Fi provisioning only while BOOT is held; verify invalid SSID/password handling.
- [ ] Verify stored credentials reconnect after cold boot.
- [ ] Verify no credentials or sensitive payloads appear in serial logs.
- [ ] Test iOS ANCS separately; mark BLOCKED until iPhone notification authorization and full event/attribute flow are verified.

## 6. Runtime, storage and OTA

- [ ] Confirm SPIFFS mounts at `/apps` and the app list reports only directories containing `main.wasm`.
- [ ] Run a known-good WASM sample app; test the 512 KiB file limit, app-ID validation, instantiation failures, traps and repeated launches. Note: the current `apps/examples/hello/main.cpp` is source only and must be compiled to `main.wasm` before it can run.
- [ ] Test BLE app launch, repeated app launches and the busy response; verify the app task exits cleanly.
- [ ] Verify OTA remains disabled on development builds.
- [ ] Do not test signed OTA until Secure Boot V2, key management, image verification and rollback/recovery have been implemented and reviewed.

## 7. Release gate

A release is not production-ready until every applicable item is PASS, all BLOCKED items have an owner and disposition, the exact flash capacity is confirmed, security provisioning and recovery are validated on sacrificial hardware, and signed release artifacts are reproducible.

| Area | Result | Evidence / issue |
|---|---|---|
| Flash / PSRAM | BLOCKED | |
| USB / boot | BLOCKED | |
| Display | BLOCKED | |
| Touch | BLOCKED | |
| Motion | BLOCKED | |
| Audio / microphone | BLOCKED | |
| Buttons / power | BLOCKED | |
| BLE / portal | BLOCKED | |
| Wi-Fi | BLOCKED | |
| WAMR / SPIFFS | BLOCKED | |
| ANCS | BLOCKED | |
| Secure boot / OTA | BLOCKED | |
