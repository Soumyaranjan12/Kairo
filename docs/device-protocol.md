# Cgotchi device management protocol

Status: draft — protocol identifiers and payloads are not yet assigned.

## Required capabilities

The device should expose a versioned management service supporting:
- Device identity: model, hardware revision, serial identifier (non-secret), firmware version, bootloader version.
- Capability discovery: supported transports, app API level, storage limits, display/input features.
- App inventory: installed app IDs, versions, states and storage usage.
- App lifecycle: begin transfer, chunk transfer, resume/status, verify, install, launch, stop, uninstall.
- Firmware lifecycle: query update capability and current slot; begin authenticated update; transfer; verify; activate; report health; rollback.
- Diagnostics: structured error codes and bounded logs.

## Protocol requirements

- Every request/response carries a protocol version and request ID.
- Transfers are chunked, acknowledged, resumable and integrity checked.
- Device validates all lengths, offsets, package metadata and target compatibility.
- Firmware update and app installation are separate operations with separate authorization.
- Device reports progress and a final success/failure state; browser UI must not infer success from transfer completion alone.
- BLE control traffic must be authenticated after pairing. Wi-Fi OTA must use authenticated encrypted transport.
- Define explicit timeout, cancellation, reconnect and recovery behavior.

## Not yet specified

Do not implement against guessed UUIDs, characteristic layouts, opcodes or binary formats. Assign these only after the firmware implementation and protocol tests are agreed.
