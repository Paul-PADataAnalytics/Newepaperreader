# LilyGo EPD47 E-Reader System v3.0 - User & Developer Manual

Welcome to the official 8-chapter reference manual for the **LilyGo EPD47 E-Reader System v3.0** firmware running on the LilyGo T5-ePaper-S3.

> **Firmware Version**: v3.0.0  
> **Last Verified**: 2026-07-26  

---

## Manual Table of Contents

### Hardware & System Setup
- **[Chapter 1: Hardware Specifications & Architecture](01_hardware_overview.md)** (v3.0.0)  
  *ESP32-S3-WROOM-1, ED047TC1 960x540 E-Paper, Goodix GT911 touch, MicroSD SPI, pinouts, hardware porting notes, and critical power rail precautions.*
- **[Chapter 2: Device Flashing, Native Linux Build, Simulator & SD Card Setup](02_getting_started_and_tools.md)** (v3.0.0)  
  *Flashing commands (`pio run -e t5-47-s3 -t upload`), native Linux build parameters (`--window`, `--sd-root`), simulator daemon CLI (`simctl`), and SD card locations.*

---

### Application User Guides

- **[Chapter 3: Launcher Home Screen](03_launcher_app.md)** (App Version: v3.0.0)  
  *Top status bar (time, battery %, RAM), 3x2 grid layout, and custom 4-bit 16-level grayscale card icons.*
- **[Chapter 4: E-Reader Application](04_ereader_app.md)** (App Version: v3.0.0)  
  *Deep directory scanning, progress meter, library sorting (Author, Genre, Prog %), typography engine, and BOOT-button-wake deep-sleep lock mode with exact book/chapter/page resume.*
- **[Chapter 5: eBookmark Companion App](05_ebookmark_app.md)** (App Version: v3.0.0)  
  *Reading tracking analytics, Bluetooth Low Energy (BLE) sync server (`LilyGo-eReader-BLE`), and wireless EPUB book transfers.*
- **[Chapter 6: File Browser Application](06_file_browser_app.md)** (App Version: v3.0.0)  
  *Folder navigation, File Options action modal (Move, Copy, Delete, Cancel), and safety confirmation modals.*
- **[Chapter 7: Image Viewer Application](07_image_viewer_app.md)** (App Version: v3.0.0)  
  *JPEG pictures fitted to the portrait screen, adjustable brightening, dithering, rotate and prev/next.*
- **[Chapter 8: Calculator & Settings Applications](08_calculator_and_settings.md)** (App Version: v3.0.0)  
  *Standard arithmetic math calculator and system-wide settings preferences.*
- **[Chapter 9: Power, Sleep & the Companion Protocol](09_power_and_companion.md)** (v3.0.0)  
  Auto-sleep and deep-sleep power design, BLE companion protocol v2, developer tools.
- **[Browser simulator & GitHub Pages](web_simulator.md)**  
  Run the firmware in a web browser, and publish it with GitHub Pages.
- **[Chapter 10: Games](10_games.md)** (v3.0.0)  
  Thirty-four short games: story and strategy (Tea Race, The Keeper, Channel Balloon, Summit, Hansa, Wagon West, Odyssey, South Sea, Great Fire and more), deduction and puzzles (Codebreaker, The Labyrinth, Dig, Rutherford, Cipher, Mosaic, Crevasse) and boards, cards and dice (Reversi, The Captain's Mistress, MENACE, Nine Holes, Shut the Box and more).
- **[Chapter 11: Todos, Calendar & the On-Screen Keyboard](11_todo_and_calendar.md)** (v3.1.0)  
  NootTask and Google Tasks todos (with note editing), read-only Google Calendar with an agenda sleep screen, the fast on-screen keyboard, and the sync protocol.
