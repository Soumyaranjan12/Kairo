# Windows flashing and serial debugging

Use this path for hardware bring-up instead of the browser portal. It uses Espressif's native esptool and a serial terminal, so boot logs remain visible and failures can be diagnosed.

## Requirements

- Windows 10/11, Chrome/Edge not required.
- Python 3 installed and available as `py`.
- Watch USB data cable connected.
- Install the tools once:

```powershell
py -m pip install --upgrade esptool pyserial
```

## Get the exact firmware bundle

1. Open the repository Actions page: https://github.com/Soumyaranjan12/Kairo/actions
2. Open the latest successful **Build Kairo firmware** run for the commit you intend to test.
3. Under Artifacts, download **kairo-esp32s3-firmware**.
4. Extract the ZIP to a folder, for example `$HOME\Downloads\kairo-firmware`.
5. Confirm the folder contains `flasher_args.json`, `SHA256SUMS.txt`, and all listed `.bin` files.

Do not use the separate portal Pages artifact. Use the firmware build artifact so the images and manifest come from the same CI run.

## Flash

Close any serial monitor first; only one program can own COM7 at a time. Find the current COM port in Windows Device Manager (it may not remain COM7).

You do not need to clone the repository. Download the script directly from GitHub and run it:

```powershell
$script = "$HOME\Downloads\flash-kairo.ps1"
Invoke-WebRequest "https://raw.githubusercontent.com/Soumyaranjan12/Kairo/main/firmware/tools/flash-kairo.ps1" -OutFile $script
powershell -ExecutionPolicy Bypass -File $script -Port COM7 -BundleDir "$HOME\Downloads\kairo-firmware"
```

The script:
- Checks every image against SHA-256SUMS.txt.
- Reads offsets and flash settings from the bundle's own manifest.
- Shows the exact images and asks you to type `FLASH`.
- Uses esptool write-flash only. It does not issue `erase-flash` or erase the entire chip.
- Stops if an image is missing or a checksum does not match.

## Capture boot logs

After flashing, run:

```powershell
py -m serial.tools.miniterm COM7 115200
```

Then press the watch's RESET/restart control if available, or reconnect USB to capture the next boot. Keep the terminal open for at least 30 seconds. Copy the complete output from the first boot line through the final status/error and send it for diagnosis.

Exit the monitor with **Ctrl+]**. The serial monitor and esptool cannot use the same COM port simultaneously.

## Safety

- Do not run `erase-flash`.
- Do not select a random artifact or mix binaries from different runs.
- Use only the exact CI artifact associated with the reviewed commit.
- A successful flash is not proof that display, touch, power and repeated cold boots are correct.
