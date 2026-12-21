#pragma once

// A chapter of an EPUB converted for display: plain UTF-8 text plus side
// tables describing how to lay it out. The text itself stays plain (no
// control codes), so byte offsets into it - bookmarks, contents entries,
// page starts - keep working exactly as they did for unstyled text.
//
// Text conventions:
//  - '\n' ends a line. A line that starts at a Block's offset begins a new
//    block (paragraph, heading, list item...); any other line is a forced
//    line break (<br>) inside the block before it.
//  - Pictures and horizontal rules are blocks of their own whose text is a
//    single U+FFFC (object replacement character).
//  - U+00AD (soft hyphen), U+200B (zero-width space) and U+00A0 (no-break
//    space) are kept and handled by the layout.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Rich {

// Inline style flags (Run::flags).
enum : uint16_t {
    STYLE_BOLD = 1 << 0,
    STYLE_ITALIC = 1 << 1,
    STYLE_UNDERLINE = 1 << 2,
    STYLE_STRIKE = 1 << 3,
    STYLE_SMALL_CAPS = 1 << 4,
    STYLE_SUPER = 1 << 5,
    STYLE_SUB = 1 << 6,
};

// Text size is stored in sixteenths of the reader's chosen size.
constexpr uint8_t SIZE_NORMAL = 16;

// Style of the text from `offset` up to the next run.
struct Run {
    uint32_t offset = 0;
    uint16_t flags = 0;
    uint8_t size = SIZE_NORMAL;
    int16_t link = -1; // index into Document::links, -1 = not a link
};

enum class BlockKind : uint8_t { TEXT, IMAGE, RULE };
enum class Align : uint8_t { LEFT, CENTER, RIGHT, JUSTIFY };

// Block flags.
enum : uint8_t {
    BLOCK_PRE = 1 << 0,               // keep spaces; don't drop them at wraps
    BLOCK_PAGE_BREAK_BEFORE = 1 << 1, // start on a fresh page
    BLOCK_KEEP_WITH_NEXT = 1 << 2,    // headings: never last on a page
};

// Lengths are in sixteenths of an em of the reader's chosen size.
struct Block {
    uint32_t offset = 0;
    BlockKind kind = BlockKind::TEXT;
    Align align = Align::LEFT;
    uint8_t flags = 0;
    uint8_t markerLen = 0;    // bytes of list marker ("1. ") hung left of the text
    int16_t indentLeft = 0;
    int16_t indentRight = 0;
    int16_t firstIndent = 0;  // extra indent of the block's first line
    uint16_t spaceBefore = 0; // collapsed margins above the block
    int16_t image = -1;       // index into Document::images (IMAGE blocks)
};

struct Link {
    // Archive path of the target file, plus "#fragment" if it has one.
    // External (web, mail) links are not recorded at all.
    std::string target;
    bool noteRef = false; // epub:type="noteref" or a link inside <sup>
};

struct Image {
    std::string path; // archive path
    std::string alt;
};

// Element with an id. `end` is where its text ends, so a footnote can be
// shown on its own. Hidden anchors (asides marked as footnotes, which are
// left out of the reading flow) refer to Document::hiddenText instead.
struct Anchor {
    std::string id;
    uint32_t start = 0;
    uint32_t end = 0;
    bool hidden = false;
    bool note = false; // epub:type footnote/endnote/note, role doc-*note
};

struct Document {
    std::vector<Run> runs;     // sorted by offset; the first is at 0
    std::vector<Block> blocks; // sorted by offset
    std::vector<Link> links;
    std::vector<Image> images;
    std::vector<Anchor> anchors;
    std::string hiddenText;

    void clear();
    // Index of the run/block in effect at `offset` (-1 if none).
    int runAt(size_t offset) const;
    int blockAt(size_t offset) const;
    const Anchor* findAnchor(const std::string& id) const;
};

// ---------------------------------------------------------------------------
// CSS
// ---------------------------------------------------------------------------

// The small subset of CSS an e-reader with one font family can honour:
// font-style/weight, text-align, text-indent, margins, display:none,
// page breaks, small caps, vertical-align, text-decoration, text-transform,
// font-size, white-space and list-style-type.
class StyleSheet {
public:
    StyleSheet();
    ~StyleSheet();
    StyleSheet(const StyleSheet&) = delete;
    StyleSheet& operator=(const StyleSheet&) = delete;

    // Adds the rules of a stylesheet. `order` continues across calls, so
    // later sheets win ties like they do in a browser.
    void parse(const char* css, size_t len);
    void parse(const std::string& css) { parse(css.data(), css.size()); }
    size_t ruleCount() const;

    struct Impl;
    Impl* impl() const { return m_impl; }

private:
    Impl* m_impl;
};

// ---------------------------------------------------------------------------
// XHTML -> Document
// ---------------------------------------------------------------------------

struct ConvertOptions {
    // Archive path of the chapter: links, images and stylesheets are
    // resolved against it.
    std::string chapterPath;
    // Returns the contents of another archive file (linked stylesheets),
    // or false. May be empty: linked stylesheets are then ignored.
    std::function<bool(const std::string& path, std::string& out)> loadFile;
    // Parsed stylesheets, reused across chapters (keyed by archive path).
    // May be null.
    std::vector<std::pair<std::string, std::shared_ptr<StyleSheet>>>* sheetCache = nullptr;
    // Ignore the book's CSS and use only the built-in defaults.
    bool ignoreBookStyles = false;
    // Plain text only (titles): pictures become their alt text and no
    // tables other than the text are filled.
    bool plainText = false;
};

// Converts one XHTML document. Never fails: anything unparseable is
// skipped. Accepts UTF-8 (with or without BOM) and UTF-16 input.
std::string convertXhtml(const char* html, size_t len, const ConvertOptions& options, Document& doc);

// Decodes an HTML entity name or "#123"/"#x7B" reference (without & and ;)
// to UTF-8. Empty if unknown.
std::string decodeEntity(const std::string& entity);
void appendUtf8(std::string& out, uint32_t cp);
// Next code point of UTF-8 text at text[i], advancing i (invalid bytes
// decode as U+FFFD, one byte at a time).
uint32_t nextCodepoint(const char* text, size_t len, size_t& i);
// Simple case mapping for Latin, Greek and Cyrillic.
uint32_t toUpper(uint32_t cp);
uint32_t toLower(uint32_t cp);

// Resolves an href against the archive path of the file containing it.
// Keeps the "#fragment"; returns "" for external (scheme) links.
std::string resolveHref(const std::string& fromFile, const std::string& href);

} // namespace Rich
