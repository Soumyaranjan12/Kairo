# Kairo USB serial connection

Status: USB serial port selection and open flow implemented; physical ESP32-S3 connection not yet verified.

## Why USB was not detected

The initial portal implementation only called Web Bluetooth's `navigator.bluetooth.requestDevice()`. It checked whether `navigator.serial` existed but never requested a serial port or opened it. A USB-connected board therefore had no USB connection path in the UI.

## Current implementation

In `portal/src/App.svelte`:

- **Connect USB** invokes `navigator.serial.requestPort()` from a user click. Browsers intentionally require this permission picker; a page cannot silently scan every USB device.
- After the user selects a port, the portal opens it at **115200 baud**.
- The portal displays available USB vendor/product IDs when the browser exposes them.
- **Disconnect USB** closes the selected serial port.
- USB serial and BLE are separate transports; the BLE button remains available independently.

This is a serial-port open test only. It does not yet identify the board as an ESP32-S3, read device metadata, enter the ROM bootloader, erase flash, or upload firmware.

## Browser and host prerequisites

- Use desktop Chrome or Microsoft Edge with Web Serial support.
- Open the portal over HTTPS (GitHub Pages qualifies) or localhost. Web Serial is restricted to secure contexts.
- Use a USB cable that carries data, not charge only.
- Confirm the board appears as a serial device in the host operating system.
- Close Arduino IDE, PlatformIO, serial monitors, esptool, or other applications that may hold the port open.
- Select the correct port in the browser's permission picker. The browser cannot choose it silently.

## ESP32-S3 troubleshooting

1. Connect the board directly to the computer with a known-good data cable; avoid hubs during initial diagnosis.
2. Check the operating system's serial-device list before opening Kairo.
   - Linux: `ls -l /dev/ttyACM* /dev/ttyUSB* 2>/dev/null` and `sudo dmesg --follow` while reconnecting.
   - Windows: Device Manager → Ports (COM & LPT).
   - macOS: `ls -l /dev/cu.*`.
3. If no serial device appears, investigate cable, USB connector, board power, host USB driver, or the board's USB mode before changing portal code.
4. If the device appears in the OS but not in Kairo, check browser support, HTTPS, browser permission state, and whether another process owns the port.
5. If normal firmware does not expose a serial interface, use the board's documented BOOT/RESET procedure to enter its ROM download mode, then reopen the browser picker. Do not assume a pin sequence without the board's hardware documentation.

## Important distinction

ESP32-S3 boards may expose native USB CDC/JTAG or a USB-to-UART bridge, depending on board design and firmware configuration. The portal currently accepts a user-selected serial port without filtering by VID/PID, because board-specific USB identifiers and interface configuration have not yet been confirmed.

A successful port open proves that the browser obtained a serial handle. It does not prove the selected device is the intended ESP32-S3 or that a firmware protocol is available.

## Next implementation steps

- Verify the flow against the physical Cheeko Gotchi / ESP32-S3 and record its actual USB VID/PID and interface behavior.
- Add a read-only serial console and a documented handshake only after the firmware's serial protocol is known.
- Define a safe, signed firmware flashing workflow, including image compatibility checks, progress, cancellation limits, and recovery.
- Keep BLE device management and USB bootloader flashing as distinct capabilities.

## Current repository references

- Portal: `portal/src/App.svelte`
- Device protocol draft: `docs/device-protocol.md`
- Architecture: `docs/architecture.md`
