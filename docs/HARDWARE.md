# Initial board: LCDWIKI E32R35T

Source: user-supplied **E32R35T_E32N35T_Specification_V1.0.pdf**, LCDWIKI / QDtech, August 15 2024. Controller details: pages 3, 5-6. Pin allocation: pages 9-10 (visually checked).

The initial firmware assumes **E32R35T resistive touch**. E32N35T has no touchscreen and cannot use this touchscreen UI. This configuration is not a universal 3.5-inch CYD profile.

- ESP32-WROOM-32E, 4 MB flash, no PSRAM required.
- 320 x 480 ST7796U display; TFT_eSPI ST7796 driver.
- XPT2046 resistive touch, sharing the display's SPI bus.

| Signal | GPIO |
|---|---:|
| Display CS | 15 |
| Display DC | 2 |
| Display/touch SCK | 14 |
| Display/touch MOSI | 13 |
| Display/touch MISO | 12 |
| Backlight, active high | 27 |
| Display reset | Shared EN; configured as -1 |
| Touch CS | 33 |
| Touch IRQ | 36 (unused; polling) |
| SD CS | 5 |
| SD SCK | 18 |
| SD MOSI | 23 |
| SD MISO | 19 |
| External SPI CS | 21 (held high) |
| Amplifier enable | 4 (held high to disable) |
| BOOT | 0 |

Display/touch use HSPI; SD uses VSPI. Start with a conservative 27 MHz display clock and 10 MHz SD clock. RGB LEDs are held off. Battery percentage is deliberately not implemented: the PDF identifies GPIO34 but does not establish the resistor-divider ratio needed for a reliable reading.

The TFT_eSPI shared-SPI XPT2046 calibration API is used directly. Library source: https://github.com/Bodmer/TFT_eSPI and its examples/Generic/Touch_calibrate example. Dependencies are pinned in platformio.ini.
