# Chapter 9: Power, Sleep & the Companion Protocol

> **Firmware Version**: v3.0.0  
> **Last Verified**: 2026-10-26  

---

## 1. Sleep & wake

The device has three states: **active**, **idle light sleep** (RAM and touch
wake retained), and **deep-sleep lock mode** (button wake and reboot).

- **BOOT button** (GPIO 0): the power button. Press it while awake to enter sleep, and press it while asleep to wake. Touch never wakes the device from lock mode, so it can sit in a bag. The side button (`BUTTON_1`, GPIO 21) is broken on this unit and is no longer used. GPIO 0 is shared with the display's `CFG_STR` line; it is kept as a pulled-up button input while idle and switched to output only during display refreshes. The **Sleep** tile, **Settings > Power > Sleep now**, and auto-sleep are still available as alternatives.
- **Auto-sleep** (Settings > Power): after 1, 2, **5** (default), 10 or 30 minutes without a touch, or Never. This now applies everywhere, *including* while a book page is open - in v2.x the reading view never slept, which is what drained the battery in about a day.
- **Stay awake on USB** (default on): no auto-sleep while plugged in. External power is detected two ways: a computer talking to the USB port (USB Serial/JTAG sees start-of-frame packets), or the battery sitting at charger voltage (>= 4.21 V), which also covers wall chargers. While a nearly empty battery charges from a wall charger it reads below that, so auto-sleep still applies until it is almost full.
- **Sleeping**: the firmware waits for the BOOT button to be released before drawing the lock screen, avoiding an output-to-ground conflict on the shared pin.
- **Waking**: the firmware waits (up to 3 s) for the BOOT button to be released before it starts the display driver, which drives the same pin.
- **Always on** (developer option): never auto-sleep. Sleep now still sleeps.
- **Companion app activity** (any user-initiated command: library, upload, delete, bookmark change) counts as activity, and the device never sleeps during a file transfer. Background bookmark polling does *not* keep it awake.
- **Fast Wi-Fi uploads**: the Android Device screen can store a home Wi-Fi name/password. Before a book upload, the phone authorizes a short-lived transfer over BLE; the reader joins that LAN, accepts one token-protected HTTP upload, and turns Wi-Fi off afterwards. The phone must be on the same network. If Wi-Fi fails, the app retries the transfer over Bluetooth.

Waking reboots the chip; `/data/system_state.txt` restores the open app, and the e-reader reopens the exact book, chapter and page. The home screen's *Continue reading* card comes from `/data/last_book.txt`.

### What happens before deep sleep

1. Position + breadcrumb saved, sleep screen drawn. When synced calendar data contains upcoming events, the sleep screen shows that agenda from any app. Otherwise it uses a picture from `/images/*.raw` with a "Sleeping" banner, or a book/battery card (Settings > Power > Sleep screen).
2. BLE stopped; `epd_poweroff_all()` zeroes the whole EPD config register (LilyGo's reference sequence).
3. The GT911 touch controller is commanded into sleep (INT driven low and **latched** with `gpio_hold_en` so it stays asleep). It is woken on boot by a 10 ms high pulse on INT.
4. SD card unmounted, CS driven high and latched.
5. `ext0` wake armed on GPIO 0 (the BOOT button). The panel is already powered off, so its `CFG_STR` line is free. Strapping pins are only sampled at power-on/reset, so a deep-sleep wake with BOOT held still boots the firmware normally.

LilyGo specifies ~0.4 mA for this board in deep sleep with button wake, which is months of standby on a typical LiPo; the previous firmware left the touch controller scanning and the panel config powered.

### Power while awake

- Panel high-voltage rails are switched on only for the duration of each refresh (they used to stay on all the time). The battery sense divider sits behind the same switch, so the voltage is sampled right after a refresh (or briefly powered for a reading at most every 5 minutes).
- The CPU runs at 240 MHz while drawing/reading input and drops to 160 MHz after 30 s idle. The touch task and companion queue boost it back to 240 MHz before handling work, avoiding a slow first interaction after an idle period.
- The main loop blocks on the touch queue instead of busy-spinning, and idle GT911 interrupt pulses (~100/s) are filtered in the touch task so they no longer wake the main loop.
- BLE advertises every 250-500 ms instead of the library default 20-40 ms.
- With `idleSleep: true` in `/data/settings.json` (default), the CPU enters
  explicit light sleep after 10 seconds without input. Touch or the BOOT button
  wakes it; the timer is bounded by app updates and auto-lock.
  The panel image and RAM survive, without reopening a book.
- BLE defaults off for new settings files to allow light sleep. Existing saved
  `bleEnabled` preferences are honored. Enable Bluetooth in Settings for
  companion transfers and turn it off afterwards; enabled BLE (even without a
  connected phone), active Wi-Fi, or a transfer keeps the CPU awake.
- `idleSleep: false` disables explicit light sleep for development. Always on
  and Stay awake on USB suppress **auto-lock**, not idle light sleep.
- Actual current draw, touch-wake reliability and residual panel artifacts
  must be tested on the physical board; native/browser tests cannot certify
  battery life or e-paper waveforms.

---

## 2. Companion protocol (v2)

GATT service `12345678-1234-1234-1234-123456789abc`, advertised as `EPD-Reader`:

| Characteristic | UUID suffix | Properties | Use |
| :--- | :--- | :--- | :--- |
| Command | `...9001` | write (with response) | JSON commands and binary file frames from the phone |
| Delta | `...9002` | read, notify | Device-initiated book progress (`{"t":"BOOK",...}`) |
| Response | `...9003` | read, notify | Answers to commands, matched by `rid` |

- The phone requests MTU 512; the device accepts up to 517 and asks for a 7.5-15 ms connection interval.
- Every command may carry an integer `rid`; the answer echoes it. The device notifies the answer and also leaves it readable (the app reads if the notification is missed or truncated). Answers are kept under ~460 bytes (Android caps attribute values at 512).
- List answers are **paged**: send `off` (0 first), the answer has `items`, `total`, `off` and `next` (`-1` when done).
- Commands are queued and handled on the device's main loop. When the queue is full the device delays the write response, which throttles the phone instead of dropping data.

| Command | Fields | Answer |
| :--- | :--- | :--- |
| `HELLO` | | `{t:"HELLO", proto:2, fw, batt, usb, free, features:["todos","calendar","wifi-upload"]}` |
| `WIFI_UPLOAD_START` | `ssid`, `password`, `token` | Joins the LAN and returns `{ok, ip, url}` for the short-lived HTTP uploader |
| `WIFI_UPLOAD_STOP` | | Stops Wi-Fi and leaves the reader on BLE-only |
| `TIME` | `val` (epoch s), `tz` (minutes east of UTC) | `{t:"TIME", ok}`; tz is persisted |
| `GET_LIBRARY` | `off`, `refresh` (rescan SD) | `LIBRARY` page of `{n: name, p: path, s: size}` - all books under `/books`, recursively |
| `GET_BOOKMARKS` | `off` | `BOOKMARKS` page of `{isbn, title, author, genre, page, total, ts}` |
| `BOOK` | `isbn, title, author, genre, page, total, ts` | `{t:"BOOK", ok, applied}` (last change wins) |
| `DELETE_FILE` | `path` (under `/books/`) or `name` | `{t:"DELETE_RESULT", ok, error?}` |
| `FILE_BEGIN` | `name`, `size`, `dir` (`books`, `images`, or `data` for `todos.jsonl` / `calendar.jsonl` only) | `{t:"FILE_READY", ok, error?}` |
| *file data* | binary: `0x01`, u32 LE offset, bytes | none |
| `FILE_END` | `size` | `{t:"FILE_RESULT", ok, size, path, error?}` |
| `FILE_ABORT` | | `{t:"FILE_ABORT", ok}` |
| `READ_FILE` | `path` (only `/data/todo_edits.jsonl`), `off` | `{t:"FILE_CHUNK", ok, size, off, data: base64 (<= 270 bytes), next}` |
| `TODO_EDITS_DONE` | `upTo` (edit `seq`) | `{t:"TODO_EDITS_DONE", ok, remaining}` - drops edits the phone has saved |

The todo and calendar sync (files, sequence, what runs on every connect) is described in [Chapter 11](11_todo_and_calendar.md#5-sync-protocol).

The Android **Catalogue** tab reads the local Catalogue service (default
`https://192.168.68.111`), searches its `/api/files` catalogue, and filters to
EPUB/TXT/MD/RTF. It can save a download on the phone or immediately stream the
download into the existing BLE upload flow. The server's self-signed
certificate is accepted only for the exact configured LAN host.

Uploads are written to `/<dir>/.upload.part` in 16 KB blocks and renamed into place only after the size matches, so an interrupted transfer never leaves a half-written book in the library. A transfer stalled for 30 s, or a disconnect, aborts it. Successful uploads update the persisted `/books` index without a full SD-card scan. Measured: ~15 KB/s from a laptop; Android with high connection priority is similar or faster.

With fast Wi-Fi transfers enabled, book data uses `POST /upload?name=...` to the
reader's temporary LAN address with an `X-NER-Token` header. The token is
generated by the phone for that one transfer and is never persisted on the
reader. Wi-Fi is disabled after the upload, after BLE disconnect, or after a
ten-minute inactivity limit.

The native simulator speaks the same protocol over TCP port 9876 (`EPD_SIM_PORT` to change it), each frame prefixed with a little-endian u16 length.

---

## 3. Developer tools

| Tool | Purpose |
| :--- | :--- |
| `tools/device_console.py` | Serial console: `status`, `tap X Y` (on-screen coords), `shot out.png`, `sleep`, `log N`, `seq "..." "..."` |
| `tools/sim_client.py` | Drive the simulator: `tap`, `shot`, `hello`, `library`, `upload` (optionally to `data`), `delete`, `bookmarks`, `sleep`, `edits`, `editsdone` |
| `tools/ble_protocol_test.py` | End-to-end protocol test against the real device over BLE (needs `bleak`); `--sync DIR` does a todo/calendar sync from local files |
| `tools/generate_ui_icons.py` | Regenerates `src/ui/ui_icons.h` |
| `tools/generate_sleep_images.py` | Portrait sleep pictures as `.raw` files for `/images` |

`STATUS` (and the companion `HELLO` answer) include `lastSleep`: why the device last went to sleep (button, timeout, menu, dev-command, screen-refresh), whether a USB host was seen, the battery voltage and idle time at that moment - kept in RTC memory across deep sleep.

Serial commands understood by the firmware: `STATUS`, `S` (screenshot), `TL x y` (tap at on-screen coordinates), `T x y` (raw touch-controller coordinates), `TLB x1 y1 x2 y2 ...` (several taps delivered as one batch, like fast typing), `SLEEP`, `SLEEPT n` (sleep, and also wake after *n* seconds - for testing the resume path without pressing the button), and `SLEEPR n` (sleep with an app's own sleep screen, e.g. the calendar, redrawn after *n* seconds instead of at midnight).
