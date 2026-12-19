# Kairo device-management protocol

Status: protocol v1 discovery and safe diagnostic commands implemented. App lifecycle, privileged control and update operations remain reserved until their authorization and recovery behavior are implemented.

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

Initial safe opcodes: `0x01 PING`, `0x02 GET_DEVICE_INFO`, `0x03 GET_STATUS`. These have no payload. Responses set the opcode high bit and carry UTF-8 JSON. Unknown opcodes and malformed frames are rejected. The response characteristic must be subscribed before sending commands.

## Security

- NimBLE peripheral role, bonding and LE Secure Connections are enabled.
- Information, status and command characteristics require an encrypted connection.
- The current no-input/no-output pairing mode does not provide MITM protection. It is suitable only for bring-up; production pairing needs an authenticated out-of-band or user-confirmed method.
- No destructive command, app installation or firmware update is exposed.

## Reserved capabilities

App inventory/lifecycle, firmware update state, signed OTA, recovery, ANCS and diagnostics beyond the safe read-only profile require separate versioned operations, explicit authorization, replay protection, strict bounds and protocol conformance tests. Firmware update and app installation must remain separate privileged operations.
