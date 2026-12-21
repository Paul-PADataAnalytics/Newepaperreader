#include "EReaderApp.h"
#include "DisplayHAL.h"
#include "TypographyEngine.h"
#include "ui/UIFramework.h"
#include "reader/AppStorage.h"
#include "reader/BookCover.h"
#include "reader/RichLayout.h"
#include "embedded_font.h"
#include "Launcher.h"
#include "ui/UIKit.h"
#include "SystemSettings.h"
#include "EBookmarkManager.h"
#include "AppComm.h"
#include "PowerManager.h"
#include <cstring>
#include <algorithm>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

#ifndef NATIVE_TESTING
#include <Arduino.h>
#else
#include <stdio.h>
#include <chrono>
static uint32_t millis() {
    using namespace std::chrono;
    return (uint32_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
#endif

extern uint8_t *framebuffer;
extern TypographyEngine typography;

float EReaderApp::s_readingFontSize = 28.0f;

namespace {
// Layout of EPUB chapters (text books use `typography`).
RichLayout s_layout;
// Version of the EPUB chapter text that bookmark offsets point into:
// 0/1 = the old plain-text stripper, 2 = Rich::convertXhtml().
constexpr int kEpubTextFormat = 2;

char* allocText(size_t bytes) {
#ifndef NATIVE_TESTING
    char* p = (char*)ps_malloc(bytes);
    return p ? p : (char*)malloc(bytes);
#else
    return (char*)malloc(bytes);
#endif
}
} // namespace
LibrarySort EReaderApp::s_librarySort = LibrarySort::COMPLETION;

void EReaderApp::setReadingFontSize(float pt) {
    s_readingFontSize = pt;
}

float EReaderApp::getReadingFontSize() {
    return s_readingFontSize;
}

// The plain-text stripper used before chapters were converted with
// Rich::convertXhtml(). Only kept to move bookmarks saved against its output
// (see migrateLegacyOffset).
static void appendNormalizedChar(std::string& out, char c) {
    if (c == '\r' || c == '\t') {
        c = ' ';
    }
    if (c == '\n') {
        if (!out.empty() && out.back() != '\n') {
            out.push_back('\n');
        }
        return;
    }
    if (isspace(static_cast<unsigned char>(c))) {
        if (!out.empty() && out.back() != ' ' && out.back() != '\n') {
            out.push_back(' ');
        }
        return;
    }
    out.push_back(c);
}

static void appendBlockBreak(std::string& out) {
    if (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    if (out.empty() || out.back() != '\n') {
        out.push_back('\n');
    }
}

static std::string decodeHtmlEntity(const std::string& entity) {
    if (entity == "nbsp") return " ";
    if (entity == "amp") return "&";
    if (entity == "lt") return "<";
    if (entity == "gt") return ">";
    if (entity == "quot") return "\"";
    if (entity == "apos") return "'";
    if (entity == "lsquo" || entity == "rsquo") return "'";
    if (entity == "ldquo" || entity == "rdquo") return "\"";
    if (entity == "mdash" || entity == "ndash") return "-";
    if (entity.size() > 1 && entity[0] == '#') {
        int base = 10;
        size_t start = 1;
        if (entity.size() > 2 && (entity[1] == 'x' || entity[1] == 'X')) {
            base = 16;
            start = 2;
        }
        char* end = nullptr;
        long value = strtol(entity.c_str() + start, &end, base);
        if (end && *end == '\0') {
            if (value == 160) return " ";
            if (value >= 32 && value <= 126) return std::string(1, static_cast<char>(value));
            if (value == 8216 || value == 8217 || value == 39) return "'"; // '
            if (value == 8220 || value == 8221) return "\""; // "
            if (value == 8211 || value == 8212) return "-"; // -
        }
    }
    return " ";
}

static char* legacyPlainText(const char* html, size_t len, size_t& outLen) {
    if (!html) {
        outLen = 0;
        return nullptr;
    }
    std::string text;
    text.reserve(len);
    for (size_t i = 0; i < len; i++) {
        char c = html[i];
        if (c == '<') {
            size_t tagEnd = i + 1;
            while (tagEnd < len && html[tagEnd] != '>') {
                tagEnd++;
            }
            std::string tag(html + i + 1, html + tagEnd);
            std::string lowerTag;
            lowerTag.reserve(tag.size());
            for (char ch : tag) {
                lowerTag.push_back(static_cast<char>(tolower(static_cast<unsigned char>(ch))));
            }
            if (lowerTag.rfind("br", 0) == 0 ||
                lowerTag.rfind("/p", 0) == 0 ||
                lowerTag.rfind("/div", 0) == 0 ||
                lowerTag.rfind("/h", 0) == 0 ||
                lowerTag.rfind("li", 0) == 0 ||
                lowerTag.rfind("/li", 0) == 0 ||
                lowerTag.rfind("/tr", 0) == 0) {
                appendBlockBreak(text);
            }
            i = tagEnd;
            continue;
        }
        if (c == '&') {
            size_t entityEnd = i + 1;
            while (entityEnd < len && html[entityEnd] != ';' && entityEnd - i <= 10) {
                entityEnd++;
            }
            if (entityEnd < len && html[entityEnd] == ';') {
                std::string entity(html + i + 1, html + entityEnd);
                std::string decoded = decodeHtmlEntity(entity);
                for (char dc : decoded) {
                    appendNormalizedChar(text, dc);
                }
                i = entityEnd;
                continue;
            }
        }
        appendNormalizedChar(text, c);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\n')) {
        text.pop_back();
    }
    outLen = text.size();
#ifndef NATIVE_TESTING
    char* out = (char*)ps_malloc(outLen + 1);
    if (!out) out = (char*)malloc(outLen + 1);
#else
    char* out = (char*)malloc(outLen + 1);
#endif
    if (!out) {
        outLen = 0;
        return nullptr;
    }
    memcpy(out, text.c_str(), outLen);
    out[outLen] = '\0';
    return out;
}

std::string EReaderApp::htmlToText(const char* html, size_t len) {
    Rich::ConvertOptions options;
    options.plainText = true;
    Rich::Document doc;
    return Rich::convertXhtml(html, len, options, doc);
}

static size_t countReadableChars(const char* text, size_t len) {
    size_t count = 0;
    for (size_t i = 0; i < len; i++) {
        if (!isspace(static_cast<unsigned char>(text[i]))) {
            count++;
        }
    }
    return count;
}

static bool isPreferredEpubChapter(const std::string& chapterPath) {
    std::string lower = chapterPath;
    for (char& c : lower) {
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }
    if (lower.find("cover") != std::string::npos ||
        lower.find("title") != std::string::npos ||
        lower.find("toc") != std::string::npos ||
        lower.find("contents") != std::string::npos ||
        lower.find("copyright") != std::string::npos ||
        lower.find("newsletter") != std::string::npos ||
        lower.find("abouttheauthor") != std::string::npos ||
        lower.find("acknowledg") != std::string::npos ||
        lower.find("adcard") != std::string::npos ||
        lower.find("torad") != std::string::npos ||
        lower.find("mini_toc") != std::string::npos ||
        lower.find("nav") != std::string::npos) {
        return false;
    }
    return lower.find("chapter") != std::string::npos ||
           lower.find("prologue") != std::string::npos ||
           lower.find("part") != std::string::npos;
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------
namespace {
using namespace UI;
constexpr int READ_MARGIN_X = 36;
constexpr int READ_TOP = 124;
constexpr int READ_BOTTOM = 108;
constexpr int MENU_PANEL_H = 330;
const Rect kSortRect(MARGIN, HEADER_H + 16, W - 2 * MARGIN, 50);
constexpr int LIST_TOP = HEADER_H + 82;
// Library rows are taller than UI::ROW_H to show a clearly visible cover.
constexpr int LIBRARY_ROW_H = 136;
constexpr int COVER_W = BookCover::THUMB_W;
constexpr int COVER_H = BookCover::THUMB_H;
constexpr int COVER_TOP = (LIBRARY_ROW_H - COVER_H) / 2;
const char* kSortLabels[] = {"Progress", "Title", "Author"};

Rect fontMinusRect() { return Rect(W - MARGIN - 250, H - MENU_PANEL_H + 22, 84, 58); }
Rect fontPlusRect() { return Rect(W - MARGIN - 84, H - MENU_PANEL_H + 22, 84, 58); }
// Reading menu chapter row: 0 = previous, 1 = contents, 2 = next.
Rect menuChapterRect(int i) {
    const int gap = 12;
    const int w = (W - 2 * MARGIN - 2 * gap) / 3;
    return Rect(MARGIN + i * (w + gap), H - MENU_PANEL_H + 150, w, 58);
}
const Rect kContentsButton(W - MARGIN - 132, 44, 132, 52);
// "Back" after following a link, in the footer.
Rect linkBackRect() { return Rect(READ_MARGIN_X, H - 92, 112, 52); }
// Footnote panel over the bottom of the page, as tall as its text needs.
constexpr int NOTE_PANEL_MAX_H = 440;
constexpr int NOTE_TEXT_TOP = 66;
int noteLineStep() { return lineHeight(FONT_SMALL + 4) + 6; }
int notePanelHeight(const std::string& note) {
    const int lines = (int)wrapLines(note, W - 2 * MARGIN, FONT_SMALL + 4).size();
    const int needed = NOTE_TEXT_TOP + lines * noteLineStep() + 120;
    return std::max(260, std::min(NOTE_PANEL_MAX_H, needed));
}
Rect noteCloseRect() { return Rect(MARGIN, H - 84, (W - 3 * MARGIN) / 2, 60); }
Rect noteOpenRect() { return Rect(MARGIN * 2 + (W - 3 * MARGIN) / 2, H - 84, (W - 3 * MARGIN) / 2, 60); }

void configureLayout() {
    s_layout.setPage(READ_MARGIN_X, READ_TOP, W - READ_MARGIN_X, H - READ_BOTTOM);
    s_layout.setFontSize(EReaderApp::getReadingFontSize());
}
} // namespace

// App Lifecycles
void EReaderApp::onCreate() {
    s_layout.imageSize = [this](int image, int& w, int& h) {
        return image >= 0 && image < (int)m_doc.images.size() &&
               BookCover::imageSize(m_epubParser, m_doc.images[image].path, w, h);
    };
    s_layout.drawImage = [this](int image, int x, int y, int w, int h) {
        return image >= 0 && image < (int)m_doc.images.size() &&
               BookCover::drawBookImage(m_epubParser, m_doc.images[image].path, framebuffer, x, y, w, h);
    };
    m_state = STATE_LIB;
    m_libraryPage = 0;
    m_menuOpen = false;
    m_chapterPopup = false;

    m_libraryRevision = AppComm::libraryRevision();
    updateLibraryItems();
}

void EReaderApp::onDestroy() {
    if (m_state == STATE_READ) {
        saveCurrentPosition();
        rememberLastBook();
    }
    if (m_currentBookText) {
        free(m_currentBookText);
        m_currentBookText = nullptr;
        m_currentBookTextLen = 0;
    }
    // Stop any background library cover decodes before closing.
    BookCover::cancelPending();
    m_textReader.closeFile();
    m_epubParser.close();
    m_doc.clear();
    m_sheetCache.clear();
    BookCover::clearBookImages();
    s_layout.setDocument(nullptr, 0, nullptr);
    restoreTypographyDefaults();
    if (m_catalogDirty) LibraryCatalog::save(m_records);
    if (m_coverWorkBusy) {
        PowerManager::setBusy(PowerManager::BUSY_COVER_DECODE, false);
        m_coverWorkBusy = false;
    }
}

void EReaderApp::draw() {
    if (m_state == STATE_LIB) {
        drawLibrary();
    } else {
        drawReading();
    }
}

void EReaderApp::updateOpeningLibraryScreen(const std::string& detail) {
    UIFramework::performFastPartialUpdate(framebuffer, 0, H / 2 - 40, W, 80, [&detail]() {
        fillRoundRect(MARGIN * 3, H / 2 - 36, W - MARGIN * 6, 72, 16, WHITE);
        strokeRoundRect(MARGIN * 3, H / 2 - 36, W - MARGIN * 6, 72, 16, 2, BLACK);
        textCentered(detail, W / 2, H / 2 - 16, FONT_BODY, BLACK, true);
    });
}

void EReaderApp::drawOpeningLibraryScreen() {
    updateOpeningLibraryScreen("Opening library...");
}

void EReaderApp::updateLibraryItems() {
    const uint32_t start = millis();
    AppStorage::LibraryIndex cached = AppStorage::loadLibraryIndex("/books");
    std::unordered_map<std::string, FileInfo> bookmarkFiles;
    const bool walked = !cached.valid;
    m_libraryListComplete = true;
    if (cached.valid) {
        m_libraryFiles.clear();
        for (const auto& e : cached.entries) {
            FileInfo f;
            f.path = e.path;
            size_t slashPos = e.path.find_last_of('/');
            f.name = (slashPos == std::string::npos) ? e.path : e.path.substr(slashPos + 1);
            f.isDirectory = false;
            f.size = e.size;
            f.mtime = e.mtime;
            m_libraryFiles.push_back(f);
        }
        printf("[EReader] Index cache hit: %zu books loaded in %ums\n",
               cached.entries.size(), (unsigned)(millis() - start));
    } else {
        drawOpeningLibraryScreen();
        rescanLibraryFromDisk(bookmarkFiles);
        m_libraryListComplete = m_fileBrowser.scanSucceeded();
    }

    syncLibraryCatalog(walked ? &bookmarkFiles : nullptr, "");
    m_libraryRevision = AppComm::libraryRevision();
    printf("[EReader] Library ready in %ums\n", (unsigned)(millis() - start));
}

void EReaderApp::rescanLibraryNow() {
    BookCover::cancelPending();
    AppStorage::markLibraryDirty();
    drawOpeningLibraryScreen();
    std::unordered_map<std::string, FileInfo> bookmarkFiles;
    rescanLibraryFromDisk(bookmarkFiles);
    m_libraryListComplete = m_fileBrowser.scanSucceeded();
    syncLibraryCatalog(&bookmarkFiles, "");
    m_libraryRevision = AppComm::libraryRevision();
    drawLibrary();
}

void EReaderApp::rescanLibraryFromDisk(std::unordered_map<std::string, FileInfo>& bookmarkFiles) {
    m_libraryFiles.clear();
    // Recursively scan every subdirectory of /books, not just the top level,
    // so books placed in nested folders (e.g. by genre/author) are found.
    // Only a very large tree takes long enough to need a progress count.
    const uint32_t scanStart = millis();
    uint32_t lastShown = 0;
    int entries = 0;
    std::vector<FileInfo> allFiles = m_fileBrowser.scanRecursive("/books", [&]() {
        entries++;
        const uint32_t now = millis();
        if (now - scanStart > 1500 && now - lastShown > 2500) {
            lastShown = now;
            updateOpeningLibraryScreen("Scanning... " + std::to_string(entries) + " files");
        }
    });

    std::vector<AppStorage::LibraryIndexEntry> indexEntries;
    for (auto& f : allFiles) {
        if (f.isDirectory) continue;

        std::string lowerName = f.name;
        for (char& c : lowerName) c = tolower(c);
        auto endsWith = [&lowerName](const char* suffix) {
            const size_t n = strlen(suffix);
            return lowerName.size() >= n && lowerName.compare(lowerName.size() - n, n, suffix) == 0;
        };
        if (endsWith(".bmk")) {
            bookmarkFiles[f.path] = f;
            continue;
        }
        if (!endsWith(".epub") && !endsWith(".txt") && !endsWith(".md") && !endsWith(".rtf")) continue;

        m_libraryFiles.push_back(f);
        AppStorage::LibraryIndexEntry entry;
        entry.path = f.path;
        entry.size = (uint32_t)f.size;
        entry.mtime = f.mtime;
        indexEntries.push_back(entry);
    }

    // Never persist a partial scan: an inaccessible directory or depth limit
    // must not make missing books disappear from every later cached launch.
    if (m_fileBrowser.scanSucceeded()) {
        if (AppStorage::saveLibraryIndex("/books", indexEntries)) {
            AppComm::libraryIndexUpdated();
        }
    }
    printf("[EReader] Disk scan: %ums, %zu books, %d entries checked, complete=%d\n",
           (unsigned)(millis() - scanStart), indexEntries.size(), entries,
           m_fileBrowser.scanSucceeded() ? 1 : 0);
}

void EReaderApp::syncLibraryCatalog(const std::unordered_map<std::string, FileInfo>* bookmarkFiles,
                                    const std::string& refreshBookmarkFor) {
    // First-time EPUB parsing can take a while for a big new library on the
    // SD card: keep the "Opening library" card updated, but sparingly
    // (every e-ink refresh costs far more than parsing a book).
    const uint32_t start = millis();
    uint32_t lastShown = 0;
    LibraryCatalog::SyncStats stats;
    m_records = LibraryCatalog::sync(m_libraryFiles, bookmarkFiles, refreshBookmarkFor,
        [&](int done, int total) {
            const uint32_t now = millis();
            if (done < total && now - start > 1000 && now - lastShown > 2500) {
                lastShown = now;
                updateOpeningLibraryScreen("Reading books... " + std::to_string(done) + " of " + std::to_string(total));
            }
        }, &stats);
    LibraryCatalog::save(m_records);
    m_catalogDirty = false;
    if (stats.removed > 0 && m_libraryListComplete && !m_records.empty()) {
        // Books were deleted or replaced: drop their cached covers.
        std::vector<std::string> keep;
        for (const auto& record : m_records) keep.push_back(record.coverId());
        BookCover::pruneCache(keep);
    }
    printf("[EReader] Catalog: %zu books, %d parsed, %d bookmarks read, %ums\n",
           m_records.size(), stats.parsed, stats.bookmarksRead, (unsigned)(millis() - start));
    buildLibraryItems();
}

void EReaderApp::rebuildParsedLibraryItems() {
    syncLibraryCatalog(nullptr, AppStorage::toSdPath(m_currentBookPath));
}

void EReaderApp::buildLibraryItems() {
    m_parsedLibraryItems.clear();

    // Companion-app metadata (keyed by file name) wins over the EPUB's own.
    EBookmarkManager::getInstance().initialize();
    const auto& bmarks = EBookmarkManager::getInstance().getBookmarks();
    std::unordered_map<std::string, const EBookmark*> metadata;
    for (const auto& b : bmarks) metadata.emplace(b.isbn, &b);

    for (size_t i = 0; i < m_libraryFiles.size() && i < m_records.size(); i++) {
        const FileInfo& f = m_libraryFiles[i];
        const LibraryCatalog::Record& record = m_records[i];
        const bool isEpub = BookCover::isEpub(f.path);

        LibraryItem item;
        item.file = f;
        item.title = f.name;
        size_t dotPos = item.title.find_last_of('.');
        if (dotPos != std::string::npos) item.title = item.title.substr(0, dotPos);
        const std::string stem = item.title;
        item.author = "Unknown Author";
        if (!record.title.empty()) item.title = record.title;
        if (!record.author.empty()) item.author = record.author;

        const auto match = metadata.find(stem);
        if (match != metadata.end()) {
            const EBookmark& b = *match->second;
            if (!b.title.empty()) item.title = b.title;
            if (!b.author.empty()) item.author = b.author;
        }

        item.coverId = isEpub ? record.coverId() : "";
        if (!isEpub) {
            item.coverState = (uint8_t)BookCover::STATE_NONE;
        } else if (BookCover::hasLarge(item.coverId)) {
            item.coverState = (uint8_t)BookCover::STATE_READY;
        } else {
            item.coverState = (uint8_t)BookCover::STATE_UNKNOWN;
        }

        const AppStorage::BookmarkInfo& bmark = record.bookmark;
        item.completionPercent = 0;
        if (record.hasBookmark && isEpub) {
            // EPUB books are split across many per-chapter sub-files, so a
            // raw byte offset compared to the whole .epub (zip) file size is
            // meaningless - use chapter-granularity progress instead, which
            // is what's actually persisted (see AppStorage::BookmarkInfo).
            if (bmark.totalChapters > 0) {
                item.completionPercent = (bmark.chapterIndex * 100) / bmark.totalChapters;
                if (item.completionPercent > 100) item.completionPercent = 100;
                if (item.completionPercent == 0 && bmark.chapterIndex > 0) item.completionPercent = 1;
            }
        } else if (record.hasBookmark && bmark.offset > 0 && f.size > 0) {
            item.completionPercent = (int)(((int64_t)bmark.offset * 100) / (int64_t)f.size);
            if (item.completionPercent > 100) item.completionPercent = 100;
            if (item.completionPercent == 0) item.completionPercent = 1;
        }

        if (item.completionPercent >= 97) {
            item.completionPercent = -100;
        }

        m_parsedLibraryItems.push_back(item);
    }

    sortLibraryItems();
}

void EReaderApp::sortLibraryItems() {
    // Progress order: books in progress (most-read first), then unread,
    // then finished (completionPercent == -100).
    auto lower = [](const std::string& s) {
        std::string o = s;
        for (char& c : o) c = (char)tolower((unsigned char)c);
        return o;
    };
    std::stable_sort(m_parsedLibraryItems.begin(), m_parsedLibraryItems.end(),
        [&](const LibraryItem& a, const LibraryItem& b) {
            if (s_librarySort == LibrarySort::COMPLETION) {
                if (a.completionPercent != b.completionPercent) return a.completionPercent > b.completionPercent;
                return lower(a.title) < lower(b.title);
            }
            if (s_librarySort == LibrarySort::AUTHOR) {
                std::string la = lower(a.author), lb = lower(b.author);
                if (la != lb) return la < lb;
            }
            return lower(a.title) < lower(b.title);
        });
}

int EReaderApp::libraryRowsPerPage() const {
    return (H - FOOTER_H - LIST_TOP) / LIBRARY_ROW_H;
}

void EReaderApp::drawLibraryCover(const LibraryItem& item, int x, int y) {
    int cx = 0, cy = 0, cw = 0, ch = 0;
    if (item.coverState == BookCover::STATE_READY &&
        BookCover::drawThumbnail(item.coverId, framebuffer, x, y, COVER_W, COVER_H, &cx, &cy, &cw, &ch)) {
        // Hairline edge so pale covers don't melt into the page.
        strokeRoundRect(cx - 1, cy - 1, cw + 2, ch + 2, 0, 1, MID);
        return;
    }
    // Placeholder "book": also shown while the cover is still being made.
    fillRoundRect(x + 4, y, COVER_W - 8, COVER_H, 6, PALE);
    strokeRoundRect(x + 4, y, COVER_W - 8, COVER_H, 6, 2, LIGHT);
    std::string ext;
    size_t dot = item.file.name.find_last_of('.');
    if (dot != std::string::npos) ext = item.file.name.substr(dot + 1);
    for (char& c : ext) c = (char)toupper((unsigned char)c);
    textCentered(ext, x + COVER_W / 2, y + COVER_H / 2 - 14, FONT_SMALL, DARK, true);
}

void EReaderApp::requestVisibleCovers() {
    const int perPage = libraryRowsPerPage();
    const int start = m_libraryPage * perPage;
    BookCover::cancelPending();
    for (int i = 0; i < perPage && start + i < (int)m_parsedLibraryItems.size(); i++) {
        const LibraryItem& item = m_parsedLibraryItems[start + i];
        if (item.coverState == BookCover::STATE_UNKNOWN && !item.coverId.empty()) {
            BookCover::request(item.file.path, item.coverId);
        }
    }
}

void EReaderApp::requestCurrentBookCover() {
    if (m_currentBookPath.empty() || !BookCover::isEpub(m_currentBookPath)) return;
    BookCover::cancelPending();
    if (!m_epubParser.mayHaveCover()) return;
    const std::string sdPath = AppStorage::toSdPath(m_currentBookPath);
    const std::string id = BookCover::cacheIdForFile(sdPath);
    if (!id.empty() && !BookCover::hasLarge(id)) BookCover::request(sdPath, id);
}

void EReaderApp::update() {
    const uint32_t libraryRevision = AppComm::libraryRevision();
    if (m_state == STATE_LIB && libraryRevision != m_libraryRevision) {
        m_libraryRevision = libraryRevision;
        updateLibraryItems();
        drawLibrary();
        return;
    }

    BookCover::pump();
    std::string id;
    BookCover::State state;
    while (BookCover::takeResult(id, state)) {
        for (auto& record : m_records) {
            if (record.cover != state && record.coverId() == id) {
                record.cover = state;
                m_catalogDirty = true;
            }
        }
        const int perPage = libraryRowsPerPage();
        for (size_t i = 0; i < m_parsedLibraryItems.size(); i++) {
            LibraryItem& item = m_parsedLibraryItems[i];
            if (item.coverId != id) continue;
            item.coverState = state;
            const int row = (int)i - m_libraryPage * perPage;
            if (m_state == STATE_LIB && state == BookCover::STATE_READY && row >= 0 && row < perPage) {
                const int x = MARGIN;
                const int y = LIST_TOP + row * LIBRARY_ROW_H + COVER_TOP;
                // One pixel larger than the box: the cover's hairline edge.
                UIFramework::performFastPartialUpdate(framebuffer, x - 1, y - 1, COVER_W + 2, COVER_H + 2, [this, &item, x, y]() {
                    drawLibraryCover(item, x, y);
                });
            }
        }
    }

    const bool coversBusy = BookCover::busy();
    // Full clock while a cover decodes (the main loop would drop to 80MHz).
    if (coversBusy) PowerManager::boostCpu();
    if (m_catalogDirty && !coversBusy) {
        LibraryCatalog::save(m_records);
        m_catalogDirty = false;
    }
    // Keep the CPU out of light sleep while covers decode in the background.
    if (coversBusy != m_coverWorkBusy) {
        m_coverWorkBusy = coversBusy;
        PowerManager::setBusy(PowerManager::BUSY_COVER_DECODE, coversBusy);
    }
}

uint32_t EReaderApp::msUntilUpdate() const {
    return (m_coverWorkBusy || BookCover::busy()) ? 0 : UINT32_MAX;
}

void EReaderApp::drawLibrary() {
    // Stop background cover decoding before touching the SD card for cached
    // thumbnails on the new page/sort.
    BookCover::cancelPending();

    // Sorting is in-memory. Bookmark metadata is rebuilt only after the scan
    // and when returning from a book, not on every redraw/page tap.
    sortLibraryItems();

    int perPage = libraryRowsPerPage();
    int pages = ((int)m_parsedLibraryItems.size() + perPage - 1) / perPage;
    if (pages < 1) pages = 1;
    if (m_libraryPage >= pages) m_libraryPage = pages - 1;

    UIFramework::performFullScreenDraw(framebuffer, [this, perPage, pages]() {
        std::string title = "Library";
        if (!m_parsedLibraryItems.empty()) title += "  (" + std::to_string(m_parsedLibraryItems.size()) + ")";
        header(title, true, "Scan");

        int sel = s_librarySort == LibrarySort::TITLE ? 1 : (s_librarySort == LibrarySort::AUTHOR ? 2 : 0);
        segmented(kSortRect, {kSortLabels[0], kSortLabels[1], kSortLabels[2]}, sel, FONT_BODY);

        if (m_parsedLibraryItems.empty()) {
            textCentered("No books yet", W / 2, H / 2 - 36, FONT_BODY + 2, BLACK, true);
            textWrapped("Copy EPUB, TXT, MD or RTF files into /books on the SD card, or send them from the companion app's Library tab.",
                        MARGIN * 2, H / 2 + 8, W - MARGIN * 4, FONT_SMALL + 4, DARK, 4, 8, true);
            return;
        }

        int start = m_libraryPage * perPage;
        for (int i = 0; i < perPage && start + i < (int)m_parsedLibraryItems.size(); i++) {
            const LibraryItem& item = m_parsedLibraryItems[start + i];
            std::string trailing;
            float progress = -1.0f;
            if (item.completionPercent == -100) {
                trailing = "Done";
            } else if (item.completionPercent > 0) {
                trailing = std::to_string(item.completionPercent) + "%";
                progress = item.completionPercent / 100.0f;
            } else {
                trailing = "New";
            }
            std::string sub = item.author == "Unknown Author" ? "" : item.author;
            if (sub.empty()) {
                // No metadata: show where it lives and what it is instead.
                std::string ext;
                size_t dot = item.file.name.find_last_of('.');
                if (dot != std::string::npos) ext = item.file.name.substr(dot + 1);
                for (char& c : ext) c = (char)toupper((unsigned char)c);
                char size[24];
                if (item.file.size >= 1024 * 1024) snprintf(size, sizeof(size), "%.1f MB", item.file.size / 1048576.0);
                else snprintf(size, sizeof(size), "%u KB", (unsigned)((item.file.size + 1023) / 1024));
                std::string folder;
                size_t lastSlash = item.file.path.find_last_of('/');
                if (lastSlash != std::string::npos && lastSlash > 7) { // deeper than "/books/"
                    std::string dir = item.file.path.substr(0, lastSlash);
                    folder = dir.substr(dir.find_last_of('/') + 1) + "  \xC2\xB7  ";
                }
                sub = folder + ext + "  \xC2\xB7  " + size;
            }
            const int y = LIST_TOP + i * LIBRARY_ROW_H;
            drawLibraryCover(item, MARGIN, y + COVER_TOP);
            const int textX = MARGIN + COVER_W + 18;
            const int right = W - MARGIN;
            const int trailingW = textWidth(trailing, FONT_BODY, true);
            const int titleW = right - trailingW - 16 - textX;
            // Up to two title lines; the second is ellipsized.
            std::string line1 = item.title, line2;
            if (textWidth(line1, FONT_BODY, true) > titleW) {
                size_t cut = std::string::npos;
                for (size_t sp = item.title.find(' '); sp != std::string::npos; sp = item.title.find(' ', sp + 1)) {
                    if (textWidth(item.title.substr(0, sp), FONT_BODY, true) > titleW) break;
                    cut = sp;
                }
                if (cut != std::string::npos) {
                    line1 = item.title.substr(0, cut);
                    line2 = ellipsize(item.title.substr(cut + 1), right - textX, FONT_BODY, true);
                } else {
                    line1 = ellipsize(item.title, titleW, FONT_BODY, true);
                }
            }
            int ty = y + 14;
            text(line1, textX, ty, FONT_BODY, BLACK, true);
            ty += lineHeight(FONT_BODY) + 4;
            if (!line2.empty()) {
                text(line2, textX, ty, FONT_BODY, BLACK, true);
                ty += lineHeight(FONT_BODY) + 4;
            }
            text(ellipsize(sub, right - textX, FONT_SMALL + 4), textX, ty + 2, FONT_SMALL + 4, DARK);
            textRight(trailing, right, y + 14, FONT_BODY, INK, true);
            if (progress >= 0.0f) progressBar(textX, y + LIBRARY_ROW_H - 22, right - textX, 6, progress);
            hRule(y + LIBRARY_ROW_H - 1, LIGHT, MARGIN, W - MARGIN);
        }
        pager(m_libraryPage, pages);
    });
    requestVisibleCovers();
}

void EReaderApp::prepareTypographyForReading() {
    typography.setTopMargin(READ_TOP);
    typography.setBottomMargin(READ_BOTTOM);
    typography.setHorizontalMargins(READ_MARGIN_X, READ_MARGIN_X);
    typography.setFontSize(getReadingFontSize());
    configureLayout();
}

void EReaderApp::restoreTypographyDefaults() {
    typography.setTopMargin(20);
    typography.setBottomMargin(20);
    typography.setHorizontalMargins(20, 20);
}

float EReaderApp::currentProgress() const {
    if (m_textReader.isOpen()) {
        size_t size = m_textReader.getFileSize();
        if (size == 0) return 0.0f;
        float p = (float)(m_textReader.getPosition() + (size_t)m_currentReadingOffset) / (float)size;
        return p > 1.0f ? 1.0f : p;
    }
    if (m_chapters.empty() || m_currentChapterIndex < 0) {
        return m_currentBookTextLen ? (float)m_currentReadingOffset / (float)m_currentBookTextLen : 0.0f;
    }
    float within = m_currentBookTextLen ? (float)m_currentReadingOffset / (float)m_currentBookTextLen : 0.0f;
    float p = (m_currentChapterIndex + within) / (float)m_chapters.size();
    return p > 1.0f ? 1.0f : p;
}

void EReaderApp::rememberLastBook() {
    if (m_currentBookPath.empty()) return;
    AppStorage::LastBook last;
    last.path = m_currentBookPath;
    last.title = m_currentBookTitle;
    last.author = m_currentBookAuthor;
    last.percent = (int)(currentProgress() * 100.0f + 0.5f);
    last.valid = true;
    AppStorage::saveLastBook(last);
}

std::string EReaderApp::getReadingStatusLine() {
    if (m_state != STATE_READ) return "";

    ensureContents();
    std::string chapter = currentChapterLabel();
    if (chapter.empty() && m_currentChapterIndex >= 0 && !m_chapters.empty()) {
        chapter = "Chapter " + std::to_string(m_currentChapterIndex + 1);
    } else if (!chapter.empty() && isdigit((unsigned char)chapter[0])) {
        chapter = "Chapter " + chapter;
    }

    int currentPage = 1;
    int totalPages = 0;
    if (usesRichLayout() && m_currentBookTextLen > 0) {
        prepareTypographyForReading();
        totalPages = s_layout.pageCount();
        currentPage = s_layout.pageIndex((size_t)m_currentReadingOffset) + 1;
        restoreTypographyDefaults();
    } else if (m_currentBookText && m_currentBookTextLen > 0) {
        prepareTypographyForReading();
        size_t pos = 0;
        while (pos < m_currentBookTextLen && totalPages < 5000) {
            totalPages++;
            if (pos <= (size_t)m_currentReadingOffset) {
                currentPage = totalPages;
            }
            size_t next = typography.findNextPageStart(m_currentBookText, m_currentBookTextLen, pos);
            if (next <= pos) break;
            pos = next;
        }
        restoreTypographyDefaults();
    }
    if (totalPages < 1) totalPages = 1;
    if (currentPage < 1) currentPage = 1;
    if (currentPage > totalPages) currentPage = totalPages;

    int pct = (int)(currentProgress() * 100.0f + 0.5f);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;

    std::string status = std::to_string(currentPage) + " of " + std::to_string(totalPages) +
                         " (" + std::to_string(pct) + "%)";
    if (!chapter.empty()) {
        status += " - " + chapter;
    }
    return status;
}

void EReaderApp::prepareForSleep() {
    saveCurrentPosition();
    rememberLastBook();
    if (!m_currentBookPath.empty() && BookCover::isEpub(m_currentBookPath)) {
        const std::string sdPath = AppStorage::toSdPath(m_currentBookPath);
        const std::string id = BookCover::cacheIdForFile(sdPath);
        if (!id.empty()) {
            PowerManager::boostCpu();
            BookCover::ensureLarge(sdPath, id);
        }
    } else {
        BookCover::cancelPending();
    }
}

void EReaderApp::drawReading(bool quick) {
    int every = SystemSettings::get().fullRefreshEvery;
    if (quick && every > 1 && m_turnsSinceFullRefresh + 1 < every) {
        m_turnsSinceFullRefresh++;
    } else {
        quick = false;
        m_turnsSinceFullRefresh = 0;
    }
    if (usesRichLayout() && m_currentBookText && m_currentReadingOffset > 0) {
        // Positions saved under another font size or by a contents jump can
        // fall mid-page; show the whole page they are on so paging back and
        // forth always lands on the same pages.
        prepareTypographyForReading();
        m_currentReadingOffset = (int)s_layout.previousPageStart((size_t)m_currentReadingOffset + 1);
        restoreTypographyDefaults();
    }
    // May read the TOC/chapter file once, so do it before drawing starts.
    const std::string chapterLabel = currentChapterLabel();
    auto render = [this, chapterLabel]() {
        prepareTypographyForReading();

        if (m_currentBookText) {
            static float s_lastFontSize = getReadingFontSize();
            if (s_lastFontSize != getReadingFontSize()) {
                m_pageHistory.clear();
                s_lastFontSize = getReadingFontSize();
            }
            if (usesRichLayout()) {
                s_layout.render((size_t)m_currentReadingOffset, framebuffer);
            } else {
                size_t remainingLen = m_currentBookTextLen - m_currentReadingOffset;
                typography.setFontSize(getReadingFontSize());
                typography.renderText(m_currentBookText + m_currentReadingOffset, remainingLen,
                                      READ_MARGIN_X, READ_TOP, framebuffer, BLACK);
            }
        } else {
            textCentered("Couldn't open this book", W / 2, H / 2 - 36, FONT_BODY + 2, BLACK, true);
            textWrapped("The file may be damaged or in an unsupported format.",
                        MARGIN * 2, H / 2 + 8, W - MARGIN * 4, FONT_SMALL + 4, DARK, 3, 8, true);
        }

        // Standard portrait chrome keeps the reading text clear of the title
        // and gives chapter selection a large, explicit touch target.
        statusBar();
        chevronLeft(MARGIN + 10, 70, 30);
        text(ellipsize(m_currentBookTitle, kContentsButton.x - MARGIN - 56, FONT_TITLE, true),
             MARGIN + 40, 50, FONT_TITLE, BLACK, true);
        if (m_currentBookText) {
            button(kContentsButton, "Contents", ButtonStyle::SECONDARY, FONT_SMALL + 4);
        }
        fillRect(0, HEADER_H - 2, W, 2, BLACK);

        float progress = currentProgress();
        int pct = (int)(progress * 100.0f + 0.5f);
        int labelX = READ_MARGIN_X;
        if (!m_linkHistory.empty()) {
            button(linkBackRect(), "Back", ButtonStyle::SECONDARY, FONT_SMALL + 4);
            labelX = linkBackRect().x + linkBackRect().w + 16;
        }
        if (!chapterLabel.empty()) {
            text(ellipsize(chapterLabel, W - READ_MARGIN_X - 100 - labelX, FONT_SMALL + 4),
                 labelX, H - 74, FONT_SMALL + 4, DARK);
        }
        textRight(std::to_string(pct) + "%", W - READ_MARGIN_X, H - 74, FONT_SMALL + 4, DARK);
        fillRect(READ_MARGIN_X, H - 24, W - 2 * READ_MARGIN_X, 2, LIGHT);
        fillRect(READ_MARGIN_X, H - 25, (int)((W - 2 * READ_MARGIN_X) * progress), 4, BLACK);

        if (m_menuOpen) drawReadingMenu();
        if (!m_noteText.empty()) drawNotePopup();
    };
    if (m_viewImage >= 0) {
        drawImageViewer();
        return;
    }
    if (quick) UIFramework::performQuickFullScreenDraw(framebuffer, render);
    else UIFramework::performFullScreenDraw(framebuffer, render);
}

void EReaderApp::drawReadingMenu() {
    // Top: standard header with a back chevron to the library.
    fillRect(0, 0, W, HEADER_H, WHITE);
    header(m_currentBookTitle, true);

    // Bottom panel: text size and position.
    int top = H - MENU_PANEL_H;
    fillRect(0, top, W, MENU_PANEL_H, WHITE);
    fillRect(0, top, W, 2, BLACK);
    text("Text size", MARGIN, top + 38, FONT_BODY, BLACK, true);
    Rect minus = fontMinusRect();
    Rect plus = fontPlusRect();
    float size = getReadingFontSize();
    button(minus, "A-", ButtonStyle::SECONDARY, FONT_SMALL + 4, size > 16.0f);
    button(plus, "A+", ButtonStyle::SECONDARY, FONT_BODY, size < 48.0f);
    textCentered(std::to_string((int)size), (minus.x + minus.w + plus.x) / 2, top + 38, FONT_BODY, BLACK, true);

    hRule(top + 98, LIGHT);
    text("Chapter", MARGIN, top + 108, FONT_BODY, BLACK, true);
    const std::string chapter = currentChapterLabel();
    const int chapterX = MARGIN + textWidth("Chapter", FONT_BODY, true) + 20;
    if (!chapter.empty()) {
        textRight(ellipsize(chapter, W - MARGIN - chapterX, FONT_SMALL + 4), W - MARGIN, top + 110,
                  FONT_SMALL + 4, DARK);
    }
    const int prev = adjacentContentsEntry(false);
    const int next = adjacentContentsEntry(true);
    button(menuChapterRect(0), "Previous", ButtonStyle::SECONDARY, FONT_SMALL + 4, prev != -1);
    button(menuChapterRect(1), "Contents", ButtonStyle::SECONDARY, FONT_SMALL + 4);
    button(menuChapterRect(2), "Next", ButtonStyle::SECONDARY, FONT_SMALL + 4, next != -1);

    float progress = currentProgress();
    text(std::to_string((int)(progress * 100.0f + 0.5f)) + "% read", MARGIN, top + 230, FONT_SMALL + 4, INK);
    progressBar(MARGIN, top + 268, W - 2 * MARGIN, 8, progress);
    textCentered("Tap the page to keep reading", W / 2, top + 290, FONT_SMALL + 4, MID);
}

void EReaderApp::leaveReading() {
    saveCurrentPosition();
    rememberLastBook();
    m_textReader.closeFile();
    m_epubParser.close();
    s_layout.setDocument(nullptr, 0, nullptr);
    m_doc = Rich::Document();
    decltype(m_sheetCache)().swap(m_sheetCache);
    if (m_currentBookText) {
        free(m_currentBookText);
        m_currentBookText = nullptr;
    }
    m_currentBookTextLen = 0;
    std::vector<std::string>().swap(m_chapters);
    std::vector<ContentsEntry>().swap(m_contents);
    m_contentsLoaded = false;
    m_state = STATE_LIB;
    m_menuOpen = false;
    m_chapterPopup = false;
    m_linkHistory.clear();
    m_noteText.clear();
    m_viewImage = -1;
    BookCover::clearBookImages();
    restoreTypographyDefaults();
    updateLibraryItems();
    drawLibrary();
}

void EReaderApp::turnPage(bool forward) {
    prepareTypographyForReading();
    if (forward) {
        if (m_textReader.isOpen()) {
            size_t nextStart = typography.findNextPageStart(m_currentBookText, m_currentBookTextLen, m_currentReadingOffset);
            if (nextStart > (size_t)m_currentReadingOffset && nextStart < m_currentBookTextLen) {
                m_pageHistory.push_back(m_currentReadingOffset);
                m_currentReadingOffset = nextStart;
            } else {
                m_pageHistory.clear();
                m_textReader.nextPage();
                std::string text = m_textReader.getPageText();
                if (m_currentBookText) free(m_currentBookText);
                m_currentBookTextLen = text.length();
#ifndef NATIVE_TESTING
                m_currentBookText = (char*)ps_malloc(m_currentBookTextLen + 1);
                if (!m_currentBookText) m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#else
                m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#endif
                if (m_currentBookText) memcpy(m_currentBookText, text.c_str(), m_currentBookTextLen + 1);
                m_currentReadingOffset = 0;
            }
        } else if (m_currentBookText) {
            size_t nextStart = s_layout.nextPageStart(m_currentReadingOffset);
            if (nextStart > (size_t)m_currentReadingOffset && nextStart < m_currentBookTextLen) {
                m_pageHistory.push_back(m_currentReadingOffset);
                m_currentReadingOffset = nextStart;
            } else {
                const int next = adjacentReadingChapter(m_currentChapterIndex, true);
                if (next >= 0 && loadChapter(next)) {
                    m_currentReadingOffset = 0;
                }
            }
        }
    } else {
        if (m_textReader.isOpen()) {
            if (!m_pageHistory.empty()) {
                m_currentReadingOffset = m_pageHistory.back();
                m_pageHistory.pop_back();
            } else if (m_textReader.getPosition() > 0) {
                m_textReader.prevPage();
                std::string text = m_textReader.getPageText();
                if (m_currentBookText) free(m_currentBookText);
                m_currentBookTextLen = text.length();
#ifndef NATIVE_TESTING
                m_currentBookText = (char*)ps_malloc(m_currentBookTextLen + 1);
                if (!m_currentBookText) m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#else
                m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#endif
                if (m_currentBookText) {
                    memcpy(m_currentBookText, text.c_str(), m_currentBookTextLen + 1);
                    m_currentReadingOffset = typography.findPreviousPageStart(m_currentBookText, m_currentBookTextLen, m_currentBookTextLen);
                }
            } else {
                m_currentReadingOffset = 0;
            }
        } else {
            if (!m_pageHistory.empty()) {
                m_currentReadingOffset = m_pageHistory.back();
                m_pageHistory.pop_back();
            } else if (m_currentReadingOffset == 0) {
                const int previous = adjacentReadingChapter(m_currentChapterIndex, false);
                if (previous >= 0 && loadChapter(previous)) {
                    m_currentReadingOffset = (int)s_layout.previousPageStart(m_currentBookTextLen);
                    m_pageHistory.clear();
                }
            } else if (m_currentBookText) {
                m_currentReadingOffset = (int)s_layout.previousPageStart(m_currentReadingOffset);
            }
        }
    }
    saveCurrentPosition();
    drawReading(true);
}

bool EReaderApp::convertChapter(int index, Rich::Document& doc, std::string& text) {
    if (index < 0 || index >= (int)m_chapters.size()) return false;
    size_t size = 0;
    char* html = m_epubParser.getFileContent(m_chapters[index], size, 1024 * 1024);
    if (!html) return false;
    Rich::ConvertOptions options;
    options.chapterPath = m_chapters[index];
    options.sheetCache = &m_sheetCache;
    options.loadFile = [this](const std::string& path, std::string& out) {
        size_t length = 0;
        char* data = m_epubParser.getFileContent(path, length);
        if (!data) return false;
        out.assign(data, length);
        free(data);
        return true;
    };
    text = Rich::convertXhtml(html, size, options, doc);
    free(html);
    return true;
}

bool EReaderApp::loadChapter(int index) {
    if (m_chapters.empty() || index < 0 || index >= (int)m_chapters.size()) return false;
    Rich::Document doc;
    std::string text;
    if (!convertChapter(index, doc, text)) return false;
    char* buffer = allocText(text.size() + 1);
    if (!buffer) return false;
    memcpy(buffer, text.data(), text.size());
    buffer[text.size()] = '\0';

    s_layout.setDocument(nullptr, 0, nullptr);
    m_doc = Rich::Document();
    BookCover::clearBookImages();
    if (m_currentBookText) free(m_currentBookText);
    m_currentBookText = buffer;
    m_currentBookTextLen = text.size();
    m_doc = std::move(doc);
    m_currentChapterIndex = index;
    m_pageHistory.clear();
    configureLayout();
    s_layout.setDocument(m_currentBookText, m_currentBookTextLen, &m_doc);
    resolveContentsAnchors();
    return true;
}

int EReaderApp::adjacentReadingChapter(int from, bool forward) const {
    const int step = forward ? 1 : -1;
    for (int i = from + step; i >= 0 && i < (int)m_chapters.size(); i += step) {
        if (m_epubParser.isLinear(i)) return i;
    }
    return -1;
}

void EReaderApp::migrateLegacyOffset(int& offset) {
    if (offset <= 0 || !m_currentBookText || m_currentChapterIndex < 0) return;
    size_t size = 0;
    char* html = m_epubParser.getFileContent(m_chapters[m_currentChapterIndex], size);
    if (!html) return;
    size_t legacyLen = 0;
    char* legacy = legacyPlainText(html, size, legacyLen);
    free(html);
    if (!legacy || legacyLen == 0) {
        free(legacy);
        offset = 0;
        return;
    }
    const size_t old = std::min((size_t)offset, legacyLen);
    // Look for the words that started the saved page; the old text turned
    // typographic quotes and dashes into ASCII, so only plain words are used.
    std::string snippet;
    for (size_t i = old; i < legacyLen && snippet.size() < 40; ++i) {
        const char c = legacy[i];
        if (c == '\n' || !(isalnum((unsigned char)c) || c == ' ' || c == ',' || c == '.')) break;
        snippet.push_back(c);
    }
    free(legacy);
    const size_t estimate = (size_t)((uint64_t)old * m_currentBookTextLen / legacyLen);
    const std::string text(m_currentBookText, m_currentBookTextLen);
    size_t best = std::string::npos;
    if (snippet.size() >= 12) {
        for (size_t at = text.find(snippet); at != std::string::npos; at = text.find(snippet, at + 1)) {
            const size_t distance = at > estimate ? at - estimate : estimate - at;
            const size_t bestDistance = best == std::string::npos ? (size_t)-1
                                      : (best > estimate ? best - estimate : estimate - best);
            if (distance < bestDistance) best = at;
        }
    }
    if (best == std::string::npos) {
        // Fall back to the same fraction of the chapter, at a line start.
        best = std::min(estimate, m_currentBookTextLen);
        size_t back = best;
        while (back > 0 && best - back < 400 && text[back - 1] != '\n') --back;
        if (back == 0 || text[back - 1] == '\n') best = back;
        else while (best > 0 && text[best - 1] != ' ') --best;
    }
    offset = (int)best;
}

void EReaderApp::openBook(int index) {
    if (index < 0 || index >= (int)m_libraryFiles.size()) return;
    
    m_currentBookTitle = "";
    m_currentBookAuthor = "";
    for (const auto& item : m_parsedLibraryItems) {
        if (item.file.path == m_libraryFiles[index].path) {
            m_currentBookTitle = item.title;
            m_currentBookAuthor = item.author;
            break;
        }
    }
    if (m_currentBookTitle.empty()) {
        m_currentBookTitle = m_libraryFiles[index].name;
        size_t dotPos = m_currentBookTitle.find_last_of('.');
        if (dotPos != std::string::npos) {
            m_currentBookTitle = m_currentBookTitle.substr(0, dotPos);
        }
        m_currentBookAuthor = "Unknown Author";
    }
    
    std::string path = AppStorage::toRuntimePath(m_libraryFiles[index].path);
    openBookAtRuntimePath(path);
}

void EReaderApp::resumeAtPath(const std::string& runtimePath) {
    BookCover::cancelPending();
    if (m_catalogDirty) {
        LibraryCatalog::save(m_records);
        m_catalogDirty = false;
    }
    std::vector<FileInfo>().swap(m_libraryFiles);
    std::vector<LibraryItem>().swap(m_parsedLibraryItems);
    std::vector<LibraryCatalog::Record>().swap(m_records);

    // Derive a title/author the same way openBook() falls back to when a
    // book isn't found in parsed library metadata - the library may not
    // have been scanned yet this boot (resuming right after a deep-sleep
    // wake, before the user has ever opened the library view).
    m_currentBookTitle = runtimePath;
    size_t slashPos = runtimePath.find_last_of('/');
    if (slashPos != std::string::npos) {
        m_currentBookTitle = runtimePath.substr(slashPos + 1);
    }
    size_t dotPos = m_currentBookTitle.find_last_of('.');
    if (dotPos != std::string::npos) {
        m_currentBookTitle = m_currentBookTitle.substr(0, dotPos);
    }
    m_currentBookAuthor = "Unknown Author";

    openBookAtRuntimePath(runtimePath);
}

void EReaderApp::saveCurrentPosition() {
    if (m_state != STATE_READ || m_currentBookPath.empty()) return;

    if (m_textReader.isOpen()) {
        // TextReader paginates in large chunks (see TextReader::getPageText()):
        // m_textReader.getPosition() is the absolute file offset of the START
        // of the currently loaded chunk, and m_currentReadingOffset is the
        // on-screen sub-page's offset WITHIN that chunk. The exact absolute
        // file position of the page currently on screen is their sum.
        AppStorage::saveBookmark(m_currentBookPath,
            (int)(m_textReader.getPosition() + (size_t)m_currentReadingOffset));
    } else {
        // EPUB (or any non-TextReader path): m_currentReadingOffset is an
        // offset into the CURRENTLY LOADED CHAPTER's text only - chapters
        // are separate sub-files, so the chapter index must be persisted
        // too, or resume will reopen whichever chapter the "find preferred
        // starting chapter" heuristic guesses and misapply this offset there.
        AppStorage::saveBookmark(m_currentBookPath, m_currentReadingOffset,
            m_currentChapterIndex, (int)m_chapters.size(), kEpubTextFormat);
    }
}

void EReaderApp::openBookAtRuntimePath(const std::string& path) {
    BookCover::cancelPending();
    AppScreens::drawLoading(framebuffer, m_currentBookTitle.c_str());
    m_textReader.closeFile();
    m_epubParser.close();
    m_chapters.clear();
    m_currentChapterIndex = -1;
    m_chapterError.clear();
    m_chapterPage = 0;
    m_chapterPopup = false;
    m_contents.clear();
    m_contentsLoaded = false;
    m_contentsFromSpine = false;
    m_doc.clear();
    m_sheetCache.clear();
    m_linkHistory.clear();
    m_noteText.clear();
    m_viewImage = -1;
    BookCover::clearBookImages();
    s_layout.setDocument(nullptr, 0, nullptr);

    bool isText = false;
    if (path.length() >= 4 && (path.substr(path.length() - 4) == ".txt" || path.substr(path.length() - 4) == ".rtf" || path.substr(path.length() - 4) == ".RTF")) isText = true;
    if (path.length() >= 3 && path.substr(path.length() - 3) == ".md") isText = true;

    // Loaded up front (before opening EPUB chapters) so a saved chapter
    // index can steer which chapter gets loaded below, instead of always
    // re-running the "guess a starting chapter" heuristic meant only for a
    // book that's never been opened before.
    AppStorage::BookmarkInfo bmark = AppStorage::loadBookmarkInfo(path);
    bool hasValidSavedEpubPosition = false;

    if (m_currentBookText) {
        free(m_currentBookText);
        m_currentBookText = nullptr;
        m_currentBookTextLen = 0;
    }

    if (isText) {
        if (m_textReader.openFile(path.c_str())) {
            std::string text = m_textReader.getPageText();
            m_currentBookTextLen = text.length();
#ifndef NATIVE_TESTING
            m_currentBookText = (char*)ps_malloc(m_currentBookTextLen + 1);
            if (!m_currentBookText) m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#else
            m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#endif
            if (m_currentBookText) {
                memcpy(m_currentBookText, text.c_str(), m_currentBookTextLen + 1);
            }
        }
    } else if (m_epubParser.open(path)) {
        m_chapters = m_epubParser.getChapterList();
        // The running footer names the current chapter, so the TOC is
        // needed for the first page anyway; reading it before any chapter
        // loads also lets loadChapter() resolve TOC anchors in passing.
        ensureContents();
        if (!m_epubParser.getTitle().empty()) m_currentBookTitle = m_epubParser.getTitle();
        if (!m_epubParser.getAuthor().empty()) m_currentBookAuthor = m_epubParser.getAuthor();
        m_currentChapterIndex = m_chapters.empty() ? -1 : 0;

        // If we have a saved chapter for THIS exact chapter layout (guard
        // against a stale bookmark from a different/edited copy of a
        // similarly-named book), jump straight to it instead of guessing.
        bool haveSavedChapter = bmark.chapterIndex >= 0 &&
            bmark.chapterIndex < (int)m_chapters.size() &&
            bmark.totalChapters == (int)m_chapters.size();
        if (haveSavedChapter) {
            hasValidSavedEpubPosition = loadChapter(bmark.chapterIndex);
            if (hasValidSavedEpubPosition && bmark.textFormat < kEpubTextFormat) {
                migrateLegacyOffset(bmark.offset);
            }
        }

        if (!m_currentBookText && !m_contentsFromSpine) {
            for (const auto& entry : m_contents) {
                if (entry.chapter >= 0 && entry.chapter < (int)m_chapters.size() &&
                    isPreferredEpubChapter(entry.title)) {
                    if (loadChapter(entry.chapter)) break;
                }
            }
        }

        if (!m_currentBookText) {
            int fallbackIndex = -1;
            const int scanLimit = std::min((int)m_chapters.size(), 5);
            for (int i = 0; i < scanLimit; i++) {
                Rich::Document doc;
                std::string text;
                if (!convertChapter(i, doc, text)) continue;
                const size_t readableChars = countReadableChars(text.data(), text.size());
                if (isPreferredEpubChapter(m_chapters[i]) && readableChars >= 40) {
                    if (loadChapter(i)) break;
                }
                if (fallbackIndex < 0 && readableChars > 0) fallbackIndex = i;
            }
            if (!m_currentBookText && fallbackIndex >= 0) loadChapter(fallbackIndex);
        }
    }

    const bool legacyEpubPosition = !isText && bmark.totalChapters == 0 &&
                                    bmark.offset > 0 && bmark.textFormat < kEpubTextFormat &&
                                    m_currentBookText != nullptr;
    if (legacyEpubPosition) {
        migrateLegacyOffset(bmark.offset);
        hasValidSavedEpubPosition = true;
    }

    m_currentBookPath = path;
    int savedOffset = bmark.offset;
    if (!isText && !hasValidSavedEpubPosition) savedOffset = 0;

    if (isText && m_textReader.isOpen()) {
        m_textReader.setPosition(savedOffset);
        std::string text = m_textReader.getPageText();
        if (m_currentBookText) free(m_currentBookText);
        m_currentBookTextLen = text.length();
#ifndef NATIVE_TESTING
        m_currentBookText = (char*)ps_malloc(m_currentBookTextLen + 1);
        if (!m_currentBookText) m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#else
        m_currentBookText = (char*)malloc(m_currentBookTextLen + 1);
#endif
        if (m_currentBookText) {
            memcpy(m_currentBookText, text.c_str(), m_currentBookTextLen + 1);
        }
        m_currentReadingOffset = 0;
    } else {
        m_currentReadingOffset = savedOffset;
        if (m_currentReadingOffset < 0) m_currentReadingOffset = 0;
        if (m_currentReadingOffset > (int)m_currentBookTextLen) m_currentReadingOffset = 0;
        m_pageHistory.clear();
    }

    m_state = STATE_READ;
    m_menuOpen = false;
    rememberLastBook();
    drawReading(true);
}

void EReaderApp::handleTouch(int x, int y) {
    if (m_state == STATE_LIB) {
        if (hitHeaderAction(x, y, "Scan")) {
            rescanLibraryNow();
            return;
        }
        int seg = hitSegmented(kSortRect, 3, x, y);
        if (seg >= 0) {
            LibrarySort next = seg == 0 ? LibrarySort::COMPLETION : (seg == 1 ? LibrarySort::TITLE : LibrarySort::AUTHOR);
            if (next != s_librarySort) {
                s_librarySort = next;
                m_libraryPage = 0;
                drawLibrary();
            }
            return;
        }
        int perPage = libraryRowsPerPage();
        int pages = ((int)m_parsedLibraryItems.size() + perPage - 1) / perPage;
        int dir = hitPager(x, y, m_libraryPage, pages);
        if (dir != 0) {
            m_libraryPage += dir;
            drawLibrary();
            return;
        }
        if (y >= LIST_TOP && y < LIST_TOP + perPage * LIBRARY_ROW_H) {
            int idx = m_libraryPage * perPage + (y - LIST_TOP) / LIBRARY_ROW_H;
            if (idx >= 0 && idx < (int)m_parsedLibraryItems.size()) {
                std::string targetPath = m_parsedLibraryItems[idx].file.path;
                for (size_t i = 0; i < m_libraryFiles.size(); i++) {
                    if (m_libraryFiles[i].path == targetPath) {
                        openBook((int)i);
                        break;
                    }
                }
            }
        }
        return;
    }

    // Reading
    if (m_viewImage >= 0) {
        m_viewImage = -1;
        drawReading();
        return;
    }
    if (!m_noteText.empty()) {
        handleNoteTouch(x, y);
        return;
    }
    if (m_chapterPopup) {
        handleContentsTouch(x, y);
        return;
    }

    if (m_menuOpen) {
        if (hitBack(x, y)) {
            leaveReading();
            return;
        }
        if (y >= H - MENU_PANEL_H) {
            float size = getReadingFontSize();
            float next = size;
            if (fontMinusRect().contains(x, y) && size > 16.0f) next = size - 2.0f;
            if (fontPlusRect().contains(x, y) && size < 48.0f) next = size + 2.0f;
            if (next != size) {
                setReadingFontSize(next);
                SystemSettings::get().readingFontSize = next;
                SystemSettings::save();
                m_pageHistory.clear();
                drawReading();
                return;
            }
            if (menuChapterRect(1).contains(x, y)) {
                openContents();
                return;
            }
            if (menuChapterRect(0).contains(x, y)) goToAdjacentChapter(false);
            if (menuChapterRect(2).contains(x, y)) goToAdjacentChapter(true);
            return;
        }
        if (y < HEADER_H) return;
        m_menuOpen = false;
        drawReading();
        return;
    }

    if (y < HEADER_H) {
        if (hitBack(x, y)) {
            leaveReading();
            return;
        }
        if (m_currentBookText && x >= kContentsButton.x && y >= STATUS_H) {
            openContents();
            return;
        }
        m_menuOpen = true;
        // Only the overlay areas change - no need for a full-page flash.
        UIFramework::performFastPartialUpdate(framebuffer, 0, 0, W, HEADER_H, [this]() {
            header(m_currentBookTitle, true);
        });
        UIFramework::performFastPartialUpdate(framebuffer, 0, H - MENU_PANEL_H, W, MENU_PANEL_H, [this]() {
            int top = H - MENU_PANEL_H;
            fillRect(0, top, W, MENU_PANEL_H, WHITE);
            drawReadingMenu();
        });
        return;
    }
    if (!m_linkHistory.empty() && linkBackRect().contains(x, y)) {
        goBackFromLink();
        return;
    }
    if (usesRichLayout()) {
        // Nearest link under the finger; small note markers get a target
        // at least a fingertip wide.
        int best = -1;
        long bestDistance = 0;
        for (const RichLayout::Box& box : s_layout.links()) {
            const int cx = box.x + box.w / 2, cy = box.y + box.h / 2;
            const int halfW = std::max(box.w / 2 + 16, 30), halfH = box.h / 2 + 6;
            const int dx = std::abs(x - cx), dy = std::abs(y - cy);
            if (dx > halfW || dy > halfH) continue;
            const long distance = (long)dx * dx + (long)dy * dy * 4;
            if (best < 0 || distance < bestDistance) {
                best = box.index;
                bestDistance = distance;
            }
        }
        if (best >= 0) {
            followLink(best);
            return;
        }
        // Small pictures open full screen; big ones are paged past as usual.
        const int pageArea = (W - 2 * READ_MARGIN_X) * (H - READ_TOP - READ_BOTTOM);
        for (const RichLayout::Box& box : s_layout.images()) {
            if (Rect(box.x, box.y, box.w, box.h).contains(x, y) && box.w * box.h * 2 < pageArea) {
                m_viewImage = box.index;
                drawImageViewer();
                return;
            }
        }
    }
    turnPage(x >= W * 35 / 100);
}

// ---------------------------------------------------------------------------
// Links, notes and pictures
// ---------------------------------------------------------------------------

static void splitTarget(const std::string& target, std::string& path, std::string& fragment) {
    const size_t hash = target.find('#');
    path = target.substr(0, hash);
    fragment = hash == std::string::npos ? "" : target.substr(hash + 1);
}

void EReaderApp::followLink(int index) {
    if (index < 0 || index >= (int)m_doc.links.size()) return;
    const Rich::Link link = m_doc.links[index];
    std::string path, fragment;
    splitTarget(link.target, path, fragment);
    bool asNote = link.noteRef;
    if (!asNote && !fragment.empty() && m_currentChapterIndex >= 0 && path == m_chapters[m_currentChapterIndex]) {
        const Rich::Anchor* anchor = m_doc.findAnchor(fragment);
        asNote = anchor && (anchor->note || anchor->hidden);
    }
    if (asNote) {
        std::string text;
        bool hidden = false;
        if (findNoteText(link.target, text, hidden)) {
            m_noteText = text;
            m_noteTarget = hidden ? "" : link.target;
            const int panelH = notePanelHeight(m_noteText);
            UIFramework::performFastPartialUpdate(framebuffer, 0, H - panelH, W, panelH,
                                                  [this]() { drawNotePopup(); });
            return;
        }
    }
    if (!jumpToTarget(link.target, true)) {
        updateOpeningLibraryScreen("That link leads nowhere");
    }
}

bool EReaderApp::jumpToTarget(const std::string& target, bool remember) {
    std::string path, fragment;
    splitTarget(target, path, fragment);
    int chapter = -1;
    for (int i = 0; i < (int)m_chapters.size(); ++i) {
        if (m_chapters[i] == path) {
            chapter = i;
            break;
        }
    }
    if (chapter < 0) return false;
    ReadingPosition from;
    from.chapter = m_currentChapterIndex;
    from.offset = m_currentReadingOffset;
    const bool changedChapter = chapter != m_currentChapterIndex;
    if (changedChapter && !loadChapter(chapter)) return false;
    size_t offset = 0;
    if (!fragment.empty()) {
        const Rich::Anchor* anchor = m_doc.findAnchor(fragment);
        if (!anchor || anchor->hidden) {
            if (changedChapter && loadChapter(from.chapter)) {
                m_currentReadingOffset = std::max(0, std::min(from.offset, (int)m_currentBookTextLen));
            }
            return false;
        }
        if (anchor->start > 0) {
            // Show the page the target is on, as paging there would.
            configureLayout();
            offset = s_layout.previousPageStart(anchor->start + 1);
        }
    }
    if (remember) {
        m_linkHistory.push_back(from);
        if (m_linkHistory.size() > 20) m_linkHistory.erase(m_linkHistory.begin());
    }
    m_currentReadingOffset = (int)offset;
    m_pageHistory.clear();
    m_noteText.clear();
    finishJump();
    return true;
}

void EReaderApp::goBackFromLink() {
    if (m_linkHistory.empty()) return;
    const ReadingPosition back = m_linkHistory.back();
    m_linkHistory.pop_back();
    if (back.chapter != m_currentChapterIndex && !loadChapter(back.chapter)) return;
    m_currentReadingOffset = std::max(0, std::min(back.offset, (int)m_currentBookTextLen));
    m_pageHistory.clear();
    finishJump();
}

bool EReaderApp::findNoteText(const std::string& target, std::string& text, bool& hidden) {
    std::string path, fragment;
    splitTarget(target, path, fragment);
    if (fragment.empty() || m_currentChapterIndex < 0) return false;
    Rich::Document other;
    std::string otherText;
    const Rich::Document* doc = &m_doc;
    const char* body = m_currentBookText;
    size_t bodyLen = m_currentBookTextLen;
    if (path != m_chapters[m_currentChapterIndex]) {
        int chapter = -1;
        for (int i = 0; i < (int)m_chapters.size() && chapter < 0; ++i) {
            if (m_chapters[i] == path) chapter = i;
        }
        if (chapter < 0 || !convertChapter(chapter, other, otherText)) return false;
        doc = &other;
        body = otherText.data();
        bodyLen = otherText.size();
    }
    const Rich::Anchor* anchor = doc->findAnchor(fragment);
    if (!anchor) return false;
    hidden = anchor->hidden;
    const char* source = anchor->hidden ? doc->hiddenText.data() : body;
    const size_t sourceLen = anchor->hidden ? doc->hiddenText.size() : bodyLen;
    size_t start = std::min((size_t)anchor->start, sourceLen);
    size_t end = std::min((size_t)anchor->end, sourceLen);
    if (end < start + 20) {
        // The id is on a marker or an empty anchor: show its paragraph.
        while (start > 0 && source[start - 1] != '\n') --start;
        end = start;
        while (end < sourceLen && source[end] != '\n') ++end;
    }
    std::string note(source + start, end - start);
    // Drop the layout-only characters (object, soft hyphen, zero-width space).
    const char* const kInvisible[] = {"\xEF\xBF\xBC", "\xC2\xAD", "\xE2\x80\x8B"};
    for (const char* invisible : kInvisible) {
        for (size_t at = note.find(invisible); at != std::string::npos; at = note.find(invisible, at)) {
            note.erase(at, strlen(invisible));
        }
    }
    if (note.size() > 1500) {
        size_t cut = 1500;
        while (cut > 0 && (note[cut] & 0xC0) == 0x80) --cut;
        note = note.substr(0, cut) + "\xE2\x80\xA6";
    }
    while (!note.empty() && isspace((unsigned char)note.back())) note.pop_back();
    size_t lead = 0;
    while (lead < note.size() && isspace((unsigned char)note[lead])) ++lead;
    text = note.substr(lead);
    return !text.empty();
}

void EReaderApp::drawNotePopup() {
    const int panelH = notePanelHeight(m_noteText);
    const int top = H - panelH;
    fillRect(0, top, W, panelH, WHITE);
    fillRect(0, top, W, 2, BLACK);
    text("Note", MARGIN, top + 18, FONT_BODY, BLACK, true);
    const int textTop = top + NOTE_TEXT_TOP;
    const int maxLines = std::max(1, (noteCloseRect().y - 16 - textTop) / noteLineStep());
    textWrapped(m_noteText, MARGIN, textTop, W - 2 * MARGIN, FONT_SMALL + 4, INK, maxLines, 6);
    if (m_noteTarget.empty()) {
        button(Rect(MARGIN, noteCloseRect().y, W - 2 * MARGIN, noteCloseRect().h), "Close",
               ButtonStyle::SECONDARY, FONT_SMALL + 4);
    } else {
        button(noteCloseRect(), "Close", ButtonStyle::SECONDARY, FONT_SMALL + 4);
        button(noteOpenRect(), "Go to note", ButtonStyle::PRIMARY, FONT_SMALL + 4);
    }
}

void EReaderApp::handleNoteTouch(int x, int y) {
    if (!m_noteTarget.empty() && noteOpenRect().contains(x, y)) {
        const std::string target = m_noteTarget;
        m_noteText.clear();
        if (!jumpToTarget(target, true)) drawReading();
        return;
    }
    m_noteText.clear();
    drawReading(true);
}

void EReaderApp::drawImageViewer() {
    const int index = m_viewImage;
    UIFramework::performFullScreenDraw(framebuffer, [this, index]() {
        fillRect(0, 0, W, H, WHITE);
        if (index < 0 || index >= (int)m_doc.images.size()) return;
        const Rich::Image& image = m_doc.images[index];
        const int boxW = W - 20, boxH = H - 110;
        int iw = 0, ih = 0;
        bool drawn = false;
        if (BookCover::imageSize(m_epubParser, image.path, iw, ih) && iw > 0 && ih > 0) {
            const float scale = std::min(std::min((float)boxW / iw, (float)boxH / ih), 4.0f);
            const int w = std::max(1, (int)(iw * scale)), h = std::max(1, (int)(ih * scale));
            drawn = BookCover::drawBookImage(m_epubParser, image.path, framebuffer, (W - w) / 2,
                                             10 + (boxH - h) / 2, w, h);
        }
        if (!drawn) textCentered("This picture can't be shown", W / 2, H / 2 - 20, FONT_BODY, DARK, true);
        if (!image.alt.empty()) {
            textCentered(ellipsize(image.alt, W - 2 * MARGIN, FONT_SMALL + 4), W / 2, H - 92, FONT_SMALL + 4, INK);
        }
        textCentered("Tap to return to the book", W / 2, H - 50, FONT_SMALL + 4, MID);
    });
}
