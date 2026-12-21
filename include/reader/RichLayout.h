#pragma once

// Page layout for EPUB chapters converted by Rich::convertXhtml(): several
// Roboto faces and sizes, alignment and justification, kerning, indents,
// list markers, pictures, rules and links. Plain-text books keep using
// TypographyEngine.
//
// Pages are always laid out forward from a start offset, so a page start is
// all that is needed to redraw a page. Going back uses a map of page starts
// built from the beginning of the chapter (once, then cached), so paging
// backwards lands on the same pages as paging forwards.

#include "reader/RichText.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

class RichLayout {
public:
    struct Box {
        int x = 0, y = 0, w = 0, h = 0;
        int index = -1; // link index (links()) or image index (images())
    };

    // Pixel size of a picture (Document::images index), or false if it
    // can't be read. Called during layout; results are cached per document.
    std::function<bool(int image, int& w, int& h)> imageSize;
    // Draws a picture scaled into the box. False shows the alt text instead.
    std::function<bool(int image, int x, int y, int w, int h)> drawImage;

    // Loads the embedded faces (once). False if the regular face fails.
    static bool init();

    void setDocument(const char* text, size_t len, const Rich::Document* doc);
    // Text area in screen pixels; right and bottom are exclusive.
    void setPage(int left, int top, int right, int bottom);
    void setFontSize(float pixels);

    size_t nextPageStart(size_t start);
    size_t previousPageStart(size_t current);
    void render(size_t start, uint8_t* framebuffer);
    // Links and pictures on the page last rendered (screen coordinates).
    const std::vector<Box>& links() const { return m_links; }
    const std::vector<Box>& images() const { return m_images; }

    // Whole-chapter page numbers (lays out the rest of the chapter once).
    int pageCount();
    int pageIndex(size_t pos); // 0-based page containing pos

private:
    struct Line;
    const char* m_text = nullptr;
    size_t m_len = 0;
    const Rich::Document* m_doc = nullptr;
    int m_left = 20, m_top = 20, m_right = 520, m_bottom = 940;
    float m_fontPx = 28.0f;
    std::vector<size_t> m_pageMap; // known page starts from 0
    bool m_mapComplete = false;
    std::vector<int> m_imageW, m_imageH; // -1 = unknown, 0 = unreadable
    std::vector<Box> m_links, m_images;

    void resetMap();
    void extendMap(size_t target);
    size_t layoutPage(size_t start, uint8_t* framebuffer);
    bool breakLine(size_t pos, float maxWidth, bool pre, Line& line) const;
    void measureLine(Line& line) const;
    void drawLine(const Line& line, int x, int baseline, float extraPerSpace, uint8_t* framebuffer);
    float measureRange(size_t from, size_t to) const;
    int keepHeight(int blockIndex, size_t pos);
    bool imageBox(const Rich::Block& block, int& w, int& h);
    int blockLeft(const Rich::Block& b) const;
    int blockRight(const Rich::Block& b) const;
    int spacePx(int sixteenths) const { return (int)(sixteenths * m_fontPx / 16.0f + 0.5f); }
};
