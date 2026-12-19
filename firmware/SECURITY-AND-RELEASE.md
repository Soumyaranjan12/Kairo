# Kairo firmware security and release gates

## OTA design

- Two OTA application slots are reserved in the conservative 8 MiB partition map. The same map fits a 16 MiB part but intentionally leaves the upper half unused until the physical flash capacity is verified.
- The OTA installer accepts only Kairo GitHub Release asset URLs and uses ESP-IDF HTTPS OTA with the certificate bundle.
- The installer is compile-time gated behind hardware Secure Boot. In a non-secure build it returns `ESP_ERR_NOT_SUPPORTED`; no OTA command is exposed over BLE.
- Production OTA images must be signed with the Kairo Secure Boot V2 signing key. The bootloader must verify signatures before booting a candidate image, and rollback must be enabled.

## Provisioning is deliberately not automated

Secure Boot and flash-encryption provisioning burn eFuses and can permanently restrict debugging and recovery. Do not enable either feature from a normal firmware build or CI job. Before production provisioning:

1. Verify the exact flash size and partition table on the physical unit.
2. Generate the signing key on a controlled offline system; never commit it or put it in ordinary CI logs.
3. Extract and embed the public verification key in the bootloader build.
4. Create and test signed bootloader, partition table and application images on a sacrificial board.
5. Confirm recovery, rollback, serial flashing policy, JTAG policy and key backup procedures.
6. Only then provision Secure Boot V2 on production hardware.

The repository does not contain a signing key and the current development build does not enable Secure Boot. Therefore OTA is intentionally unavailable until that release ceremony is completed.

## Current development-build security limitations

- BLE uses LE Secure Connections for link encryption, but the current no-input/no-output pairing configuration sets `sm_mitm=0`; it does **not** provide man-in-the-middle (MITM) protection. Do not treat pairing as production authentication.
- Wi-Fi credentials are stored in NVS without encrypted-NVS or flash-encryption protection in this development build.
- Production pairing must use an authenticated user-verifiable mechanism appropriate to the hardware UX, and credentials must be protected by the finalized flash-encryption/encrypted-NVS provisioning design before release.

## Persistent data and recovery

- Firmware boot never automatically erases the NVS partition. If NVS initialization reports no free pages or an incompatible version, startup stops and logs the failure rather than silently destroying saved Wi-Fi credentials or device state.
- NVS recovery is a deliberate service action. Back up any recoverable device data first, then use a documented recovery image/procedure on a test unit before applying it to a user's device.
- The current BLE management implementation maintains single-client protocol state; NimBLE is configured for one concurrent connection. Do not increase the connection limit until per-connection notification, pairing and pending-request state is implemented and tested.

## Partition map

The current map reserves NVS, OTA metadata, two 3 MiB app slots, SPIFFS storage and a small coredump area in the first 8 MiB. This is a conservative baseline, not a final storage allocation. Validate it against the actual device and the final app/runtime size before flashing.
