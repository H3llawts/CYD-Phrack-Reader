# CYD Phrack Reader — fresh-start build

Status: planning; firmware is not implemented or hardware-tested yet.

## Goal

A standalone touchscreen Phrack reader for CYD hardware, with an archive on microSD and no network connection required for reading. This is a fresh implementation; previous reader designs are not requirements.

## Hardware gate

Confirm the exact board marking and revision before selecting display, touch, and SD drivers or assigning GPIOs. The initial choice is between the user's 2.8-inch and 3.5-inch CYDs. Screen size alone is insufficient to select a controller. A photograph of the back of the board is useful.

Keep board-specific configuration separate from archive parsing and reading logic so additional CYD variants can be added later.

## First milestone

Boot → browse issues → browse articles → read → restart and resume.

- Initialize the confirmed display, touch controller, and microSD interface.
- Show actionable errors for missing cards, missing archives, or unreadable articles.
- Read article text incrementally from SD rather than loading complete issues into RAM.
- Provide large touch targets and page navigation.
- Preserve original whitespace in a monospace source view, with horizontal navigation for wide code and ASCII art. Offer a separate wrapped reading view.
- Save the selected article and reading position using a stable file identifier and byte offset. Throttle writes; do not write on every touch sample.
- Include original sample text for development. Keep downloaded Phrack content separate from application source.

## Acceptance checks

1. Cold boot with an SD card and open a sample article without Wi-Fi.
2. Navigate between multiple issues and articles without resetting.
3. Read a file larger than available RAM with bounded memory use.
4. Confirm long lines, blank lines, tabs, CRLF/LF endings, and EOF behave predictably.
5. Reboot and resume the saved article near the same text position.
6. Handle missing SD, missing saved article, and empty archive without a crash.
7. Confirm touch alignment and readability on the actual board.

## Later milestones

- Adjustable font size, brightness, orientation, and bookmarks.
- Desktop archive preparation tool with issue/article metadata and repeatable SD export.
- Search, starting with titles and metadata; evaluate full-text indexing separately.
- S8N terminal-inspired visual design after basic reading is reliable.

## Build and release approach

Select and pin the embedded framework and libraries after hardware identification. Add a reproducible build and CI compile check, then publish board-specific firmware with explicit flash instructions. A successful compile does not count as a hardware pass.
