#include "CipherApp.h"
#include <cstring>

using namespace UI;
using GameKit::SMALL;
using Games::Cryptogram;

namespace {
enum Action { A_NEW = 1, A_CLEAR, A_HINT, A_KEY };  // A_KEY + letter

constexpr int kPerRow = 14;
constexpr int kCellW = 34;
constexpr int kRowH = 80;
constexpr int kTextX = (W - kPerRow * kCellW) / 2;
constexpr int kTextY = HEADER_H + 52;
constexpr int kKeyW = 52, kKeyH = 56, kKeyGap = 4;
constexpr int kKeysY = H - 16 - 60 - 10 - 3 * (kKeyH + kKeyGap);

// Where each character of the line sits once it is set in rows of
// fourteen, never breaking a word. Returns the number of rows.
int layout(const char* s, int* row, int* col) {
    int n = (int)strlen(s), r = 0, c = 0, i = 0;
    while (i < n) {
        int end = i;
        while (end < n && s[end] != ' ') end++;
        int len = end - i;
        if (c > 0 && c + len > kPerRow) {
            r++;
            c = 0;
        }
        for (; i < end; i++) {
            row[i] = r;
            col[i] = c++;
        }
        if (i < n) {  // the space after the word
            row[i] = r;
            col[i] = c++;
            i++;
        }
    }
    return r + 1;
}
} // namespace

void CipherApp::io(GameArchive& a) {
    a(m_solved);
    a(m_unaided);
    a(m_active);
    a.ranged(m_sel, -1, 25);
    a.ranged(m_next, 0, 1000000);
    for (int i = 0; i < 64; i++) {
        int v = m_order[i];
        a.ranged(v, 0, 63);
        m_order[i] = (uint8_t)v;
    }
    m_g.io(a);
}

void CipherApp::forget() {
    m_g = Cryptogram();
    m_active = false;
    m_sel = -1;
    m_solved = m_unaided = m_next = 0;
    for (int i = 0; i < 64; i++) m_order[i] = (uint8_t)i;
}

const GameShell::HelpPage* CipherApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Reading the cipher",
         "The small letters are the cipher. Each stands for one letter of the true line, the same one "
         "wherever it appears, and no letter stands for itself.\n"
         "Tap a letter of the cipher, and every place it occurs is marked. Then tap the letter you think it "
         "is on the keys below. Tap another key to change your mind, or Clear to take it away."},
        {"Where to begin",
         "A word of one letter is A or I. The commonest letter in English is E, then T, A and O. THE, AND and "
         "OF turn up everywhere, and a doubled letter is most often L, S, E, O or T.\n"
         "A hint fills in one letter for you. The line is read when every letter is right; its author is "
         "then named."},
    };
    count = 2;
    return pages;
}

void CipherApp::begin() {
    int n = Cryptogram::quoteCount();
    if (n > 64) n = 64;
    if (m_next % n == 0) {
        // A fresh shuffle each time round, so that lines do not repeat until all have been seen.
        for (int i = 0; i < n; i++) m_order[i] = (uint8_t)i;
        m_rng.shuffle(m_order, n);
    }
    int q = m_order[m_next % n];
    if (q >= n) q = 0;
    m_next++;
    m_g.start(q, m_rng);
    m_clock = GameKit::PlayClock();
    m_active = true;
    m_sel = -1;
    show(PAGE);
}

bool CipherApp::onTap(int x, int y) {
    if (m_screen < PLAY || m_g.solved) return false;
    const char* s = Cryptogram::text(m_g.quote);
    int row[80], col[80], n = (int)strlen(s);
    if (n > 80) n = 80;
    layout(s, row, col);
    for (int i = 0; i < n; i++) {
        if (s[i] < 'A' || s[i] > 'Z') continue;
        Rect r(kTextX + col[i] * kCellW, kTextY + row[i] * kRowH, kCellW, kRowH);
        if (!r.contains(x, y)) continue;
        int c = m_g.cipher(s[i]) - 'A';
        m_sel = c == m_sel ? -1 : c;
        render();
        return true;
    }
    return false;
}

void CipherApp::onAction(int action) {
    Cryptogram& g = m_g;
    if (action == A_NEW) {
        begin();
        return;
    }
    if (action == A_CLEAR) {
        if (m_sel < 0) return;
        g.assign(m_sel, Cryptogram::NONE);
    } else if (action == A_HINT) {
        g.hint(m_rng);
    } else if (action >= A_KEY && action < A_KEY + 26) {
        if (m_sel < 0) return;
        g.assign(m_sel, action - A_KEY);
    } else {
        return;
    }
    if (!g.solved) {
        render();
        return;
    }
    m_clock.stop();
    m_solved++;
    if (g.hints == 0) m_unaided++;
    m_active = false;
    m_sel = -1;
    show(END);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

// The line set out in rows: each letter's guess over the cipher letter.
// Returns the y below the last row.
int CipherApp::drawText(int y0, bool plain) {
    const Cryptogram& g = m_g;
    const char* s = Cryptogram::text(g.quote);
    int row[80], col[80], n = (int)strlen(s);
    if (n > 80) n = 80;
    int rows = layout(s, row, col);
    for (int i = 0; i < n; i++) {
        char ch = s[i];
        if (ch == ' ') continue;
        int x = kTextX + col[i] * kCellW, y = y0 + row[i] * kRowH, cx = x + kCellW / 2;
        if (ch < 'A' || ch > 'Z') {
            text(std::string(1, ch), cx - 5, y + 4, FONT_BODY, BLACK, true);
            continue;
        }
        int c = g.cipher(ch) - 'A';
        bool sel = c == m_sel && !plain;
        if (sel) fillRoundRect(x + 1, y, kCellW - 2, kRowH - 6, 6, LIGHT);
        char shown = plain ? ch : (g.guess[c] == Cryptogram::NONE ? 0 : (char)('A' + g.guess[c]));
        if (shown) textCentered(std::string(1, shown), cx, y + 2, FONT_BODY + 4, BLACK, plain || g.given[c]);
        fillRect(x + 4, y + 42, kCellW - 8, sel ? 3 : 2, sel ? BLACK : DARK);
        textCentered(std::string(1, (char)('A' + c)), cx, y + 46, 22, plain ? MID : INK);
    }
    return y0 + rows * kRowH;
}

void CipherApp::drawKeys(int y0) {
    const Cryptogram& g = m_g;
    bool taken[26] = {false};
    for (int c = 0; c < 26; c++)
        if (g.guess[c] != Cryptogram::NONE && g.used(c)) taken[g.guess[c]] = true;
    for (int i = 0; i < 26; i++) {
        int rowLen = i < 18 ? 9 : 8;
        int r = i / 9, c = i % 9;
        int x0 = (W - rowLen * kKeyW - (rowLen - 1) * kKeyGap) / 2;
        Rect k(x0 + c * (kKeyW + kKeyGap), y0 + r * (kKeyH + kKeyGap), kKeyW, kKeyH);
        bool on = m_sel >= 0;
        fillRoundRect(k.x, k.y, k.w, k.h, 9, on ? BLACK : MID);
        fillRoundRect(k.x + 2, k.y + 2, k.w - 4, k.h - 4, 7, taken[i] ? LIGHT : WHITE);
        textCentered(std::string(1, (char)('A' + i)), k.x + k.w / 2, k.y + (k.h - lineHeight(FONT_BODY + 2)) / 2, FONT_BODY + 2,
                     on ? BLACK : MID, true);
        if (on) addButton(Rect(k.x - kKeyGap / 2, k.y - kKeyGap / 2, kKeyW + kKeyGap, kKeyH + kKeyGap), A_KEY + i);
    }
}

void CipherApp::drawScreen() {
    const Cryptogram& g = m_g;
    if (m_screen >= PLAY && !g.solved) {
        head("Cipher", "Rules");
        int y = HEADER_H + 10;
        text(GameKit::plural(g.left(), "letter", "letters") + " to find", MARGIN, y, FONT_BODY, BLACK, true);
        textRight(g.hints ? GameKit::plural(g.hints, "hint", "hints") : GameKit::clockText((int)m_clock.seconds), W - MARGIN, y, FONT_BODY,
                  DARK);
        int below = drawText(kTextY, false);
        if (m_sel < 0 && below + 30 < kKeysY) textCentered("Tap a letter of the cipher to begin.", W / 2, below + 4, SMALL, DARK);
        drawKeys(kKeysY);
        int by = H - 16 - 60;
        Rect clear(MARGIN, by, (W - 2 * MARGIN - 16) / 2, 60), hint(clear.x + clear.w + 16, by, clear.w, 60);
        button(clear, "Clear", A_CLEAR, false, m_sel >= 0 && g.guess[m_sel] != Cryptogram::NONE && !g.given[m_sel], SMALL);
        button(hint, "A hint", A_HINT, false, true, SMALL);
    } else if (m_screen >= PLAY) {
        head("Deciphered");
        int y = HEADER_H + 10;
        text(g.hints ? "Read with " + GameKit::plural(g.hints, "hint", "hints") : "Read unaided", MARGIN, y, FONT_BODY, BLACK, true);
        textRight(GameKit::clockText((int)m_clock.seconds), W - MARGIN, y, FONT_BODY, DARK);
        y = drawText(kTextY, true) + 6;
        text(std::string("\xE2\x80\x94 ") + Cryptogram::author(g.quote), MARGIN, y, SMALL, INK, true);
        y += lineHeight(SMALL) + 14;
        y = textWrapped("Mr Phelippes, who read the Queen of Scots' letters for Walsingham, could do no better.", MARGIN, y,
                        W - 2 * MARGIN, SMALL, DARK, 3, 5) + 6;
        text(std::to_string(m_solved) + " read, " + std::to_string(m_unaided) + " of them unaided", MARGIN, y, SMALL, DARK, true);
        endButtons("Another line", A_NEW);
    } else {
        TitleInfo t;
        t.icon = ICON_QUILL;
        t.intro = "London, 1586. The Queen of Scots writes to her friends in cipher, the letters smuggled out in a beer "
                  "barrel, and every one of them comes first to Sir Francis Walsingham's desk. You are his decipherer.";
        if (m_solved) t.record = std::to_string(m_solved) + " read, " + std::to_string(m_unaided) + " unaided";
        t.continueDetail = GameKit::plural(g.left(), "letter", "letters") + " still to find";
        t.optionsLabel = m_active ? "A new line (abandons this one)" : "A letter has been intercepted";
        TitleOption o = {"Open the packet", "One line of cipher to be read", A_NEW};
        t.options.push_back(o);
        drawTitle(t);
    }
}
