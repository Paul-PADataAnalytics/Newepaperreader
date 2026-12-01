# Handover Log

## Current Status (2026-10-26) — v3.0.0
See [manual/index.md](manual/index.md); [Chapter 9](manual/09_power_and_companion.md) covers the power design and companion protocol in detail.

Highlights of the v3.0 rework (hardware-verified on the device):
- **Portrait only** (540 x 960). All screens use the UI kit in `src/ui/UIKit.h`; the home screen is `src/ui/Launcher.cpp`. Apps get the header back chevron via `Application::wantsSystemBack()` / `onBack()`. Hero Adventure was removed at the user's request.
- **Power**: `PowerManager` (`src/system/PowerManager.cpp`) owns auto-sleep (Settings > Power, default 5 min, applies while reading too), USB/"always on" keep-awake, CPU 240/80 MHz switching and the deep-sleep shutdown sequence. `DisplayHAL` now switches the EPD rails per refresh and puts the GT911 to sleep (INT latched low with `gpio_hold_en`) before deep sleep. The user explicitly asked for this work, which is why the previously "locked" `DisplayHAL` files were changed.
- **Settings** persist in `/data/settings.json` (`SystemSettings`).
- **Companion protocol v2** (`src/comm/AppComm.cpp`, `android_app/lib/services/ble_service.dart`): request ids, paged answers (Android caps attribute reads at 512 bytes), streamed binary uploads with back-pressure. All BLE messages are handled centrally in `AppComm::poll()` from `loop()`; apps must not consume them.
- **GPIO 0 is never used by application code** - it is the EPD driver's CFG_STR line.

## v3.1.0 (2026-11-05) - Todos, Calendar, keyboard
See [Chapter 11](manual/11_todo_and_calendar.md). Verified on the device and on a real phone (NootTask + Google):
- `TodoApp` / `CalendarApp` read `/data/todos.jsonl` / `/data/calendar.jsonl` through `src/sync/SyncStore` (PSRAM buffer, per-line index). Note edits go to `/data/todo_edits.jsonl` and are pushed by the phone (`READ_FILE` / `TODO_EDITS_DONE`).
- `src/ui/SoftKeyboard` + `src/ui/TextEditor`: typing uses `DisplayHAL::updateScreenDirect()` (~50-70 ms), batched via `Application::wantsQueuedTaps()` / `onInputBatchEnd()`. `main.cpp` now timestamps touch events, queues 32 and delivers every queued tap to text-entry apps.
- `Application::drawSleepScreen()` / `sleepScreenRefreshSec()`: the calendar's agenda sleep screen, redrawn on a timer wake after midnight (`s_sleepRefreshArmed`, `SLEEPR n` to test).
- Companion: `android_app/lib/services/{sync_service,noot_task_service,google_service}.dart`; sync runs on every BLE connect. Google needs an Android OAuth client (see `android_app/README.md`).

## Twelve more games (2026-11-30)
See [Chapter 10](manual/10_games.md). **Simulator-verified only; not yet run on the device.** The ESP32 build succeeds (flash 37% -> 40%).
- New games: Channel Balloon 1785, Summit 1924, Ten Harvests, Eagle 1969, Hansa 1392, The Labyrinth, Dig 1922, Reversi 1883, Peg Solitaire 1697, Fifteen 1880, Riverboat 1857, Yacht 1938. The Games list is now paged.
- They share `GameShell` (`include/GameShell.h`: title, help, buttons, saved game via `GameArchive`); rules are in `src/apps/GameModels.cpp` and checked/balanced by `tools/test_game_models.cpp` (host build, about ten seconds).
- To check on hardware: e-ink ghosting on the board games (they redraw with fast partial updates after a full refresh on entry), and the thinking time of Reversi's hardest level (estimated at about a second).

## Fifteen more games (2026-12-01)
See [Chapter 10](manual/10_games.md). **Simulator-verified only; not yet run on the device.** There are now thirty-four games, five pages of the list.
- New games: Wagon West 1848, Odyssey 1970, South Sea 1720, Ginger Beer 1851, Lifeline 1808, Great Fire 1666, Wireless 1912, Rutherford 1911, Cipher 1586, Mosaic 79, Lamplighter 1807, The Captain's Mistress, MENACE 1961, Nine Holes, Shut the Box.
- Same `GameShell` frame. Their rules are in `src/apps/GameRules.cpp` (`include/GameRules.h`), checked and balanced by `tools/test_game_rules.cpp`.
- To check on hardware, besides the points above: the thinking time of The Captain's Mistress at its hardest level (six plies; 12 ms on a desktop), whether the small figures are legible (the cipher letters in Cipher 1586, the tallies of a ten-by-ten Mosaic, the bead counts in MENACE), and the size of MENACE's save (one line per matchbox, up to about 300 lines, rewritten after every move).

- Simulator: `pio run -e native`, run the binary with the SD root as cwd (`SDL_VIDEODRIVER=dummy` for headless), drive it with `tools/sim_client.py` (taps, screenshots, protocol).
- Device: `tools/device_console.py` (`STATUS`, taps, screenshots, `SLEEPT n` timed sleep/wake). Opening the port with pyserial's default DTR/RTS does not reset the board; clearing DTR/RTS does.
- BLE: `tools/ble_protocol_test.py --upload FILE` (needs `bleak`).

## Next Steps
- Not yet measured with a meter: actual deep-sleep current (expected ~0.4 mA per LilyGo).
- EPUB titles/authors come from file names; parsing OPF metadata would improve the library (also on the user's v3 wishlist, `Version3.0.md`).
- The web demo in `docs/` predates v3.0 and should be rebuilt with `tools/build_web.sh`.
