#include "reader/RichLayout.h"

#include "DisplayHAL.h"
#include "embedded_font.h"
#include "stb_truetype.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#ifndef NATIVE_TESTING
#include <Arduino.h>
#endif

using namespace Rich;

namespace {

// Faces: bit 0 = italic, bit 1 = bold.
constexpr int kFaces = 4;
stbtt_fontinfo s_faces[kFaces];
bool s_faceOk[kFaces] = {false, false, false, false};
bool s_initialised = false;
// Vertical metrics of the regular face, in font units. The styled faces
// declare different ascents, so every face is scaled by em size and lines
// use the regular face's metrics - otherwise bold text would come out
// bigger than regular text of the same size.
int s_ascent = 2146;
int s_descent = -555;
int s_unitsPerEm = 2048;

constexpr uint8_t kBlack = 0;

void* allocGlyph(size_t bytes) {
#ifndef NATIVE_TESTING
    void* p = ps_malloc(bytes);
    return p ? p : malloc(bytes);
#else
    return malloc(bytes);
#endif
}

float emPixels(float px) {
    // px is the "pixel height" (ascent - descent) of the regular face, the
    // same convention TypographyEngine uses for the reading size.
    return px * (float)s_unitsPerEm / (float)(s_ascent - s_descent);
}

float scaleFor(int face, float px) { return stbtt_ScaleForMappingEmToPixels(&s_faces[face], emPixels(px)); }

// --- Caches ----------------------------------------------------------------

struct MetricEntry {
    uint32_t key = 0xFFFFFFFFu;
    int glyph = 0;
    int advance = 0;
};
// The caches live in PSRAM (allocated by init()): internal RAM is scarce.
constexpr size_t kMetricEntries = 4096;
MetricEntry* s_metrics = nullptr;

const MetricEntry& metric(int face, uint32_t cp) {
    const uint32_t key = ((uint32_t)face << 24) | (cp & 0xFFFFFF);
    MetricEntry& e = s_metrics[((key * 2654435761u) >> 20) & (kMetricEntries - 1)];
    if (e.key != key) {
        e.key = key;
        e.glyph = stbtt_FindGlyphIndex(&s_faces[face], (int)cp);
        int lsb = 0;
        stbtt_GetGlyphHMetrics(&s_faces[face], e.glyph, &e.advance, &lsb);
    }
    return e;
}

struct KernEntry {
    uint32_t a = 0xFFFFFFFFu;
    uint32_t b = 0;
    int kern = 0;
};
constexpr size_t kKernEntries = 2048;
KernEntry* s_kerning = nullptr;

int kerning(int face, int g1, int g2) {
    const uint32_t a = ((uint32_t)face << 16) | (uint32_t)g1;
    const uint32_t b = (uint32_t)g2;
    KernEntry& e = s_kerning[(((a * 31u + b) * 2654435761u) >> 21) & (kKernEntries - 1)];
    if (e.a != a || e.b != b) {
        e.a = a;
        e.b = b;
        e.kern = stbtt_GetGlyphKernAdvance(&s_faces[face], g1, g2);
    }
    return e.kern;
}

struct BitmapEntry {
    uint32_t key = 0xFFFFFFFFu;
    int sizeKey = -1;
    uint8_t* bitmap = nullptr;
    int x0 = 0, y0 = 0, w = 0, h = 0;
    uint32_t stamp = 0;
};
constexpr int kBitmapSets = 64;
constexpr int kBitmapWays = 4;
typedef BitmapEntry BitmapSet[kBitmapWays];
BitmapSet* s_bitmaps = nullptr;
uint32_t s_bitmapStamp = 0;

const BitmapEntry& glyphBitmap(int face, int glyph, float px) {
    const uint32_t key = ((uint32_t)face << 24) | (uint32_t)glyph;
    const int sizeKey = (int)(px * 4.0f + 0.5f);
    BitmapEntry* set = s_bitmaps[((key * 2654435761u) ^ (uint32_t)sizeKey * 40503u) & (kBitmapSets - 1)];
    int victim = 0;
    uint32_t oldest = 0xFFFFFFFFu;
    for (int w = 0; w < kBitmapWays; ++w) {
        if (set[w].key == key && set[w].sizeKey == sizeKey) {
            set[w].stamp = ++s_bitmapStamp;
            return set[w];
        }
        if (set[w].stamp < oldest) {
            oldest = set[w].stamp;
            victim = w;
        }
    }
    BitmapEntry& e = set[victim];
    free(e.bitmap);
    e.bitmap = nullptr;
    e.key = key;
    e.sizeKey = sizeKey;
    e.stamp = ++s_bitmapStamp;
    const float scale = scaleFor(face, px);
    int x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(&s_faces[face], glyph, scale, scale, &e.x0, &e.y0, &x1, &y1);
    e.w = x1 - e.x0;
    e.h = y1 - e.y0;
    if (e.w > 0 && e.h > 0 && e.w < 1024 && e.h < 1024) {
        e.bitmap = (uint8_t*)allocGlyph((size_t)e.w * e.h);
        if (e.bitmap) stbtt_MakeGlyphBitmap(&s_faces[face], e.bitmap, e.w, e.h, e.w, scale, scale, glyph);
    } else {
        e.w = e.h = 0;
    }
    return e;
}

// --- Shaping ---------------------------------------------------------------

struct Shaped {
    int face = 0;
    int glyph = 0;
    float px = 0.0f;
    float advance = 0.0f;
    int shift = 0; // baseline shift in pixels (+ = down)
};

Shaped shape(uint32_t cp, const Run& run, float fontPx) {
    Shaped s;
    s.face = ((run.flags & STYLE_BOLD) ? 2 : 0) | ((run.flags & STYLE_ITALIC) ? 1 : 0);
    if (!s_faceOk[s.face]) s.face = 0;
    s.px = fontPx * run.size / (float)SIZE_NORMAL;
    if (run.flags & STYLE_SUPER) s.shift = -(int)(0.48f * s.px + 0.5f);
    else if (run.flags & STYLE_SUB) s.shift = (int)(0.28f * s.px + 0.5f);
    if (cp == 0xA0) cp = ' ';
    if (run.flags & STYLE_SMALL_CAPS) {
        const uint32_t upper = toUpper(cp);
        if (upper != cp) {
            cp = upper;
            s.px *= 0.78f;
        }
    }
    const MetricEntry* m = &metric(s.face, cp);
    if (m->glyph == 0 && s.face != 0) {
        const MetricEntry& regular = metric(0, cp);
        if (regular.glyph != 0) {
            s.face = 0;
            m = &regular;
        }
    }
    s.glyph = m->glyph;
    s.advance = m->advance * scaleFor(s.face, s.px);
    return s;
}

void drawFallbackText(const std::string& text, int x, int y, int w, int h,
                      float fontPx, uint8_t* fb) {
    if (!s_initialised || text.empty() || w <= 0 || h <= 0) return;
    Run run;
    const float lineH = fontPx * 1.2f;
    float cx = (float)x;
    float baseline = y + (lineH * 0.85f);
    const int screenW = DisplayHAL::getWidth();
    const int screenH = DisplayHAL::getHeight();
    for (size_t i = 0; i < text.size();) {
        const uint32_t cp = nextCodepoint(text.data(), text.size(), i);
        if (cp == '\n') {
            cx = (float)x;
            baseline += lineH;
        } else {
            const Shaped g = shape(cp, run, fontPx);
            if (cx + g.advance > x + w && cx > x) {
                cx = (float)x;
                baseline += lineH;
            }
            if (baseline > y + h) break;
            const BitmapEntry& b = glyphBitmap(g.face, g.glyph, g.px);
            if (b.bitmap) {
                for (int r = 0; r < b.h; ++r) {
                    const int py = (int)(baseline + g.shift) + b.y0 + r;
                    if (py < y || py >= y + h || py < 0 || py >= screenH) continue;
                    const uint8_t* row = b.bitmap + (size_t)r * b.w;
                    for (int c = 0; c < b.w; ++c) {
                        const int px = (int)(cx + 0.5f) + b.x0 + c;
                        if (px < x || px >= x + w || px < 0 || px >= screenW || row[c] == 0) continue;
                        DisplayHAL::setPixel(px, py, kBlack, fb);
                    }
                }
            }
            cx += g.advance;
        }
    }
}

// Walks the runs forward as offsets increase.
class RunCursor {
public:
    RunCursor(const Document* doc, size_t offset) : m_doc(doc) {
        m_index = doc ? doc->runAt(offset) : -1;
    }
    const Run& at(size_t offset) {
        if (!m_doc || m_doc->runs.empty()) return m_default;
        if (m_index < 0) m_index = 0;
        while (m_index + 1 < (int)m_doc->runs.size() && m_doc->runs[m_index + 1].offset <= offset) ++m_index;
        return m_doc->runs[m_index];
    }

private:
    const Document* m_doc;
    int m_index;
    Run m_default;
};

bool isBreakingDash(uint32_t cp) { return cp == '-' || cp == 0x2010 || cp == 0x2013 || cp == 0x2014; }

const Block& defaultBlock() {
    static Block b;
    return b;
}

} // namespace

struct RichLayout::Line {
    size_t start = 0;
    size_t end = 0;  // end of the visible text
    size_t next = 0; // start of the following line
    float width = 0.0f;
    int spaces = 0;
    bool hyphen = false;  // broken at a soft hyphen: draw a '-'
    bool hardEnd = false; // ended by a line break or the end of the text
    int ascent = 0;
    int descent = 0;
    int gap = 0;
    int height() const { return ascent + descent + gap; }
};

template <typename T>
static T* allocArray(size_t count) {
    T* p = static_cast<T*>(allocGlyph(sizeof(T) * count));
    if (p) {
        for (size_t i = 0; i < count; ++i) new (&p[i]) T();
    }
    return p;
}

bool RichLayout::init() {
    if (s_initialised) return s_faceOk[0];
    if (!s_metrics) s_metrics = allocArray<MetricEntry>(kMetricEntries);
    if (!s_kerning) s_kerning = allocArray<KernEntry>(kKernEntries);
    if (!s_bitmaps) {
        s_bitmaps = static_cast<BitmapSet*>(allocGlyph(sizeof(BitmapSet) * kBitmapSets));
    }
    if (s_bitmaps && !s_initialised) {
        for (int set = 0; set < kBitmapSets; ++set) {
            for (int way = 0; way < kBitmapWays; ++way) new (&s_bitmaps[set][way]) BitmapEntry();
        }
    }
    if (!s_metrics || !s_kerning || !s_bitmaps) return false;
    s_initialised = true;
    const unsigned char* data[kFaces] = {data_Roboto_Regular_ttf, data_Roboto_Italic_ttf, data_Roboto_Bold_ttf,
                                         data_Roboto_BoldItalic_ttf};
    for (int i = 0; i < kFaces; ++i) {
        s_faceOk[i] = stbtt_InitFont(&s_faces[i], data[i], stbtt_GetFontOffsetForIndex(data[i], 0)) != 0;
    }
    if (s_faceOk[0]) {
        int lineGap = 0;
        stbtt_GetFontVMetrics(&s_faces[0], &s_ascent, &s_descent, &lineGap);
        const unsigned char* head = s_faces[0].data + s_faces[0].head;
        s_unitsPerEm = (head[18] << 8) | head[19];
        if (s_unitsPerEm <= 0 || s_ascent <= s_descent) {
            s_unitsPerEm = 2048;
            s_ascent = 2146;
            s_descent = -555;
        }
    }
    return s_faceOk[0];
}

void RichLayout::setDocument(const char* text, size_t len, const Document* doc) {
    init();
    m_text = text;
    m_len = text ? len : 0;
    m_doc = doc;
    const size_t images = doc ? doc->images.size() : 0;
    m_imageW.assign(images, -1);
    m_imageH.assign(images, -1);
    m_links.clear();
    m_images.clear();
    resetMap();
}

void RichLayout::setPage(int left, int top, int right, int bottom) {
    if (left == m_left && top == m_top && right == m_right && bottom == m_bottom) return;
    m_left = left;
    m_top = top;
    m_right = right;
    m_bottom = bottom;
    resetMap();
}

void RichLayout::setFontSize(float pixels) {
    if (pixels == m_fontPx) return;
    m_fontPx = pixels;
    resetMap();
}

void RichLayout::resetMap() {
    m_pageMap.clear();
    m_mapComplete = false;
}

int RichLayout::blockLeft(const Block& b) const {
    const int left = m_left + spacePx(b.indentLeft);
    const int right = m_right - spacePx(b.indentRight);
    // Never let deep nesting squeeze the text to nothing.
    return right - left < (int)(m_fontPx * 6) ? m_left : left;
}

int RichLayout::blockRight(const Block& b) const {
    const int left = m_left + spacePx(b.indentLeft);
    const int right = m_right - spacePx(b.indentRight);
    return right - left < (int)(m_fontPx * 6) ? m_right : right;
}

float RichLayout::measureRange(size_t from, size_t to) const {
    RunCursor runs(m_doc, from);
    float width = 0.0f;
    int prevFace = -1, prevGlyph = 0;
    float prevPx = 0.0f;
    size_t i = from;
    while (i < to && i < m_len) {
        const size_t at = i;
        const uint32_t cp = nextCodepoint(m_text, m_len, i);
        const Shaped g = shape(cp, runs.at(at), m_fontPx);
        if (prevGlyph && g.face == prevFace && g.px == prevPx && g.glyph) {
            width += kerning(g.face, prevGlyph, g.glyph) * scaleFor(g.face, g.px);
        }
        width += g.advance;
        prevFace = g.face;
        prevGlyph = cp == ' ' ? 0 : g.glyph;
        prevPx = g.px;
    }
    return width;
}

bool RichLayout::breakLine(size_t pos, float maxWidth, bool pre, Line& line) const {
    line = Line();
    line.start = pos;
    RunCursor runs(m_doc, pos);
    struct Break {
        bool ok = false;
        size_t end = 0, next = 0;
        float width = 0.0f;
        int spaces = 0;
        bool hyphen = false;
    } brk;
    float width = 0.0f;
    int spaces = 0;
    int prevFace = -1, prevGlyph = 0;
    float prevPx = 0.0f;
    size_t i = pos;
    while (i < m_len) {
        const size_t at = i;
        const uint32_t cp = nextCodepoint(m_text, m_len, i);
        if (cp == '\n') {
            line.end = at;
            line.next = i;
            line.width = width;
            line.spaces = spaces;
            line.hardEnd = true;
            return true;
        }
        const Run& run = runs.at(at);
        if (cp == ' ') {
            brk.ok = true;
            brk.end = at;
            brk.width = width;
            brk.spaces = spaces;
            brk.hyphen = false;
            size_t next = i;
            if (!pre) {
                while (next < m_len && m_text[next] == ' ') ++next;
            }
            brk.next = next;
            width += shape(' ', run, m_fontPx).advance;
            ++spaces;
            prevGlyph = 0;
            continue;
        }
        if (cp == 0x200B || cp == 0xFFFC) {
            if (cp == 0x200B) {
                brk.ok = true;
                brk.end = at;
                brk.next = i;
                brk.width = width;
                brk.spaces = spaces;
                brk.hyphen = false;
            }
            continue;
        }
        if (cp == 0xAD) {
            const float hyphen = shape('-', run, m_fontPx).advance;
            if (width + hyphen <= maxWidth) {
                brk.ok = true;
                brk.end = at;
                brk.next = i;
                brk.width = width + hyphen;
                brk.spaces = spaces;
                brk.hyphen = true;
            }
            continue;
        }
        const Shaped g = shape(cp, run, m_fontPx);
        float kern = 0.0f;
        if (prevGlyph && g.face == prevFace && g.px == prevPx && g.glyph) {
            kern = kerning(g.face, prevGlyph, g.glyph) * scaleFor(g.face, g.px);
        }
        if (width + kern + g.advance > maxWidth && at > pos) {
            if (brk.ok) {
                line.end = brk.end;
                line.next = brk.next;
                line.width = brk.width;
                line.spaces = brk.spaces;
                line.hyphen = brk.hyphen;
            } else {
                line.end = at;
                line.next = at;
                line.width = width;
                line.spaces = spaces;
            }
            return true;
        }
        width += kern + g.advance;
        prevFace = g.face;
        prevGlyph = g.glyph;
        prevPx = g.px;
        if (isBreakingDash(cp) && i < m_len && m_text[i] != ' ' && m_text[i] != '\n') {
            brk.ok = true;
            brk.end = i;
            brk.next = i;
            brk.width = width;
            brk.spaces = spaces;
            brk.hyphen = false;
        }
    }
    line.end = m_len;
    line.next = m_len;
    line.width = width;
    line.spaces = spaces;
    line.hardEnd = true;
    return true;
}

void RichLayout::measureLine(Line& line) const {
    RunCursor runs(m_doc, line.start);
    const float unitsToPx = 1.0f / (float)(s_ascent - s_descent);
    float maxPx = 0.0f;
    int ascent = 0, descent = 0;
    auto include = [&](const Run& run) {
        const Shaped g = shape('x', run, m_fontPx);
        const float px = m_fontPx * run.size / (float)SIZE_NORMAL;
        if (!(run.flags & (STYLE_SUPER | STYLE_SUB)) || maxPx == 0.0f) maxPx = std::max(maxPx, px);
        ascent = std::max(ascent, (int)std::ceil(s_ascent * unitsToPx * px) - g.shift);
        descent = std::max(descent, (int)std::ceil(-s_descent * unitsToPx * px) + g.shift);
    };
    include(runs.at(line.start));
    if (m_doc) {
        int r = m_doc->runAt(line.start);
        for (++r; r >= 0 && r < (int)m_doc->runs.size() && m_doc->runs[r].offset < line.end; ++r) {
            include(m_doc->runs[r]);
        }
    }
    line.ascent = ascent;
    line.descent = descent;
    line.gap = std::max(2, (int)(maxPx * 0.18f + 0.5f));
}

void RichLayout::drawLine(const Line& line, int startX, int baseline, float extraPerSpace, uint8_t* fb) {
    RunCursor runs(m_doc, line.start);
    float x = (float)startX;
    int prevFace = -1, prevGlyph = 0;
    float prevPx = 0.0f;
    const int screenW = DisplayHAL::getWidth();
    const int screenH = DisplayHAL::getHeight();
    const int lineTop = baseline - line.ascent;
    Box linkBox;
    auto flushLink = [&]() {
        if (linkBox.index >= 0 && linkBox.w > 0) m_links.push_back(linkBox);
        linkBox = Box();
    };
    auto decorate = [&](const Run& run, float from, float to, float px) {
        const int x0 = (int)from, x1 = (int)(to + 0.5f);
        const int thickness = std::max(1, (int)(px / 16.0f));
        if ((run.flags & STYLE_UNDERLINE) || run.link >= 0) {
            const int y = baseline + std::max(2, (int)(px * 0.1f));
            for (int t = 0; t < thickness; ++t) {
                for (int xx = x0; xx < x1; ++xx) DisplayHAL::setPixel(xx, y + t, kBlack, fb);
            }
        }
        if (run.flags & STYLE_STRIKE) {
            const int y = baseline - (int)(px * 0.28f);
            for (int t = 0; t < thickness; ++t) {
                for (int xx = x0; xx < x1; ++xx) DisplayHAL::setPixel(xx, y + t, kBlack, fb);
            }
        }
        if (run.link >= 0) {
            if (linkBox.index != run.link || (int)from > linkBox.x + linkBox.w + 2) {
                flushLink();
                linkBox.index = run.link;
                linkBox.x = x0;
                linkBox.y = lineTop;
                linkBox.h = line.height();
            }
            linkBox.w = x1 - linkBox.x;
        } else {
            flushLink();
        }
    };
    auto drawGlyph = [&](const Shaped& g, int gx, int gy) {
        if (g.glyph == 0) {
            const int w = std::max(4, (int)(g.px * 0.4f)), h = (int)(g.px * 0.7f);
            for (int yy = 0; yy < h; ++yy) {
                for (int xx = 0; xx < w; ++xx) {
                    if (xx == 0 || yy == 0 || xx == w - 1 || yy == h - 1) DisplayHAL::setPixel(gx + xx + 1, gy - h + yy, kBlack, fb);
                }
            }
            return;
        }
        const BitmapEntry& b = glyphBitmap(g.face, g.glyph, g.px);
        if (!b.bitmap) return;
        for (int r = 0; r < b.h; ++r) {
            const int py = gy + b.y0 + r;
            if (py < 0 || py >= screenH) continue;
            const uint8_t* row = b.bitmap + (size_t)r * b.w;
            for (int c = 0; c < b.w; ++c) {
                const uint8_t alpha = row[c];
                if (!alpha) continue;
                const int px = gx + b.x0 + c;
                if (px < 0 || px >= screenW) continue;
                if (alpha == 255) {
                    DisplayHAL::setPixel(px, py, kBlack, fb);
                } else {
                    const uint8_t bg = DisplayHAL::getPixel(px, py, fb);
                    DisplayHAL::setPixel(px, py, (uint8_t)((kBlack * alpha + bg * (255 - alpha)) / 255), fb);
                }
            }
        }
    };

    size_t i = line.start;
    Run lastRun;
    while (i < line.end) {
        const size_t at = i;
        const uint32_t cp = nextCodepoint(m_text, m_len, i);
        if (cp == 0x200B || cp == 0xAD || cp == 0xFFFC || cp == '\n') continue;
        const Run& run = runs.at(at);
        lastRun = run;
        const Shaped g = shape(cp, run, m_fontPx);
        if (cp == ' ') {
            const float next = x + g.advance + extraPerSpace;
            decorate(run, x, next, g.px);
            x = next;
            prevGlyph = 0;
            continue;
        }
        if (prevGlyph && g.face == prevFace && g.px == prevPx && g.glyph) {
            x += kerning(g.face, prevGlyph, g.glyph) * scaleFor(g.face, g.px);
        }
        drawGlyph(g, (int)(x + 0.5f), baseline + g.shift);
        decorate(run, x, x + g.advance, g.px);
        x += g.advance;
        prevFace = g.face;
        prevGlyph = g.glyph;
        prevPx = g.px;
    }
    if (line.hyphen) {
        const Shaped g = shape('-', lastRun, m_fontPx);
        drawGlyph(g, (int)(x + 0.5f), baseline + g.shift);
    }
    flushLink();
}

bool RichLayout::imageBox(const Block& block, int& w, int& h) {
    const int availW = blockRight(block) - blockLeft(block);
    const int availH = m_bottom - m_top;
    const int index = block.image;
    if (index < 0 || index >= (int)m_imageW.size()) {
        w = availW * 3 / 5;
        h = (int)(m_fontPx * 3);
        return false;
    }
    if (m_imageW[index] < 0) {
        int iw = 0, ih = 0;
        if (imageSize && imageSize(index, iw, ih) && iw > 0 && ih > 0) {
            m_imageW[index] = iw;
            m_imageH[index] = ih;
        } else {
            m_imageW[index] = m_imageH[index] = 0;
        }
    }
    if (m_imageW[index] == 0) {
        w = availW * 3 / 5;
        h = (int)(m_fontPx * 3);
        return false;
    }
    const float scale = std::min(std::min((float)availW / m_imageW[index], (float)availH / m_imageH[index]), 1.5f);
    w = std::max(1, (int)(m_imageW[index] * scale));
    h = std::max(1, (int)(m_imageH[index] * scale));
    return true;
}

// Height of a "keep with next" block (a heading) plus the first line of the
// block after it, measured from `pos`.
int RichLayout::keepHeight(int blockIndex, size_t pos) {
    const size_t blockEnd = blockIndex + 1 < (int)m_doc->blocks.size() ? m_doc->blocks[blockIndex + 1].offset : m_len;
    const Block& b = m_doc->blocks[blockIndex];
    int total = 0;
    size_t p = pos;
    for (int guard = 0; p < blockEnd && p < m_len && guard < 32; ++guard) {
        Line line;
        const bool first = p == b.offset;
        const int left = blockLeft(b);
        const float x0 = first ? std::max((float)m_left, left + (float)spacePx(b.firstIndent)) : (float)left;
        breakLine(p, blockRight(b) - x0, (b.flags & BLOCK_PRE) != 0, line);
        measureLine(line);
        total += line.height();
        if (line.next <= p) break;
        p = line.next;
    }
    if (blockIndex + 1 < (int)m_doc->blocks.size() && blockEnd < m_len) {
        const Block& next = m_doc->blocks[blockIndex + 1];
        total += spacePx(next.spaceBefore);
        if (next.kind == BlockKind::IMAGE) {
            int w = 0, h = 0;
            imageBox(next, w, h);
            total += std::min(h, (int)(m_fontPx * 4));
        } else if (next.kind == BlockKind::RULE) {
            total += (int)m_fontPx;
        } else {
            Line line;
            breakLine(next.offset, blockRight(next) - blockLeft(next), (next.flags & BLOCK_PRE) != 0, line);
            measureLine(line);
            total += line.height();
        }
    }
    return total;
}

size_t RichLayout::layoutPage(size_t start, uint8_t* fb) {
    if (!m_text || !init()) return m_len;
    size_t pos = std::min(start, m_len);
    if (pos < m_len && m_text[pos] == '\n') ++pos;
    int y = m_top;
    bool firstOnPage = true;
    while (pos < m_len) {
        const int bi = m_doc ? m_doc->blockAt(pos) : -1;
        const Block& b = bi >= 0 ? m_doc->blocks[bi] : defaultBlock();
        const bool blockStart = bi >= 0 && pos == b.offset;
        const int space = (blockStart && !firstOnPage) ? spacePx(b.spaceBefore) : 0;
        if (blockStart && !firstOnPage && (b.flags & BLOCK_PAGE_BREAK_BEFORE)) return pos;

        if (b.kind != BlockKind::TEXT && bi >= 0) {
            int w = 0, h = 0;
            const bool known = b.kind == BlockKind::IMAGE ? imageBox(b, w, h) : true;
            if (b.kind == BlockKind::RULE) {
                w = (blockRight(b) - blockLeft(b)) / 3;
                h = (int)m_fontPx;
            }
            if (!firstOnPage && y + space + h > m_bottom) return pos;
            y += space;
            if (fb) {
                const int left = blockLeft(b), right = blockRight(b);
                const int x = b.align == Align::LEFT ? left : b.align == Align::RIGHT ? right - w : left + (right - left - w) / 2;
                if (b.kind == BlockKind::RULE) {
                    for (int t = 0; t < 2; ++t) {
                        for (int xx = x; xx < x + w; ++xx) DisplayHAL::setPixel(xx, y + h / 2 + t, kBlack, fb);
                    }
                } else {
                    const bool drawn = known && drawImage && drawImage(b.image, x, y, w, h);
                    if (!drawn) {
                        for (int xx = x; xx < x + w; ++xx) {
                            DisplayHAL::setPixel(xx, y, 8, fb);
                            DisplayHAL::setPixel(xx, y + h - 1, 8, fb);
                        }
                        for (int yy = y; yy < y + h; ++yy) {
                            DisplayHAL::setPixel(x, yy, 8, fb);
                            DisplayHAL::setPixel(x + w - 1, yy, 8, fb);
                        }
                        if (m_doc && b.image >= 0 && b.image < (int)m_doc->images.size()) {
                            drawFallbackText(m_doc->images[b.image].alt, x + 4, y + 4,
                                             std::max(0, w - 8), std::max(0, h - 8),
                                             m_fontPx, fb);
                        }
                    }
                    if (known) {
                        Box box;
                        box.x = x;
                        box.y = y;
                        box.w = w;
                        box.h = h;
                        box.index = b.image;
                        m_images.push_back(box);
                    }
                }
            }
            y += h;
            firstOnPage = false;
            // Skip the object character and the line break after it.
            size_t next = b.offset;
            nextCodepoint(m_text, m_len, next);
            if (next < m_len && m_text[next] == '\n') ++next;
            pos = next;
            continue;
        }

        if (blockStart && !firstOnPage && (b.flags & BLOCK_KEEP_WITH_NEXT) && bi >= 0) {
            if (y + space + keepHeight(bi, pos) > m_bottom) return pos;
        }

        const int left = blockLeft(b);
        const int right = blockRight(b);
        float x0 = (float)left;
        if (blockStart && b.markerLen) {
            x0 = std::max((float)m_left, left - measureRange(b.offset, b.offset + b.markerLen));
        } else if (blockStart) {
            x0 = std::max((float)m_left, (float)(left + spacePx(b.firstIndent)));
        }
        const float maxWidth = std::max(m_fontPx, right - x0);
        Line line;
        breakLine(pos, maxWidth, (b.flags & BLOCK_PRE) != 0, line);
        measureLine(line);
        if (!firstOnPage && y + space + line.height() > m_bottom) return pos;
        y += space;
        if (fb) {
            float x = x0;
            float extra = 0.0f;
            const float slack = maxWidth - line.width;
            if (slack > 0) {
                if (b.align == Align::CENTER) x += slack / 2;
                else if (b.align == Align::RIGHT) x += slack;
                else if (b.align == Align::JUSTIFY && !line.hardEnd && line.spaces > 0 &&
                         slack / line.spaces < m_fontPx * 1.2f) {
                    extra = slack / line.spaces;
                }
            }
            drawLine(line, (int)(x + 0.5f), y + line.ascent, extra, fb);
        }
        y += line.height();
        firstOnPage = false;
        if (line.next <= pos) break; // cannot happen; never loop forever
        pos = line.next;
    }
    return std::max(pos, std::min(start + 1, m_len));
}

size_t RichLayout::nextPageStart(size_t start) { return layoutPage(start, nullptr); }

void RichLayout::render(size_t start, uint8_t* framebuffer) {
    m_links.clear();
    m_images.clear();
    layoutPage(start, framebuffer);
}

void RichLayout::extendMap(size_t target) {
    if (m_pageMap.empty()) m_pageMap.push_back(0);
    while (!m_mapComplete && m_pageMap.back() <= target) {
        const size_t last = m_pageMap.back();
        const size_t next = layoutPage(last, nullptr);
        if (next >= m_len || next <= last) {
            m_mapComplete = true;
        } else {
            m_pageMap.push_back(next);
        }
    }
}

size_t RichLayout::previousPageStart(size_t current) {
    if (current == 0 || !m_text) return 0;
    extendMap(current - 1);
    const auto it = std::lower_bound(m_pageMap.begin(), m_pageMap.end(), current);
    if (it == m_pageMap.begin()) return 0;
    return *(it - 1);
}

int RichLayout::pageCount() {
    extendMap((size_t)-1);
    return std::max(1, (int)m_pageMap.size());
}

int RichLayout::pageIndex(size_t pos) {
    extendMap(pos);
    const auto it = std::upper_bound(m_pageMap.begin(), m_pageMap.end(), pos);
    return std::max(0, (int)(it - m_pageMap.begin()) - 1);
}
