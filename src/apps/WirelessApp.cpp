#include "WirelessApp.h"
#include <cstring>

using namespace UI;
using GameKit::SMALL;
using Games::Morse;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + Morse::LEVELS, A_NEXT, A_CHAR };  // A_CHAR + index in the alphabet

const char* const kLevel[Morse::LEVELS] = {"Probationer", "Operator", "Senior operator"};
const char* const kLevelDetail[Morse::LEVELS] = {"Eight letters, with the code in front of you", "The whole alphabet",
                                                "Letters and figures"};

// A character's code as dots and dashes, centred on cx (or starting there).
void code(const char* c, int cx, int cy, int unit, uint8_t color, bool fromLeft = false) {
    int w = 0;
    for (const char* p = c; *p; p++) w += (*p == '-' ? 3 * unit : unit) + (p[1] ? unit : 0);
    int x = fromLeft ? cx : cx - w / 2;
    for (const char* p = c; *p; p++) {
        if (*p == '-') {
            fillRoundRect(x, cy - unit / 2, 3 * unit, unit, unit / 2, color);
            x += 4 * unit;
        } else {
            fillCircle(x + unit / 2, cy, unit / 2, color);
            x += 2 * unit;
        }
    }
}
} // namespace

void WirelessApp::io(GameArchive& a) {
    a(m_watches);
    a(m_bestAccuracy);
    a(m_bestRate);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void WirelessApp::forget() {
    m_g = Morse();
    m_active = false;
    for (int i = 0; i < Morse::LEVELS; i++) m_watches[i] = m_bestAccuracy[i] = m_bestRate[i] = 0;
}

const GameShell::HelpPage* WirelessApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Reading the key",
         "Each letter of the message is shown as it sounds: a dot is a short note, a dash a long one. Press "
         "the letter it stands for and the next one comes.\n"
         "A wrong letter is a slip. Three slips in one message and it is lost in the static. A watch is five "
         "messages; you are marked on how many letters you read right, and how fast."},
        {"The code",
         "The commonest letters have the shortest codes. E is one dot and T one dash; every figure has five "
         "signs."},
    };
    count = 2;
    return pages;
}

void WirelessApp::drawHelpExtra(int page, int y) {
    if (page != 1) return;
    // The whole code, in three columns.
    const char* all = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const int rows = 12, colW = (W - 2 * MARGIN) / 3, rowH = 46;
    for (int i = 0; all[i]; i++) {
        int x = MARGIN + (i / rows) * colW, ry = y + (i % rows) * rowH;
        text(std::string(1, all[i]), x, ry, FONT_BODY, BLACK, true);
        code(Morse::code(all[i]), x + 32, ry + 18, 6, BLACK, true);
    }
}

int WirelessApp::rate() const {
    int secs = (int)m_clock.seconds;
    return secs > 0 ? m_g.right * 60 / secs : 0;
}

void WirelessApp::begin(int level) {
    m_g.start(level, m_rng);
    m_clock = GameKit::PlayClock();
    m_active = true;
    m_newBest = false;
    show(KEY);
}

void WirelessApp::onAction(int action) {
    Morse& g = m_g;
    if (action >= A_LEVEL && action < A_LEVEL + Morse::LEVELS) {
        begin(action - A_LEVEL);
    } else if (action == A_AGAIN) {
        begin(g.level);
    } else if (action == A_NEXT) {
        g.next(m_rng);
        if (g.phase != Morse::OVER) {
            show(KEY);  // the clock runs again
            return;
        }
        int lvl = g.level;
        m_watches[lvl]++;
        m_newBest = g.accuracy() > m_bestAccuracy[lvl];
        if (m_newBest) m_bestAccuracy[lvl] = g.accuracy();
        if (g.garbled == 0 && rate() > m_bestRate[lvl]) m_bestRate[lvl] = rate();
        m_active = false;
        show(END);
    } else if (action >= A_CHAR) {
        const char* letters = Morse::alphabet(g.level);
        int i = action - A_CHAR;
        if (i < 0 || i >= (int)strlen(letters)) return;
        g.key(letters[i]);
        show(KEY);  // stops the clock when the message is done
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void WirelessApp::drawScreen() {
    if (m_screen >= PLAY) {
        if (m_g.phase == Morse::OVER) drawEnd();
        else drawKey();
        return;
    }
    TitleInfo t;
    t.icon = ICON_WIRELESS;
    t.intro = "The North Atlantic, April 1912. You are a Marconi man, alone in the wireless cabin with the headphones "
              "on. Somewhere out in the dark another operator is calling.";
    t.continueDetail = std::string(kLevel[m_g.level]) + "  \xC2\xB7  message " + std::to_string(m_g.message + 1) + " of 5";
    t.optionsLabel = m_active ? "New watch (abandons this one)" : "Your grade";
    for (int i = 0; i < Morse::LEVELS; i++) {
        TitleOption o;
        o.title = kLevel[i];
        o.detail = kLevelDetail[i];
        if (m_watches[i]) {
            o.detail = "Best " + std::to_string(m_bestAccuracy[i]) + " in 100 right";
            if (m_bestRate[i]) o.detail += "  \xC2\xB7  " + std::to_string(m_bestRate[i]) + " letters a minute";
        }
        o.action = A_LEVEL + i;
        t.options.push_back(o);
    }
    drawTitle(t);
}

// The signs of one character on a strip of tape.
void WirelessApp::drawTape(int y, char c) {
    fillRect(0, y, W, 92, PALE);
    fillRect(0, y, W, 2, DARK);
    fillRect(0, y + 90, W, 2, DARK);
    code(Morse::code(c), W / 2, y + 46, 26, BLACK);
}

void WirelessApp::drawKey() {
    const Morse& g = m_g;
    head("Message " + std::to_string(g.message + 1) + " of 5", "Rules");
    int y = HEADER_H + 10;
    text(std::to_string(g.right) + " right", MARGIN, y, FONT_BODY, BLACK, true);
    textCentered(GameKit::plural(g.wrong, "slip", "slips"), W / 2, y, FONT_BODY, DARK);
    textRight(GameKit::clockText((int)m_clock.seconds), W - MARGIN, y, FONT_BODY, DARK);
    y += lineHeight(FONT_BODY) + 12;

    // The message so far: letters read, then blanks for what is to come.
    bool done = g.phase == Morse::MESSAGE_DONE;
    bool lost = done && g.strikes >= Morse::STRIKES;
    int len = (int)strlen(g.text);
    const int cw = 32, perRow = 15;
    for (int i = 0; i < len; i++) {
        int cx = MARGIN + 6 + (i % perRow) * cw + cw / 2, cy = y + (i / perRow) * 50;
        char ch = g.text[i];
        if (ch == ' ') continue;
        bool read = i < g.pos || (done && !lost);
        if (read || done) textCentered(std::string(1, ch), cx, cy, FONT_BODY, read ? BLACK : MID, read);
        else if (i == g.pos) fillRoundRect(cx - 13, cy + 4, 26, 30, 6, BLACK);
        fillRect(cx - 12, cy + 38, 24, 2, i == g.pos && !done ? BLACK : LIGHT);
    }
    y += ((len + perRow - 1) / perRow) * 50 + 14;

    if (done) {
        textWrapped(lost ? "Three slips: the message is lost in the static. The letters you missed are shown in grey."
                         : "Received and entered in the log.",
                    MARGIN, y, W - 2 * MARGIN, FONT_BODY, BLACK, 3, 6);
        button(Rect(MARGIN, H - 16 - 68, W - 2 * MARGIN, 68), g.message + 1 >= Morse::MESSAGES ? "End of the watch" : "The next message",
               A_NEXT, true);
        return;
    }
    drawTape(y, g.wanted());
    y += 104;
    if (g.slip) {
        int left = Morse::STRIKES - g.strikes;
        text("Not that letter. " + GameKit::plural(left, "slip", "slips") + " more and it is lost.", MARGIN, y, SMALL, BLACK, true);
    }
    y += lineHeight(SMALL) + 8;

    // The keys: big for the probationer, who also has the code beside each.
    const char* letters = Morse::alphabet(g.level);
    int n = (int)strlen(letters);
    if (g.level == 0) {
        const int cols = 4, kw = (W - 2 * MARGIN - 3 * 10) / cols, kh = 104;
        int ky = H - 16 - 2 * (kh + 10) + 10;
        for (int i = 0; i < n; i++) {
            Rect r(MARGIN + (i % cols) * (kw + 10), ky + (i / cols) * (kh + 10), kw, kh);
            fillRoundRect(r.x, r.y, r.w, r.h, 12, BLACK);
            fillRoundRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 10, WHITE);
            textCentered(std::string(1, letters[i]), r.x + r.w / 2, r.y + 8, 40, BLACK, true);
            code(Morse::code(letters[i]), r.x + r.w / 2, r.y + r.h - 24, 9, DARK);
            addButton(r, A_CHAR + i);
        }
        return;
    }
    const int cols = 9, gap = 4, kw = (W - 2 * 16 - (cols - 1) * gap) / cols, kh = 62;
    int rows = (n + cols - 1) / cols;
    int ky = H - 16 - rows * (kh + gap) + gap;
    for (int i = 0; i < n; i++) {
        Rect r(16 + (i % cols) * (kw + gap), ky + (i / cols) * (kh + gap), kw, kh);
        fillRoundRect(r.x, r.y, r.w, r.h, 9, BLACK);
        fillRoundRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 7, WHITE);
        textCentered(std::string(1, letters[i]), r.x + r.w / 2, r.y + (kh - lineHeight(FONT_TITLE - 2)) / 2, FONT_TITLE - 2, BLACK, true);
        addButton(Rect(r.x - gap / 2, r.y - gap / 2, kw + gap, kh + gap), A_CHAR + i);
    }
}

void WirelessApp::drawEnd() {
    const Morse& g = m_g;
    int acc = g.accuracy();
    head("End of the watch");
    int y = HEADER_H + 20;
    icon(ICON_WIRELESS, MARGIN, y, 90);
    const char* headline = g.garbled >= 3 ? "Mostly static" : (acc >= 98 ? "A first-class operator" : (acc >= 90 ? "A sound fist"
                                                                                                           : "More practice needed"));
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    const char* story = g.garbled >= 3 ? "Too much of the traffic never reached the log. The inspector will want a word."
                      : acc >= 98 ? "Every message read clean. On a night when it matters, they will want you at the key."
                      : acc >= 90 ? "A slip here and there, but the sense came through. The Marconi Company is satisfied."
                                  : "The code is not yet in your fingers. Keep the chart by you and stand another watch.";
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;
    row(y, "Grade", kLevel[g.level]);
    row(y, "Messages read", std::to_string(Morse::MESSAGES - g.garbled) + " of 5");
    row(y, "Letters right", std::to_string(g.right) + ", with " + GameKit::plural(g.wrong, "slip", "slips"));
    row(y, "Time at the key", GameKit::clockText((int)m_clock.seconds) + ", " + std::to_string(rate()) + " a minute");
    y += 8;
    row(y, "Right in 100", std::to_string(acc), true);
    text(m_newBest ? "A new best!" : "Best " + std::to_string(m_bestAccuracy[g.level]), MARGIN, y, SMALL, DARK, true);
    endButtons("Another watch", A_AGAIN);
}
