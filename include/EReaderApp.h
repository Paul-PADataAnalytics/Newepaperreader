#pragma once

#include "Application.h"
#include "reader/FileBrowser.h"
#include "reader/TextReader.h"
#include "EpubParser.h"
#include "reader/LibraryCatalog.h"
#include "reader/RichText.h"
#include "ui/AppScreens.h"
#include <unordered_map>
#include <vector>
#include <string>
#include <cstdint>
#include <memory>

class EReaderApp : public Application {
public:
    EReaderApp() = default;
    virtual ~EReaderApp() = default;

    static void setReadingFontSize(float pt);
    static float getReadingFontSize();

    virtual void onCreate() override;
    virtual void onDestroy() override;

    virtual void draw() override;
    virtual void handleTouch(int x, int y) override;
    // Collects finished background cover decodes and draws them in place.
    virtual void update() override;
    virtual uint32_t msUntilUpdate() const override;
    virtual bool wantsSystemBack() const override { return m_state == STATE_LIB; }

    // True while a book page is actively displayed (STATE_READ), as opposed
    // to the library/file list view. Used by main.cpp to exempt active
    // reading from the 30s inactivity auto-lock timeout.
    bool isReadingBook() const { return m_state == STATE_READ; }

    // Fully-qualified runtime path of the book currently open for reading
    // (empty if none). Used by main.cpp to save a resume breadcrumb before
    // entering deep-sleep lock mode.
    const std::string& getCurrentBookPath() const { return m_currentBookPath; }
    const std::string& getCurrentBookTitle() const { return m_currentBookTitle; }
    const std::string& getCurrentBookAuthor() const { return m_currentBookAuthor; }

    // Formats "current page of pages total (percent) - Chapter XX" for the
    // sleep screen header when entering sleep while reading.
    std::string getReadingStatusLine();

    // Jumps directly into reading the book at the given runtime path,
    // skipping the library view - used to resume reading after a
    // deep-sleep wake, when the library may not have been scanned yet this
    // boot. Title/author are derived from the filename (same fallback
    // openBook() uses when a book isn't found in parsed library metadata).
    void resumeAtPath(const std::string& runtimePath);

    // Persists the exact current reading position to this book's bookmark
    // file immediately - called before entering deep-sleep lock mode so a
    // subsequent resume (which reloads via the saved bookmark) lands on the
    // precise page being read, regardless of how long ago the last
    // forward/back page turn happened to save one. No-op if not currently
    // reading a book.
    void saveCurrentPosition();

    // Persists the position, updates the home screen's "continue reading"
    // info, and ensures the open book's cover is extracted for the sleep screen.
    void prepareForSleep();

private:
    enum ReaderState {
        STATE_LIB,
        STATE_READ
    };

    struct LibraryItem {
        FileInfo file;
        std::string title;
        std::string author;
        int completionPercent;
        std::string coverId;
        uint8_t coverState; // BookCover::State
    };

    ReaderState m_state = STATE_LIB;
    std::vector<FileInfo> m_libraryFiles;
    std::vector<LibraryItem> m_parsedLibraryItems;
    // Cached per-book details (see LibraryCatalog), parallel to m_libraryFiles.
    std::vector<LibraryCatalog::Record> m_records;
    bool m_catalogDirty = false;
    bool m_libraryListComplete = true; // false after a partial/failed walk
    bool m_coverWorkBusy = false;
    uint32_t m_libraryRevision = 0;
    char* m_currentBookText = nullptr;
    size_t m_currentBookTextLen = 0;
    int m_currentReadingOffset = 0;
    std::vector<size_t> m_pageHistory;
    std::string m_currentBookPath = "";
    std::string m_currentBookTitle = "";
    std::string m_currentBookAuthor = "";
    int m_libraryPage = 0;
    static LibrarySort s_librarySort;
    bool m_menuOpen = false;

    std::vector<std::string> m_chapters;
    int m_currentChapterIndex = -1;
    bool loadChapter(int index);
    // Styles, pictures, links and anchors of the loaded EPUB chapter; its
    // text is m_currentBookText.
    Rich::Document m_doc;
    std::vector<std::pair<std::string, std::shared_ptr<Rich::StyleSheet>>> m_sheetCache;
    // Converts a spine item. False if it can't be read.
    bool convertChapter(int index, Rich::Document& doc, std::string& text);
    // EPUB chapters use RichLayout; text books use TypographyEngine.
    bool usesRichLayout() const { return !m_textReader.isOpen() && m_currentChapterIndex >= 0 && m_currentBookText; }
    // Next/previous spine item in reading order (skipping linear="no").
    int adjacentReadingChapter(int from, bool forward) const;

    // Following links inside the book. Each jump remembers where it came
    // from so "Back" can return there.
    struct ReadingPosition {
        int chapter = 0;
        int offset = 0;
    };
    std::vector<ReadingPosition> m_linkHistory;
    void followLink(int link);
    bool jumpToTarget(const std::string& target, bool remember);
    void goBackFromLink();
    // Footnote shown over the page (m_noteText non-empty).
    std::string m_noteText;
    std::string m_noteTarget;
    // Text of the footnote a link points to; `hidden` if it is an <aside>
    // footnote that isn't part of the reading flow.
    bool findNoteText(const std::string& target, std::string& text, bool& hidden);
    void drawNotePopup();
    void handleNoteTouch(int x, int y);
    // Picture shown full screen (index into m_doc.images, -1 = none).
    int m_viewImage = -1;
    void drawImageViewer();
    void migrateLegacyOffset(int& offset);
    bool m_chapterPopup = false; // the Contents screen is showing
    int m_chapterPage = 0;
    std::string m_chapterError;

    // Table of contents of the open book, built on first use and cached
    // until another book is opened (see EReaderContents.cpp). EPUB entries
    // point at a spine item plus an offset into its stripped text; text-book
    // entries point at a byte offset in the file (chapter is always 0).
    struct ContentsEntry {
        std::string title;
        std::string fragment; // EPUB anchor still to be resolved to an offset
        int chapter = 0;
        int offset = 0;       // -1 = EPUB anchor not resolved yet
        int depth = 0;
    };
    std::vector<ContentsEntry> m_contents;
    bool m_contentsLoaded = false;
    // EPUB with no usable TOC: one entry per spine item, titled lazily.
    bool m_contentsFromSpine = false;
    int m_gotoPercent = 0;

    void ensureContents();
    void buildTextContents();
    const std::string& contentsTitle(int index);
    std::string epubHeadingTitle(int chapter);
    void resolveContentsAnchors();
    void resolveCurrentChapterAnchors();
    uint64_t contentsKey(int index) const;
    uint64_t currentPositionKey() const;
    // Entry containing the current page (-1 if before the first entry).
    int currentContentsEntry();
    // Previous/next chapter target from the current page, or -1. Text
    // books whose headings haven't been scanned yet report -2 (unknown).
    int adjacentContentsEntry(bool forward);
    bool goToAdjacentChapter(bool forward);
    bool jumpToContentsEntry(int index);
    bool jumpToTextPosition(size_t pos);
    bool jumpToPercent(int percent);
    void finishJump();
    void loadTextChunk();
    std::string currentChapterLabel();
    void openContents();
    void drawContents();
    void drawGotoPanel();
    void handleContentsTouch(int x, int y);
    int contentsListTop() const;
    int contentsRowsPerPage() const;
    static std::string htmlToText(const char* html, size_t len);

    FileBrowser m_fileBrowser;
    EpubParser m_epubParser;
    TextReader m_textReader;

    static float s_readingFontSize;

    void prepareTypographyForReading();
    void restoreTypographyDefaults();
    // Whole-book progress 0..1 (chapter-aware for EPUB).
    float currentProgress() const;
    void rememberLastBook();
    void leaveReading();
    void turnPage(bool forward);
    void drawReadingMenu();
    int libraryRowsPerPage() const;
    void updateLibraryItems();
    void rescanLibraryNow();
    // Full recursive SD scan - only called when a cached index isn't usable
    // (see AppStorage::loadLibraryIndex). Populates m_libraryFiles, collects
    // the .bmk bookmark files it saw, and persists the book list so most
    // future launches can skip the walk entirely.
    void rescanLibraryFromDisk(std::unordered_map<std::string, FileInfo>& bookmarkFiles);
    // Brings m_records up to date for m_libraryFiles (parsing only new or
    // changed EPUBs, reading only changed bookmarks), then rebuilds the items.
    void syncLibraryCatalog(const std::unordered_map<std::string, FileInfo>* bookmarkFiles,
                            const std::string& refreshBookmarkFor);
    // Rebuilds m_parsedLibraryItems (titles/authors/progress %) from
    // m_records and re-sorts. Called after returning from a book: only that
    // book's bookmark is re-read.
    void rebuildParsedLibraryItems();
    void buildLibraryItems();
    // Cover thumbnail (or a placeholder) for one library row.
    void drawLibraryCover(const LibraryItem& item, int x, int y);
    // Queues background decodes for covers on the current page not yet cached.
    void requestVisibleCovers();
    // Ensures the open book's cover (used by the sleep screen) is cached.
    void requestCurrentBookCover();
    void sortLibraryItems();
    void drawLibrary();
    // quick = flash-free page-turn refresh (falls back to a full refresh
    // every SystemSettings::fullRefreshEvery pages).
    void drawReading(bool quick = false);
    int m_turnsSinceFullRefresh = 0;
    void openBook(int index);
    // Shared tail of openBook()/resumeAtPath(): loads the book at `path`
    // (m_currentBookTitle/m_currentBookAuthor must already be set by the
    // caller), restores its saved bookmark offset, and enters STATE_READ.
    void openBookAtRuntimePath(const std::string& path);
    // "Opening library..." card text, updated in place (fast partial refresh).
    void updateOpeningLibraryScreen(const std::string& detail);
    // Immediate "please wait" feedback shown the instant the app is entered,
    // before any SD card work (font load skip-check, cache load, per-book
    // bookmark reads) has a chance to run - see onCreate(). Uses a fast
    // partial update, not a full-screen draw, so it never adds a second
    // slow e-ink refresh cycle on top of the one drawLibrary() already does.
    void drawOpeningLibraryScreen();
};
