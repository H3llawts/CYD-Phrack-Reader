# S8N Phrack Reader

Read plain-text issues of Phrack offline on an ESP32 touchscreen. Copy your issues to a microSD card, tap an article, and the reader remembers where you left off. **Read** wraps prose at word boundaries. **Source** preserves columns for ASCII art, tables, and code.

## Download for your board

Match the model on the back of the board first. Each ZIP includes a first-install BIN, an update BIN, checksums, flash instructions, and an original sample article.

| Board | Display | Download |
|---|---|---|
| LCDWIKI **E32R35T** | 3.5″ · ST7796 · 320×480 | [E32R35T ZIP](downloads/phrack-reader-e32r35t.zip) |
| LCDWIKI **E32R28T** | 2.8″ · ILI9341V · 240×320 | [E32R28T ZIP](downloads/phrack-reader-e32r28t.zip) |
| ESP32-2432S028R **USB-C only**, ILI9341 revision | 2.8″ · 240×320 | [USB-C CYD ZIP](downloads/phrack-reader-cyd28_usbc.zip) |
| ESP32-2432S028R **USB-C + micro-USB**, ST7789 revision | 2.8″ · 240×320 | [Dual-USB CYD ZIP](downloads/phrack-reader-cyd28_dual.zip) |

The 3.5″ LCDWIKI reader has been used on hardware. All three 2.8″ profiles have compiled and passed software checks. Physical display and touch verification for those profiles is pending. These builds use resistive touch. [Board wiring](docs/HARDWARE.md)

## Flash and open your first issue

1. Unzip the download. Connect the board with a USB **data** cable. In an ESP32 serial flasher, select **ESP32** and the board's serial port.
2. **First install:** write the file ending in `-full.bin` at **`0x0`**. This replaces the installed firmware and resets reader settings. **Updating this reader on the same board:** write `-app.bin` at **`0x10000`** with **Erase All off** to keep calibration and reading position.
3. Copy the ZIP's **`phrack` folder** to the root of a **FAT32 microSD** card. Insert it and reset the board.
4. Tap the calibration targets with a stylus. After the terminal boot screen, open **000-demo → 001-welcome.txt**. Later boots resume the last article.

If you use the command line, this example flashes the full image for the LCDWIKI 2.8″. Substitute your board's filename and serial port.

```sh
python -m pip install esptool==4.8.1
python -m esptool --chip esp32 --port COM5 write_flash 0x0 e32r28t-full.bin
```

## Put issues on the card

Each folder directly under `/phrack` is one issue. Put plain ASCII text files with a lowercase `.txt` extension directly inside it. The supplied demo lets you try the reader before adding articles from your own collection.

```text
/phrack/
  000-demo/001-welcome.txt
  phrack01/001-introduction.txt
  phrack01/002-article.txt
  phrack02/001-introduction.txt
  phrack10/001-introduction.txt
```

Issue numbers sort naturally across pages, so `phrack02` comes before `phrack10`. Articles within an issue appear in the card's directory order. Keep each name under 200 bytes and the full article path under 240 bytes for resume.

## Reading controls

| Tap | What happens |
|---|---|
| **Source / Read** | Switch between original columns and word-wrapped prose. In Source, the two pan controls move 12 columns at a time. |
| **Font** | Toggle text size and keep the current reading position. |
| **Prev / Next** | Turn the page. |
| **Library** | Save your place and return to the article list. |

The reader also saves after three seconds without navigation. If taps land off target, hold **BOOT** for two seconds while the reader is running to recalibrate. If the library is empty, check that the card contains `/phrack/<issue>/<article>.txt`, then retry.

## Build from source

From the repository root, use the PlatformIO target matching your download. The four targets are `e32r35t`, `e32r28t`, `cyd28_usbc`, and `cyd28_dual`.

```sh
python -m pip install platformio==6.1.18
python -m platformio run -e e32r28t
python -m platformio run -e e32r28t -t upload
```

To create the same style of install ZIP after building, run `python tools/package_firmware.py e32r28t`. The host tests cover pagination, resume, source panning, and issue order across pages.

```sh
g++ -std=c++11 -Wall -Wextra -Werror -Iinclude tests/reader_test.cpp -o /tmp/reader-test
/tmp/reader-test
```
