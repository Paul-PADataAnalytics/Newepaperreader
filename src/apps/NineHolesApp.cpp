#include "NineHolesApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Golf;

namespace {
enum Action { A_NEW = 1, A_NEXT };

const char* const kRank[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};

constexpr int kCardW = 66, kCardH = 92, kGap = 8, kStep = 46;
constexpr int kColsX = (W - Golf::COLS * kCardW - (Golf::COLS - 1) * kGap) / 2;
constexpr int kColsY = HEADER_H + 58;
constexpr int kColsBottom = kColsY + (Golf::ROWS - 1) * kStep + kCardH;
constexpr int kPileY = kColsBottom + 44;
constexpr int kBigW = 96, kBigH = 134;
constexpr int kWasteX = W / 2 - kBigW - 20, kStockX = W / 2 + 20;

void smallCard(int x, int y, int c) {
    fillRoundRect(x, y, kCardW, kCardH, 8, BLACK);
    fillRoundRect(x + 2, y + 2, kCardW - 4, kCardH - 4, 6, WHITE);
    int s = Golf::suit((uint8_t)c);
    text(kRank[Golf::rank((uint8_t)c)], x + 7, y + 3, 30, BLACK, true);
    GameKit::suit(s, x + kCardW - 16, y + 22, 20);
    GameKit::suit(s, x + kCardW / 2, y + 66, 30);
}

void bigCard(int x, int y, int c) {
    fillRoundRect(x, y, kBigW, kBigH, 10, BLACK);
    fillRoundRect(x + 2, y + 2, kBigW - 4, kBigH - 4, 8, WHITE);
    int s = Golf::suit((uint8_t)c);
    text(kRank[Golf::rank((uint8_t)c)], x + 10, y + 6, 34, BLACK, true);
    GameKit::suit(s, x + 26, y + 62, 24);
    GameKit::suit(s, x + kBigW - 34, y + kBigH - 40, 48);
}

void cardBack(int x, int y) {
    fillRoundRect(x, y, kBigW, kBigH, 10, BLACK);
    fillRoundRect(x + 2, y + 2, kBigW - 4, kBigH - 4, 8, WHITE);
    fillRoundRect(x + 8, y + 8, kBigW - 16, kBigH - 16, 5, DARK);
    for (int i = 0; i < 5; i++) fillRect(x + 16, y + 22 + i * 20, kBigW - 32, 4, LIGHT);
}

// How a hole went, in the language of the game.
std::string verdict(int left) {
    if (left == 0) return "The table is cleared: a hole in one!";
    int over = left - Golf::PAR;
    std::string cards = GameKit::plural(left, "card", "cards") + " left: ";
    if (over <= -2) return cards + "an eagle.";
    if (over == -1) return cards + "a birdie.";
    if (over == 0) return cards + "par.";
    if (over == 1) return cards + "a bogey.";
    return cards + std::to_string(over) + " over par.";
}

std::string againstPar(int strokes, int holes) {
    int d = strokes - holes * Golf::PAR;
    return d == 0 ? "level par" : (d < 0 ? std::to_string(-d) + " under par" : std::to_string(d) + " over par");
}
} // namespace

void NineHolesApp::io(GameArchive& a) {
    a(m_best);
    a(m_rounds);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
    if (!a.writing() && m_active && !m_g.dealt()) a.fail();  // a round under way has cards
}

void NineHolesApp::forget() {
    m_g = Golf();
    m_active = false;
    m_best = m_rounds = 0;
}

const GameShell::HelpPage* NineHolesApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Playing a hole",
         "Thirty-five cards are dealt face up in seven columns, and one more starts the pile. Only the bottom "
         "card of each column is free.\n"
         "Tap a free card to move it to the pile if it is one higher or one lower than the card on top there; "
         "suits do not matter. Aces and kings are neighbours, so a king goes on an ace and an ace on a king.\n"
         "When nothing fits, or you would rather not, tap the stock to turn its next card on to the pile."},
        {"The score",
         "The hole ends when the stock is gone and nothing more will go, or when the table is cleared. Every "
         "card still on the table is a stroke. Par for a hole is four; nine holes make the round, par "
         "thirty-six.\n"
         "Look for long runs before you start one: 5, 6, 7, 6, 5, 4 clears six cards on one turn of the "
         "stock. The stock holds only sixteen cards."},
    };
    count = 2;
    return pages;
}

void NineHolesApp::begin() {
    m_g.start(m_rng);
    m_active = true;
    m_newBest = false;
    show(TABLE);
}

bool NineHolesApp::onTap(int x, int y) {
    Golf& g = m_g;
    if (m_screen < PLAY || g.phase != Golf::PLAYING) return false;
    bool moved = false;
    if (y >= kColsY - 6 && y < kColsBottom + 20 && x >= kColsX - kGap / 2) {
        int c = (x - kColsX + kGap / 2) / (kCardW + kGap);
        if (c < Golf::COLS && g.height[c] > 0 && y < kColsY + (g.height[c] - 1) * kStep + kCardH + 20) moved = g.play(c);
    } else if (Rect(kStockX - 16, kPileY - 16, kBigW + 60, kBigH + 32).contains(x, y)) {
        moved = g.turn();
    }
    if (!moved) return false;
    render();
    return true;
}

void NineHolesApp::onAction(int action) {
    Golf& g = m_g;
    if (action == A_NEW) {
        begin();
    } else if (action == A_NEXT) {
        if (g.phase != Golf::HOLED) return;
        g.nextHole(m_rng);
        if (g.phase != Golf::OVER) {
            show(TABLE);
            return;
        }
        m_rounds++;
        m_newBest = m_best == 0 || g.strokes + 1 < m_best;
        if (m_newBest) m_best = g.strokes + 1;
        m_active = false;
        show(END);
    }
}

void NineHolesApp::drawTable() {
    const Golf& g = m_g;
    for (int c = 0; c < Golf::COLS; c++) {
        int x = kColsX + c * (kCardW + kGap);
        if (g.height[c] == 0) {
            strokeRoundRect(x, kColsY, kCardW, kCardH, 8, 2, LIGHT);
            continue;
        }
        for (int r = 0; r < g.height[c]; r++) smallCard(x, kColsY + r * kStep, g.col[c][r]);
    }
    // The pile, and the stock beside it.
    if (g.waste != Golf::NO_CARD) bigCard(kWasteX, kPileY, g.waste);
    if (g.stockN > 0) {
        int layers = g.stockN > 8 ? 3 : (g.stockN > 3 ? 2 : 1);
        for (int i = layers - 1; i >= 0; i--) cardBack(kStockX + i * 5, kPileY - i * 3);
        text(std::to_string(g.stockN), kStockX + kBigW + 26, kPileY + 34, 40, BLACK, true);
        text("to turn", kStockX + kBigW + 26, kPileY + 80, 20, DARK);
    } else {
        strokeRoundRect(kStockX, kPileY, kBigW, kBigH, 10, 2, MID);
        textCentered("Stock", kStockX + kBigW / 2, kPileY + 38, 22, MID);
        textCentered("gone", kStockX + kBigW / 2, kPileY + 66, 22, MID);
    }
    text("Pile", MARGIN, kPileY + 34, 22, DARK);
}

void NineHolesApp::drawScreen() {
    const Golf& g = m_g;
    if (m_screen >= PLAY && g.phase != Golf::OVER) {
        head("Hole " + std::to_string(g.hole + 1) + " of " + std::to_string((int)Golf::HOLES), "Rules");
        int y = HEADER_H + 12;
        bool holed = g.phase == Golf::HOLED;
        int played = g.hole + (holed ? 1 : 0);
        text(played ? GameKit::plural(g.strokes, "stroke", "strokes") + ", " + againstPar(g.strokes, played) : "The first tee", MARGIN, y,
             FONT_BODY, BLACK, true);
        textRight(GameKit::plural(g.left(), "card", "cards"), W - MARGIN, y, FONT_BODY, DARK);
        drawTable();
        int below = kPileY + kBigH + 22;
        if (holed) {
            text(verdict(g.left()), MARGIN, below, FONT_BODY, BLACK, true);
            button(Rect(MARGIN, H - 16 - 72, W - 2 * MARGIN, 72), g.hole + 1 >= Golf::HOLES ? "The clubhouse" : "The next tee", A_NEXT, true);
        } else {
            textWrapped("Tap a bottom card one higher or lower than the pile, or tap the stock.", MARGIN, below, W - 2 * MARGIN, SMALL,
                        DARK, 2, 5);
        }
    } else if (m_screen >= PLAY) {
        int d = g.strokes - Golf::HOLES * Golf::PAR;
        head("The clubhouse");
        int y = HEADER_H + 30;
        textCentered(std::to_string(g.strokes), W / 2, y, 96, BLACK, true);
        y += lineHeight(96) + 4;
        textCentered("strokes for the nine, " + againstPar(g.strokes, Golf::HOLES), W / 2, y, FONT_BODY, DARK);
        y += lineHeight(FONT_BODY) + 30;
        const char* story = d <= -8 ? "The secretary asks, with some delicacy, what your handicap is supposed to be."
                          : d <= 0 ? "Par or better, and a round to be pleased with. The cards fell kindly and you let them."
                          : d <= 8 ? "A respectable card. A long run or two more and you would have beaten par."
                                   : "Bunkers, rough and a lost ball at the seventh. There is always tomorrow.";
        y = card(y, d < 0 ? "Under par" : d == 0 ? "Level par" : "Over par", story, 3) + 24;
        row(y, "This round", std::to_string(g.strokes), true);
        row(y, "Best round", m_newBest ? std::to_string(g.strokes) + "  (new)" : std::to_string(m_best - 1));
        row(y, "Rounds played", std::to_string(m_rounds));
        endButtons("Another round", A_NEW);
    } else {
        TitleInfo t;
        t.icon = ICON_GOLF;
        t.intro = "A patience for a wet afternoon in the clubhouse. Nine deals make a round, every card left on the table "
                  "is a stroke, and par is thirty-six. As on the links, most of it is knowing which shot to leave alone.";
        if (m_rounds) t.record = "Best round " + std::to_string(m_best - 1) + "  \xC2\xB7  " + GameKit::plural(m_rounds, "round", "rounds") + " played";
        t.continueDetail = "Hole " + std::to_string(g.hole + 1) + " of 9  \xC2\xB7  " + GameKit::plural(g.strokes, "stroke", "strokes");
        t.optionsLabel = m_active ? "New round (abandons this one)" : "The first tee is clear";
        TitleOption o = {"Play nine holes", "Par 36", A_NEW};
        t.options.push_back(o);
        drawTitle(t);
    }
}
