#include "YachtApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Yacht;

namespace {
enum Action { A_NEW = 1, A_ROLL, A_DIE, A_BOX = A_DIE + Yacht::DICE };

const char* const kBox[Yacht::CATEGORIES] = {"Ones", "Twos", "Threes", "Fours", "Fives", "Sixes",
                                            "Full house", "Four of a kind", "Little straight", "Big straight", "Choice",
                                            "Yacht"};

constexpr int kDie = 84, kDieGap = 14;
constexpr int kDiceX = (W - 5 * kDie - 4 * kDieGap) / 2;
constexpr int kDiceY = HEADER_H + 54;
constexpr int kRollY = kDiceY + kDie + 40;
constexpr int kSheetY = kRollY + 68 + 22;
constexpr int kRowH = 70;

void die(int x, int y, int value, bool held, bool blank) {
    fillRoundRect(x, y, kDie, kDie, 14, blank ? MID : BLACK);
    if (!held) fillRoundRect(x + 3, y + 3, kDie - 6, kDie - 6, 11, WHITE);
    if (blank) return;
    uint8_t ink = held ? WHITE : BLACK;
    const int c = kDie / 2, o = 23, r = 7;
    bool tl = value >= 4, tr = value >= 2, ml = value == 6, mid = value % 2 == 1;
    if (tl) { fillCircle(x + c - o, y + c - o, r, ink); fillCircle(x + c + o, y + c + o, r, ink); }
    if (tr) { fillCircle(x + c + o, y + c - o, r, ink); fillCircle(x + c - o, y + c + o, r, ink); }
    if (ml) { fillCircle(x + c - o, y + c, r, ink); fillCircle(x + c + o, y + c, r, ink); }
    if (mid) fillCircle(x + c, y + c, r, ink);
}
} // namespace

void YachtApp::io(GameArchive& a) {
    a(m_best);
    a(m_games);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void YachtApp::forget() {
    m_g = Yacht();
    m_active = false;
    m_best = m_games = 0;
}

const GameShell::HelpPage* YachtApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"A turn",
         "Roll the five dice. Tap the ones you want to keep, which turn dark, and roll the rest again; you "
         "may roll up to three times in a turn.\n"
         "Then tap a box to enter the dice there. Each box can be used once, and an entry that does not "
         "fit the box scores nothing. After twelve turns every box is full."},
        {"The boxes",
         "Ones to Sixes: the total of the dice showing that number.\n"
         "Full house, three of one number and two of another: the total of all five. Four of a kind: the "
         "total of the four.\n"
         "Little straight, 1 2 3 4 5, and big straight, 2 3 4 5 6: thirty each. Choice: the total of any "
         "five dice. Yacht, all five alike: fifty."},
    };
    count = 2;
    return pages;
}

void YachtApp::onAction(int action) {
    if (action == A_NEW) {
        m_g.start();
        m_active = true;
        m_newBest = false;
        show(SHEET);
    } else if (action == A_ROLL) {
        m_g.roll(m_rng);
        render();
    } else if (action >= A_DIE && action < A_DIE + Yacht::DICE) {
        m_g.toggle(action - A_DIE);
        render();
    } else if (action >= A_BOX && action < A_BOX + Yacht::CATEGORIES) {
        if (!m_g.take(action - A_BOX)) return;
        if (!m_g.over()) {
            render();
            return;
        }
        m_games++;
        m_newBest = m_g.total() > m_best;
        if (m_newBest) m_best = m_g.total();
        m_active = false;
        show(END);
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void YachtApp::drawSheet(bool play) {
    const Yacht& g = m_g;
    bool rolled = g.rolled();
    int y = HEADER_H + 10;
    text(play ? "Turn " + std::to_string(g.filled() + 1) + " of 12" : "Twelve turns played", MARGIN, y, FONT_BODY, BLACK, true);
    textRight("Total " + std::to_string(g.total()), W - MARGIN, y, FONT_BODY, BLACK, true);

    for (int i = 0; i < Yacht::DICE; i++) {
        int x = kDiceX + i * (kDie + kDieGap);
        die(x, kDiceY, g.dice[i], g.held[i] && rolled, play && !rolled);
        if (play && rolled && g.rollsLeft > 0) {
            addButton(Rect(x - kDieGap / 2, kDiceY - 6, kDie + kDieGap, kDie + 36), A_DIE + i);
            if (g.held[i]) textCentered("kept", x + kDie / 2, kDiceY + kDie + 4, FONT_SMALL, BLACK, true);
        }
    }
    if (play) {
        Rect roll(MARGIN, kRollY, W - 2 * MARGIN, 68);
        std::string label = !rolled ? "Roll the dice"
                          : g.rollsLeft > 0 ? "Roll again  \xC2\xB7  " + GameKit::plural(g.rollsLeft, "roll", "rolls") + " left"
                                            : "Now choose a box";
        button(roll, label, A_ROLL, g.rollsLeft > 0, g.rollsLeft > 0);
    }

    // Two columns of six boxes: the numbers on the left, the hands on the right.
    int cw = (W - 2 * MARGIN - 12) / 2;
    for (int c = 0; c < Yacht::CATEGORIES; c++) {
        Rect r(MARGIN + (c / 6) * (cw + 12), kSheetY + (c % 6) * kRowH, cw, kRowH - 8);
        bool open = g.score[c] < 0;
        bool offer = play && open && rolled;
        if (offer) {
            fillRoundRect(r.x, r.y, r.w, r.h, 12, BLACK);
            fillRoundRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 10, WHITE);
            addButton(Rect(r.x, r.y - 4, r.w, kRowH), A_BOX + c);
        } else {
            fillRoundRect(r.x, r.y, r.w, r.h, 12, open ? LIGHT : PALE);
            if (open) fillRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 11, WHITE);
        }
        int ty = r.y + (r.h - lineHeight(SMALL)) / 2;
        text(kBox[c], r.x + 14, ty, SMALL, open && !offer ? DARK : BLACK, !open);
        std::string v = open ? (offer ? std::to_string(Yacht::scoreFor(c, g.dice)) : "") : std::to_string(g.score[c]);
        if (!v.empty()) textRight(v, r.x + r.w - 14, ty, SMALL, offer ? DARK : BLACK, !open);
    }
}

void YachtApp::drawScreen() {
    if (m_screen == SHEET) {
        head("Yacht", "Rules");
        drawSheet(true);
        const char* hint = !m_g.rolled() ? "Three rolls a turn. Keep the dice you like between rolls."
                         : m_g.rollsLeft > 0 ? "Tap dice to keep them, roll again, or tap a box to enter the dice."
                                             : "Tap a box to enter these dice. Each box is used once.";
        textWrapped(hint, MARGIN, kSheetY + 6 * kRowH + 6, W - 2 * MARGIN, SMALL, DARK, 2, 4);
    } else if (m_screen == END) {
        int t = m_g.total();
        head(t >= 200 ? "A famous score" : (t >= 150 ? "A good game" : "The game is over"));
        drawSheet(false);
        int y = kRollY - 6;
        text(t >= 200 ? "They will talk of this in the yacht club." : (t >= 150 ? "A sheet to be pleased with." : (t >= 100
                 ? "A fair sheet. The dice owe you one." : "The dice were not with you today.")),
             MARGIN, y, SMALL, INK);
        text(m_newBest ? "A new best!" : "Best " + std::to_string(m_best), MARGIN, y + lineHeight(SMALL) + 6, SMALL, DARK, true);
        endButtons("Play again", A_NEW);
    } else {
        TitleInfo t;
        t.icon = ICON_DICE;
        t.intro = "On deck, 1938. Five dice, a score sheet and a long reach across the bay. They call the game Yacht, and "
                  "one day someone will make a fortune selling it under another name.";
        if (m_games) t.record = "Best " + std::to_string(m_best) + "  \xC2\xB7  " + GameKit::plural(m_games, "game", "games");
        t.continueDetail = "Turn " + std::to_string(m_g.filled() + 1) + " of 12  \xC2\xB7  total " + std::to_string(m_g.total());
        t.optionsLabel = m_active ? "New game (abandons this one)" : "The dice are in the cup";
        TitleOption o = {"Play", "Twelve turns, three rolls each", A_NEW};
        t.options.push_back(o);
        drawTitle(t);
    }
}
