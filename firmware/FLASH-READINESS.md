# Cheeko hardware bring-up readiness

## Confirmed on the user's physical watch

- USB serial device enumerates as `USB Serial Device (COM7)` on Windows.
- ESP32-S3 QFN56, silicon revision v0.2.
- 8 MB embedded PSRAM.
- 16 MB external flash detected by esptool.
- 40 MHz crystal; USB-Serial/JTAG interface.
- The chip responds to esptool without entering a manual BOOT-button sequence.

## Firmware layout policy

- Keep the conservative 8 MB partition map even though the chip has 16 MB flash.
- Preserve NVS; do not use a full-chip erase for initial bring-up.
- The firmware build must produce and validate the complete portal bundle and manifest.
- Flash only the exact bundle produced by a successful CI run for the reviewed PR commit.
- Confirm every manifest image offset and image end address is within the detected 16 MB device capacity before writing.

## First-boot acceptance sequence

1. Confirm the selected firmware artifact and its SHA-256 digest.
2. Confirm the portal flasher uses the matching manifest and all required images.
3. Use the flasher's non-erase-all path; do not issue `erase_flash`.
4. Capture serial output from reset and record boot result.
5. Verify display orientation/backlight, touch response, physical buttons, stable idle operation and repeated cold boots.
6. Verify GPIO2 remains low during normal operation and only changes during the intentional shutdown path.
7. Record any failure before attempting another write.

## Current status and safety boundary

Hardware identification is complete, but firmware flashing has **not** been performed. A successful compile/package job is necessary but does not prove the display, touch, power controls or boot stability on the physical watch. Do not treat this document or the hardware identification results as approval to flash. Flashing requires a fresh successful CI run for the current PR head, inspection of its artifact manifest and bundle, and an explicit go-ahead after that review.
