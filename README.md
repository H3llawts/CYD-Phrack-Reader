# S8N CYD Phrack Reader

Fresh-start offline reader for the **LCDWIKI E32R35T 3.5-inch resistive-touch ESP32 board**. Hardware profile comes from the supplied E32R35T/E32N35T V1.0 specification. See [hardware pin mapping](docs/HARDWARE.md).

**Early firmware: requires on-device verification.** E32N35T (no touch), capacitive-touch CYDs, and other display controllers are not supported by this profile.

## Implemented

- Portrait issue → article browser, seven entries per screen.
- Streamed plain text from microSD with fixed-size page memory; no PSRAM requirement.
- Monospace small/large fonts; character-wrapped reading and source view with horizontal pan.
- Tabs expanded to eight-character stops; blank lines and LF/CRLF line endings retained.
- First-boot touch calibration stored in NVS.
- Last-article resume with cursor, display mode, font size, and horizontal position.
- Original sample article and automated pagination tests.
- GitHub Actions compile check and firmware component artifacts.

## Build and flash

Install PlatformIO (VS Code PlatformIO extension, or Python CLI). Open this repository as the project, connect the board by a USB data cable, then:

```sh
python -m pip install platformio==6.1.18
python -m platformio run -e e32r35t
python -m platformio run -e e32r35t -t upload
python -m platformio device monitor -b 115200
```

PlatformIO selects the port automatically; use `--upload-port COM5` or your actual serial device if needed. Upload installs the matching bootloader, partition table, boot_app0, and application at their proper offsets. The CI `firmware.bin` is an application image, **not a merged image to flash at 0x0**. Use PlatformIO upload for initial installation.

## SD card

Use a FAT32 microSD card. Copy the contents of `sdcard/` to its root, preserving this layout:

```text
/phrack/000-demo/001-welcome.txt
/phrack/001/001-introduction.txt
/phrack/001/002-article.txt
```

Only issue directories immediately under `/phrack` and lowercase `.txt` files immediately inside each issue are listed. Names beginning with `.` are skipped. Keep each name below 200 bytes and the complete article path below 240 bytes. Directory order currently follows the SD filesystem's enumeration order; numeric prefixes help identify entries but do not enforce sorting.

Add plain-text Phrack articles obtained separately; this repository does not bundle the Phrack archive. No HTML conversion or automatic archive downloader is included yet. ASCII is supported; non-ASCII/control bytes other than tab and line endings appear as `?`.

## First boot and controls

1. Insert the card and power on.
2. Tap the calibration targets with a stylus.
3. Select an issue, then an article. Subsequent boots resume the last article.
4. Use Library, Prev, Next, Font, and Mode along the bottom.
5. In SOURCE mode, the bottom `< PAN` and `PAN >` controls move horizontally by 12 columns.

Font or mode changes currently restart the article. Hold **BOOT for two seconds while the application is running** to recalibrate. Do not hold BOOT during reset unless entering the ESP32 bootloader.

Position saves after three seconds without navigation and immediately when returning to the library. Abrupt power loss before saving can lose the newest position. Only the most recent article is remembered; separate bookmarks are planned. Replacing an article with a different-size file resets its position; same-size edits are not detected. Previous-page navigation after resume may rescan from the beginning, so it can be slower on long files. SD removal during reading is not supported; reinsert and restart if needed.

## Validation

Run the host pagination tests:

```sh
g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -Iinclude tests/reader_test.cpp -o /tmp/reader-test
/tmp/reader-test
```

Tests exercise CRLF, blank lines, tabs spanning pages, saved cursor continuation, EOF, source-mode pan, and a 2 MiB article. Check the repository Actions tab for the firmware build result.

On-device gate: confirm display colors/orientation, all touch targets, SD mounting, every sample article page, source panning, and resume after a power cycle. Test missing/empty cards and missing saved files. Software tests cannot verify physical wiring, panel initialization, touch alignment, or SD signal integrity.

## Next

Hardware bring-up first; then sorted issue metadata, article titles, archive preparation, bookmarks, word wrapping, and search. No Wi-Fi setup is required for reading.
