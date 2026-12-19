# Cheeko Gotchi v1.2 — board reference

Status: source-reconciled board definition; physical validation on the Kairo firmware build is still required.

This document records the v1.2 hardware facts available from the existing hardware-test implementation and its board guide. Those files are technical references only. Kairo firmware remains independently maintained in this repository.

## Hardware identity

| Block | Reference value | Notes |
|---|---|---|
| MCU | ESP32-S3R2 | Dual-core Xtensa LX7; Wi-Fi and BLE |
| PSRAM | 8 MB octal (OPI) | Hardware guide says OPI is required; enable octal PSRAM in sdkconfig |
| Flash | W25Q128 / reported 16 MB in hardware-test README | A separate guide reports some units enumerating as 8 MB. Read the actual chip with esptool before selecting a partition table or flash-size setting. |
| Display | JD9853 SPI LCD, 240 × 296, RGB565 | Hardware-test project includes a working JD9853 panel driver and initialization table. A separate guide calls it ST7789-class; prefer the concrete JD9853 implementation for this revision. |
| Touch | CST810 capacitive touch | I²C address 0x15; IRQ GPIO 1 |
| Speaker | ES8311 DAC + NS4150B amplifier | ES8311 at 0x18; amplifier enable GPIO 4 |
| Microphones | ES7210 ADC | I²C address 0x40; capture uses ES7210, not ES8311 |
| Motion | LIS2DH12 accelerometer | I²C address 0x19; WHO_AM_I expected 0x33 |
| USB | ESP32-S3 native USB-Serial/JTAG | No external USB-UART bridge is documented |
| Power | HM4057 charger / ME6217 LDO | Power-off latch GPIO 2; charge detect GPIO 37 |

## GPIO map

| Function | GPIO | Electrical / usage notes |
|---|---:|---|
| LCD DC | 8 | SPI data/command |
| LCD SCLK | 9 | SPI clock |
| LCD MOSI | 10 | SPI data; no MISO is documented |
| LCD CS | 14 | SPI chip select |
| LCD reset | 17 | Panel reset |
| LCD backlight | 13 | Active high |
| I²C SCL | 11 | Shared peripheral bus |
| I²C SDA | 12 | Shared peripheral bus |
| Touch IRQ | 1 | Optional; polling is used by reference test |
| I²S MCLK | 5 | Shared codec clock |
| I²S DOUT | 6 | ESP32 to ES8311 playback |
| I²S DIN | 7 | ES7210 to ESP32 capture |
| I²S BCLK | 15 | Bit clock |
| I²S LRCK / WS | 16 | Word select |
| Speaker amp enable | 4 | Active high; reference warns to gate amp to avoid idle buzz |
| Boot button | 0 | Active low |
| Power-off latch | 2 | Keep low during normal operation; high cuts battery power |
| Power key | 3 | Active high with external pulldown; do not enable internal pull-up |
| Charge detect | 37 | Input |
| Volume down | 39 | Active low |
| Volume up | 40 | Active low |

## I²C devices

| Address (7-bit) | Device |
|---:|---|
| 0x15 | CST810 touch |
| 0x18 | ES8311 speaker DAC |
| 0x19 | LIS2DH12 accelerometer |
| 0x40 | ES7210 microphone ADC |

Reference hardware-test bus speed: 400 kHz. The bus is shared by touch, both audio codecs, and the accelerometer.

## Display bring-up constraints

- Controller: JD9853, not a generic ST7789 driver.
- Physical panel address space: 240 × 296; Kairo UI orientation: 296 × 240 landscape (MADCTL axis swap enabled).
- Pixel format: RGB565; the working hardware-test init table writes COLMOD 0x05.
- The hardware-test panel configuration uses BGR endianness; its README records MADCTL 0x08 (BGR, no mirroring).
- The separate board guide describes a different low-level init path and reports MADCTL 0x40. Do not combine those settings. Kairo should use the JD9853 component configuration as a coherent set, then verify color bars and asymmetric text on the physical panel.
- Kairo's product UI is landscape (296 × 240). The panel's native address space remains 240 × 296; enable MADCTL axis swap through the LVGL port and validate all four edges, color bars, and touch calibration on the physical unit. The upstream reference reports possible edge artifacts, so hardware acceptance is still required.

## Touch constraints

- CST810 reads five bytes starting at register 0x02.
- A nonzero low nibble in the first byte indicates a touch.
- Raw coordinates are not screen coordinates and the touch sensor is rotated relative to the display.
- Do not hard-code the reference unit's approximate transform. Implement a three-point calibration flow with at least one off-diagonal point, persist calibration, and clamp to the active landscape UI bounds (296 × 240).

## Audio constraints

- ES8311 is output-only on this PCB; its ADC inputs are not connected.
- ES7210 is the microphone capture path.
- Both codecs share I²C and I²S; ESP32-S3 is I²S master.
- Reference I²S pins: MCLK 5, DOUT 6, DIN 7, BCLK 15, LRCK 16.
- Reference test uses 16 kHz stereo frames. Do not adopt the separate board catalog's 24 kHz value without a hardware test; that catalog is capability metadata, not the hardware bring-up implementation.
- Gate the speaker amplifier (GPIO 4) appropriately; do not leave an audible idle condition.

## Power and USB safety

- Configure GPIO 2 low early; driving it high can cut battery power.
- GPIO 3 is active-high with external pulldown.
- USB is native USB-Serial/JTAG. Configure the ESP-IDF console accordingly.
- A host-side serial port opening is not proof of board identity or a working firmware protocol.

## Known source discrepancies / validation gates

1. Flash capacity: hardware-test README says 16 MB; the board guide says some units enumerate as 8 MB despite W25Q128 marking. Verify the actual unit with `esptool flash-id`. Do not finalize partitions or image offsets until confirmed.
2. Display naming and init: the board guide uses “ST7789-class” wording and an alternate register sequence; the working ESP-IDF hardware-test project identifies JD9853 and provides a matching driver/init table. Kairo will target JD9853 for v1.2, while validating the actual panel on hardware.
3. MADCTL: the board guide's 0x40 and hardware-test README's 0x08 describe different configuration paths. Use the JD9853 ESP-IDF path consistently; validate RGB/BGR and orientation with color bars and asymmetric text.
4. PSRAM: the board guide and hardware-test README agree on 8 MB octal OPI. Kairo enables octal PSRAM; runtime detection is still required.

## Source references

- Hardware-test README and pin map: https://github.com/ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi/blob/main/firmware/hardware_test/README.md
- ESP-IDF hardware-test implementation: https://github.com/ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi/blob/main/firmware/hardware_test/main/cheeko_self_test.c
- JD9853 panel component: https://github.com/ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi/tree/main/firmware/hardware_test/components/esp_lcd_jd9853
- Board guide: https://github.com/ALTIO-AI-PRIVATE-LIMITED/cheeko-gotchi/blob/main/SKILL.md

These references establish a source-derived starting point, not a substitute for testing the actual Cheeko Gotchi unit.
