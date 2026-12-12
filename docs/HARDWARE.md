# Hardware profiles

All four targets use a classic ESP32, 4 MB flash, portrait SPI display, XPT2046 resistive touch, and a microSD slot. Match the LCDWIKI model marking before considering the connector layout of a 2432S028R.

| Target | Display driver | Backlight | Touch bus |
|---|---|---:|---|
| `e32r35t` · LCDWIKI E32R35T | ST7796, 320×480 | GPIO27 | Display HSPI, CS33 |
| `e32r28t` · LCDWIKI E32R28T | ILI9341V, 240×320 | GPIO21 | Separate pins, CS33 |
| `cyd28_usbc` · 2432S028R USB-C only | ILI9341 alternate initialization, inversion on | GPIO21 | Separate pins, CS33 |
| `cyd28_dual` · 2432S028R dual USB | ST7789, BGR, inversion off | GPIO21 | Separate pins, CS33 |

The display uses SCLK14, MOSI13, MISO12, CS15, and DC2. Reset follows ESP32 EN. The SD card uses SCLK18, MOSI23, MISO19, and CS5. Backlight enable is active high.

The 3.5″ board uses TFT_eSPI's shared-bus touch calibration. The 2.8″ boards use SCLK25, MOSI32, MISO39, CS33, and IRQ36 for touch. Three calibration points map raw samples to the panel, including swapped or inverted axes. The firmware stores calibration in ESP32 NVS.

For LCDWIKI boards, the manufacturer's resistive-touch specifications list the panel controllers and pin assignments. [E32R28T specifications](https://www.lcdwiki.com/res/E32R28T/E32R28T_E32N28T_Specification_V1.0.pdf) · [E32R35T board information](https://www.lcdwiki.com/3.5inch_ESP32-32E_Display)

For the 2432S028R family, check the actual controller when the board revision is uncertain. [Board profiles](https://github.com/rzeldent/platformio-espressif32-sunton) · [Dual-USB display settings](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/tree/main/DisplayConfig/CYD2USB)
