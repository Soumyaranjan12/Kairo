# Kairo device-management protocol

Status: protocol v1 discovery, encrypted diagnostics, local Lua app inventory and launch are implemented in firmware. The browser portal now has a Web Bluetooth client for these operations. Physical interoperability testing is pending.

## BLE service — protocol v1

- Primary service: `7d4a0001-8b2e-4a5d-9c61-6b2f4b3a0001`
- Device information: `7d4a0002-8b2e-4a5d-9c61-6b2f4b3a0001` (encrypted read)
- Runtime status: `7d4a0003-8b2e-4a5d-9c61-6b2f4b3a0001` (encrypted read)
- Command: `7d4a0004-8b2e-4a5d-9c61-6b2f4b3a0001` (encrypted write)
- Response: `7d4a0005-8b2e-4a5d-9c61-6b2f4b3a0001` (notification)

### Frame

All command frames are little-endian and bounded:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 1 | Protocol version (1) |
| 1 | 1 | Opcode |
| 2 | 2 | Request ID |
| 4 | 2 | Payload length |
| 6 | N | Payload |

Initial opcodes:

- `0x01 PING` — no payload.
- `0x02 GET_DEVICE_INFO` — no payload.
- `0x03 GET_STATUS` — no payload.
- `0x04 LIST_APPS` — no payload; returns JSON with app IDs installed in the SPIFFS app volume.
- `0x05 RUN_APP` — payload is a 1–32 byte ASCII app ID containing only letters, digits, underscore or hyphen. Runs `/apps/{id}/main.lua` asynchronously. Only one app script may run at a time.
- `0x06 SET_WIFI` — payload: SSID length (1 byte), password length (1 byte), SSID bytes, password bytes. Requires the physical BOOT button to be held during the request; credentials are stored in NVS and Wi-Fi STA connection begins asynchronously.
- `0x07 GET_NETWORK_STATUS` — no payload; returns Wi-Fi connection state and IP address when connected.

Responses set the opcode high bit and carry UTF-8 JSON. Subscribe to the response characteristic before sending commands. The browser portal does this automatically. Malformed frames and unknown opcodes are rejected.

## Browser portal

- Uses Web Bluetooth in supported Chromium browsers over HTTPS.
- Requests only devices advertising a name beginning with `Kairo` and explicitly requests the Kairo service.
- Reads encrypted device identity and status, subscribes to command responses, lists installed apps and can request an app launch.
- USB serial selection and browser flashing are separate from the BLE management connection.
- Web Bluetooth support and pairing UX vary by browser and operating system; physical interoperability testing is still required.

## Lua app runtime

- Lua 5.5 scripts run from the SPIFFS app volume.
- Script memory is capped at 256 KiB, source length at 32 KiB and execution at 200,000 VM instructions.
- The sandbox exposes base/table/string/math/utf8 libraries. It does not expose filesystem, process, package loader or debug libraries.
- The `kairo` API exposes `log`, `read_accel`, `play_tone`, `notify`, `set_status` and `network_status`.
- CI builds the SPIFFS image from `firmware/apps/` and publishes it alongside firmware binaries.
- The current runtime supports listing and launching preinstalled apps. It does not yet support downloading/installing/updating app packages or cryptographic app signatures.

## Security

- NimBLE peripheral role, bonding and LE Secure Connections are enabled.
- Device information, status and command characteristics require an encrypted connection.
- Current no-input/no-output pairing does not provide MITM protection. Production pairing needs authenticated out-of-band or user-confirmed pairing.
- Wi-Fi credentials are stored in NVS; encrypted NVS is not enabled in the current development build.
- No destructive device command or firmware update command is exposed.

## Apple notifications (ANCS)

ANCS is **not end-to-end implemented**. The current source contains UUIDs and GATT discovery/notification parsing scaffolding, but the firmware currently operates as a BLE peripheral. A working ANCS consumer needs a central-role lifecycle to connect to the iPhone and subscribe to its ANCS service. iPhone pairing, permissions and notification behavior have not been validated.

## Reserved capabilities

Dynamic app installation, app signature verification, secure OTA activation, recovery, ANCS actions and additional diagnostics require separate versioned operations, explicit authorization, replay protection and conformance tests. Firmware update and app installation remain separate privileged operations.
