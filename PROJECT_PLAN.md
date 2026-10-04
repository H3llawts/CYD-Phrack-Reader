# CYD Phrack Reader — fresh-start build

## Target

The user selected the 3.5-inch board and supplied the LCDWIKI E32R35T/E32N35T V1.0 specification. Initial firmware targets its E32R35T resistive-touch variant: ST7796, XPT2046, ESP32-WROOM-32E, 4 MB flash. See docs/HARDWARE.md. The non-touch E32N35T requires a different input design.

## First milestone: implemented, awaiting hardware verification

Boot → browse issues → browse articles → read → restart and resume.

The source now implements SD browsing, fixed-memory streaming text, character wrapping, source view with horizontal pan, two font sizes, touch calibration, and saved last-article position. Includes original sample text, host pagination tests, and pinned PlatformIO/CI build configuration.

No Phrack archive is bundled. File and folder names supply menu labels initially. README documents current limitations and installation.

## Physical acceptance gate

- Confirm screen initialization, orientation, colors, and all touch targets.
- Cold boot from FAT32 microSD and browse multiple issues/articles.
- Read the sample article in both sizes and modes, including ASCII art and tab alignment.
- Read a file larger than available RAM without reset.
- Power cycle after the save delay and verify resume.
- Recover from missing card, empty archive, and missing saved article.

Host tests cover pagination edge cases; compilation and tests do not constitute a hardware pass.

## Follow-on milestones

1. Archive preparation and sorted issue/article metadata.
2. Bookmarks, word-aware wrapping, and preserving position across font/mode changes.
3. Brightness and orientation controls.
4. Title search, then evaluate full-text indexing.
5. Additional CYD profiles after each board is identified.
