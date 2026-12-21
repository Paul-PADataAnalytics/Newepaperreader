# Chapter 4: E-Reader Application

> **App Version**: v3.0.0  
> **Firmware Version**: v3.0.0  
> **Last Verified**: 2026-07-26  

---

## Overview
The **E-Reader App** is the core reading application. It maintains a persisted index of `/sd/books`, manages reading progress, and renders clean anti-aliased text via a custom typography engine.

---

## Screen 1: Library View

Upon launching, the app displays the **Library View** listing all scanned books alongside reading completion percentages and sorting controls.

![E-Reader Library Screen](images/ereader-library.png)

### Library Features
1. **Persistent Library Index**: The recursive scan result is kept across reboots, so entering the library is normally immediate even for nested directories (e.g. `/books/classic`, `/books/scifi`). Tap **Scan** in the header only when files were changed outside the companion app. Books uploaded or deleted by the companion app update the saved index in place. The first launch, a manual scan, or a flagged external change shows progress while scanning.
2. **Library Sorting Controls**:
   - **Sort: Author**: Sorts books alphabetically by author name.
   - **Sort: Genre**: Groups books by sub-directory folder / genre.
   - **Sort: Prog %**: Sorts books by completion percentage.
3. **List Navigation**: Tap `^` (Up) or `V` (Down) on the left sidebar to scroll through library pages.
4. **Top Bar Status**: Displays current time, battery percentage, remaining SD storage space, and the refined top-right **Settings Gear Icon**.

---

## Screen 2: Reading View

Tapping any book in the library opens the **Reading View**:

![E-Reader Reading Screen](images/ereader-reading.png)

### Reading Features & Controls
1. **Typography Engine**: Renders crisp, anti-aliased text using `/sd/data/Roboto-Regular.ttf` with customizable font size ($16\text{pt} - 34\text{pt}$), line height, and margin padding.
2. **Pagination Controls**:
   - **Next Page**: Tap anywhere right of the left third of the page.
   - **Previous Page**: Tap the **left third** of the page.
3. **Reading Progress Persistence**: The exact reading position is saved automatically to a per-book bookmark file (`<book>.bmk`) alongside the book on SD card every time you turn a page. For EPUB books (which are split into many chapter sub-files), the chapter index is saved along with the in-chapter offset, so resuming always reopens the correct chapter - not just the correct byte offset within whichever chapter happens to load first. The library view's completion percentage is derived from this: text/RTF/Markdown books use `offset / file size`; EPUB books use `chapter index / chapter count` (chapter-level granularity).

---

## Lock Mode (Deep Sleep) & Reading State Restoration

Tapping the **Sleep** tile on the home screen (or **Settings > Power > Sleep now**) locks the device:

- The active app (and, if you're reading a book, the exact book path, chapter, and page position) is saved to `/sd/data/system_state.txt`.
- The display shows a "Locked" screen, then the ESP32-S3 enters **true deep sleep** with only the **BOOT button** (`GPIO 0`) armed as a wake source - touch input does **not** wake the device while locked, and no other GPIO can wake it. (The side button, `GPIO 21`, is broken on this unit and is not used.)
- Pressing the BOOT button fully resets the chip (deep sleep has no return path - the whole board reboots). After the short reboot delay, the firmware detects the deep-sleep wake cause and automatically relaunches the same app; if you were reading, it jumps straight back into the exact book, chapter, and page you left, bypassing the library view entirely.

**Auto-sleep**: after the time set in Settings > Power (5 minutes by default) without a touch, the device locks the same way - including while a page is open, so a book left open no longer drains the battery. Waking returns you to the same page. See Chapter 9.

**Fast page turns**: page turns erase the old page with a few white pulses and draw the new one (~0.8 s, no black flash). Every 6th turn (Settings > Display > Full page refresh) does a full clean refresh to remove the faint ghosting this leaves. The running header shows the book title and the time.

**Reading menu**: tap the top of a page to show the header (back to the library) and a panel with text size (A- / A+), the current chapter with **Previous** / **Contents** / **Next** chapter buttons, and your position in the book. Tap the page to hide it. Tap the left third of the page for the previous page and anywhere else for the next.

---

## Contents & Chapter Navigation

The running footer names the chapter you are reading. To jump somewhere else, tap **Contents** at the top right of any page (or in the reading menu):

- **EPUB books** list their real table of contents - the EPUB 3 navigation document, or the EPUB 2 `toc.ncx` if there is none. Sub-chapters are indented. Entries that point into the middle of a file (e.g. Project Gutenberg books with several chapters per file) open at that heading. A book without any table of contents lists its sections by their first heading (or "Chapter N").
- **Markdown books** list their `#` headings (and `===` / `---` underlined headings); **TXT and RTF books** list lines such as "Chapter 7", "CHAPTER IV", "Chapter" + "ONE" on the next line, "Part Two" or "Prologue". The file is scanned the first time you open Contents or use Previous/Next (a "Finding chapters..." note shows while it does).
- **TXT, Markdown and RTF books** also get a **Go to position** control above the list: tap the bar or use -10 / -1 / +1 / +10, then **Go** to jump to that percentage of the book.

The chapter you are in is highlighted ("Reading now") and the list opens on its page; use **Prev** / **Next** at the bottom to page through, each row shows roughly where the chapter starts (%). Tap a chapter to jump to its start - the page is redrawn with a full clean refresh and the position is saved straight away, so resuming, the home screen's "continue reading" and the library's completion % all follow the jump. The back arrow returns to the page you were reading without moving.

In the reading menu, **Next** jumps to the next chapter; **Previous** first returns to the start of the current chapter, and from there to the one before it.

> Non-reading apps (e.g. eBookmark, File Browser) only resume to their default view after waking, not a specific sub-screen - only the E-Reader app restores an exact in-book position.
