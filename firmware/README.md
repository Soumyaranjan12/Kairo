# Kairo firmware

Independent ESP-IDF firmware for **Cheeko Gotchi v1.2 (ESP32-S3)**.

This is the canonical firmware source maintained in the Kairo repository. It does not depend on, fork, or modify the company-owned `ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi` repository.

## Toolchain

- ESP-IDF: **v5.5.2**
- Target: **ESP32-S3**
- Build system: ESP-IDF CMake / `idf.py`

## Board reference

See [Cheeko Gotchi v1.2 board reference](BOARD-CHEEKO-GOTCHI-V1.2.md) for the source-reconciled GPIO map, buses, peripheral identities, bring-up constraints, and unresolved hardware discrepancies. Flash capacity and display orientation/color order must be validated on the physical unit before finalizing partitions or display settings.

## Build

Run from this directory in an ESP-IDF 5.5.2 environment:

```bash
idf.py set-target esp32s3
idf.py build
```

The initial firmware is intentionally a bootable foundation only. It reports chip and build information over the serial console. Display, touch, audio, microphone, accelerometer, BLE management, ANCS, app runtime, OTA and USB flashing are not claimed as implemented.

## Implementation sequence

1. Recreate the Cheeko Gotchi v1.2 board-support package from verified board documentation and hardware measurements.
2. Bring up display and touch, with a repeatable hardware self-test.
3. Add audio codec, microphone and accelerometer services.
4. Define and implement Kairo's versioned BLE device-management protocol.
5. Integrate phone notifications (ANCS) without compromising the management BLE role.
6. Add signed firmware update, recovery and app-runtime capabilities.

## Hardware accuracy

Do not guess GPIO assignments, display initialization commands, touch transforms, I2C addresses, partition sizes or BLE UUIDs. Record each value with its source and validate it on the physical board before enabling the corresponding driver.

The existing Cheeko Gotchi hardware-test project is a technical reference only. Kairo firmware remains independently maintained here.
