# Kairo device-management protocol

Status: protocol v1 discovery profile implemented; control, app lifecycle and update operations remain reserved until their semantics and security checks are implemented.

## BLE service — protocol v1

- Primary service: `7d4a0001-8b2e-4a5d-9c61-6b2f4b3a0001`
- Device information characteristic: `7d4a0002-8b2e-4a5d-9c61-6b2f4b3a0001` (read, encrypted link required)
- Runtime status characteristic: `7d4a0003-8b2e-4a5d-9c61-6b2f4b3a0001` (read, encrypted link required)

The v1 discovery payloads are UTF-8 JSON. Device information includes protocol version, model, hardware revision and firmware version. Status reports firmware readiness. These values are informational; the portal must not infer that unimplemented capabilities are available.

## Security

- NimBLE peripheral role is enabled.
- Bonding and LE Secure Connections are enabled in firmware configuration.
- Information/status reads require an encrypted connection.
- This is not yet a complete authenticated management session. Production control characteristics must add explicit authorization, replay protection, request IDs, bounded payloads, and audited command handlers before write access is exposed.

## Reserved capabilities

The device-management service must eventually support:
- Identity and capability discovery.
- App inventory and lifecycle.
- Firmware update state and health.
- Structured diagnostics.
- Transfer negotiation, chunk acknowledgement, resume, integrity verification and cancellation.

Firmware update and app installation are separate privileged operations. Firmware activation must have health confirmation and rollback.

## Not yet implemented

No command/write characteristic, app package format, runtime ABI, ANCS client, OTA endpoint, release-signature scheme or flash partition map is exposed yet. Do not invent operations or report them as supported.
