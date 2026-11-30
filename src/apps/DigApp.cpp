#include "DigApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Dig;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + Dig::LEVELS };

const char* const kLevel[Dig::LEVELS] = {"A long season", "A short season", "The last season"};
const char* const kFind[Dig::FINDS] = {"Tomb", "Shrine", "Hut", "Cache"};
const char* const kFindLower[Dig::FINDS] = {"the tomb", "the shrine", "the workmen's hut", "the cache"};
const char* const kLetter[Dig::FINDS] = {"T", "S", "H", "C"};

constexpr int kCell = 56;
constexpr int kGridX = (W - kCell * Dig::W) / 2;
constexpr int kGridY = HEADER_H + 96;
constexpr int kBelow = kGridY + kCell * Dig::H + 12;

void rubble(const Rect& r) {
    fillRect(r.x, r.y, r.w, r.h, LIGHT);
    fillRect(r.x, r.y, r.w, 2, WHITE);
    fillRect(r.x, r.y, 2, r.h, WHITE);
    fillRect(r.x, r.y + r.h - 2, r.w, 2, MID);
    fillRect(r.x + r.w - 2, r.y, 2, r.h, MID);
}

void opened(const Rect& r, int clue) {
    fillRect(r.x, r.y, r.w, r.h, WHITE);
    strokeRoundRect(r.x, r.y, r.w, r.h, 0, 1, LIGHT);
    if (clue > 0) textCentered(std::to_string(clue), r.x + r.w / 2, r.y + (r.h - lineHeight(34)) / 2, 34, BLACK, true);
    else fillCircle(r.x + r.w / 2, r.y + r.h / 2, 4, LIGHT);
}

void stone(const Rect& r, int find, uint8_t fill) {
    fillRect(r.x, r.y, r.w, r.h, fill);
    strokeRoundRect(r.x, r.y, r.w, r.h, 0, 1, WHITE);
    textCentered(kLetter[find], r.x + r.w / 2, r.y + (r.h - lineHeight(30)) / 2, 30, WHITE, true);
}
} // namespace

void DigApp::io(GameArchive& a) {
    a(m_played);
    a(m_won);
    a(m_best);
    a(m_active);
    a(m_newBest);
    a.ranged(m_last, -1, Dig::CELLS - 1);
    m_g.io(a);
}

void DigApp::forget() {
    m_g = Dig();
    m_active = false;
    m_last = -1;
    for (int i = 0; i < Dig::LEVELS; i++) m_played[i] = m_won[i] = m_best[i] = 0;
}

const GameShell::HelpPage* DigApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Trenches",
         "Tap a square of rubble to trench it. Each trench takes a day, and the season is short.\n"
         "A trench that finds nothing shows a number: how many of the eight squares around it hide "
         "something. A dot means none of them does."},
        {"What lies buried",
         "Four things, each a straight row of squares: the tomb is four squares long, the shrine three, the "
         "workmen's hut two and the cache one.\n"
         "No two of them touch, not even corner to corner, so the squares all round a finished find are empty.\n"
         "Uncover all ten buried squares before the days run out."},
    };
    count = 2;
    return pages;
}

void DigApp::drawHelpExtra(int page, int y) {
    if (page != 0) return;
    // A worked example: two 1s beside a stone that has already been found.
    const int cs = 60, x0 = (W - 4 * cs) / 2;
    const int kind[8] = {0, 2, 1, 1, 0, 2, 3, 1};  // 0 dot, 1 rubble, 2 the number 1, 3 stone
    for (int i = 0; i < 8; i++) {
        Rect r(x0 + (i % 4) * cs, y + (i / 4) * cs, cs, cs);
        if (kind[i] == 1) rubble(r);
        else if (kind[i] == 3) stone(r, 1, BLACK);
        else opened(r, kind[i] == 2 ? 1 : 0);
    }
    strokeRoundRect(x0 - 3, y - 3, 4 * cs + 6, 2 * cs + 6, 4, 3, BLACK);
    textWrapped("Both 1s are accounted for by the stone already found, so the rubble above it hides nothing: "
                "the shrine runs on to the right, or downwards.",
                MARGIN, y + 2 * cs + 16, W - 2 * MARGIN, SMALL, INK, 0, 6);
}

void DigApp::begin(int level) {
    m_g.start(level, m_rng);
    m_active = true;
    m_last = -1;
    m_newBest = false;
    show(SITE);
}

bool DigApp::onTap(int x, int y) {
    if (m_screen != SITE || m_g.state != Dig::PLAYING) return false;
    Rect grid(kGridX, kGridY, kCell * Dig::W, kCell * Dig::H);
    if (!grid.contains(x, y)) return false;
    int cell = ((y - kGridY) / kCell) * Dig::W + (x - kGridX) / kCell;
    if (m_g.dug[cell]) return false;
    m_g.dig(cell);
    m_last = cell;
    if (m_g.state == Dig::PLAYING) {
        render();
        return true;
    }
    int lvl = m_g.level;
    m_played[lvl]++;
    m_newBest = false;
    if (m_g.state == Dig::WON) {
        m_won[lvl]++;
        m_newBest = m_g.daysLeft() + 1 > m_best[lvl];
        if (m_newBest) m_best[lvl] = m_g.daysLeft() + 1;
    }
    m_active = false;
    show(END);
    return true;
}

void DigApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + Dig::LEVELS) begin(action - A_LEVEL);
    else if (action == A_AGAIN) begin(m_g.level);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void DigApp::drawScreen() {
    if (m_screen == SITE) {
        drawPlay();
    } else if (m_screen == END) {
        drawEnd();
    } else {
        TitleInfo t;
        t.icon = ICON_DIG;
        t.intro = "The Valley of the Kings, 1922. Lord Carnarvon will pay for one more season, and no longer. Somewhere "
                  "under the rubble of your concession lies a tomb that has not been opened in three thousand years.";
        t.continueDetail = std::string(kLevel[m_g.level]) + "  \xC2\xB7  " + GameKit::plural(m_g.daysLeft(), "day", "days") +
                           " left  \xC2\xB7  " + std::to_string(m_g.found()) + " of 10 found";
        t.optionsLabel = m_active ? "New dig (abandons this one)" : "How long will the money last?";
        for (int i = 0; i < Dig::LEVELS; i++) {
            TitleOption o;
            o.title = kLevel[i];
            o.detail = GameKit::plural(Dig::budgetFor(i), "day", "days") + " to clear the site";
            if (m_played[i]) {
                o.detail = std::to_string(Dig::budgetFor(i)) + " days  \xC2\xB7  cleared " + std::to_string(m_won[i]) + " of " +
                           std::to_string(m_played[i]);
                if (m_best[i]) o.detail += "  \xC2\xB7  best " + std::to_string(m_best[i] - 1) + " left";
            }
            o.action = A_LEVEL + i;
            t.options.push_back(o);
        }
        drawTitle(t);
    }
}

// The four finds, each with a pip for every square: filled once uncovered.
void DigApp::drawLegend(int y) {
    int x = MARGIN;
    for (int f = 0; f < Dig::FINDS; f++) {
        bool done = m_g.complete(f);
        text(kFind[f], x, y, FONT_SMALL, done ? BLACK : INK, done);
        x += textWidth(kFind[f], FONT_SMALL, done) + 8;
        int have = m_g.uncovered(f);
        for (int i = 0; i < Dig::findSize(f); i++) {
            fillRect(x, y + 8, 14, 14, BLACK);
            if (i >= have) fillRect(x + 2, y + 10, 10, 10, WHITE);
            x += 18;
        }
        x += 14;
    }
}

void DigApp::drawSite(bool reveal) {
    const Dig& g = m_g;
    for (int i = 0; i < Dig::CELLS; i++) {
        Rect r(kGridX + (i % Dig::W) * kCell, kGridY + (i / Dig::W) * kCell, kCell, kCell);
        bool buried = g.find[i] != Dig::EMPTY;
        if (g.dug[i]) {
            if (buried) stone(r, g.find[i], BLACK);
            else opened(r, g.clue(i));
        } else if (reveal && buried) {
            stone(r, g.find[i], MID);
        } else {
            rubble(r);
        }
        if (i == m_last && !buried) strokeRoundRect(r.x + 3, r.y + 3, r.w - 6, r.h - 6, 4, 3, BLACK);
    }
    strokeRoundRect(kGridX - 3, kGridY - 3, kCell * Dig::W + 6, kCell * Dig::H + 6, 4, 3, BLACK);
}

void DigApp::drawPlay() {
    const Dig& g = m_g;
    head(kLevel[g.level], "Rules");
    int y = HEADER_H + 10;
    text(GameKit::plural(g.daysLeft(), "day", "days") + " left", MARGIN, y, FONT_BODY, BLACK, true);
    textRight(std::to_string(g.found()) + " of 10 found", W - MARGIN, y, FONT_BODY, DARK);
    drawLegend(y + lineHeight(FONT_BODY) + 8);
    drawSite(false);

    std::string msg;
    if (m_last < 0) {
        msg = "Tap a square of rubble to cut your first trench.";
    } else if (g.find[m_last] != Dig::EMPTY) {
        int f = g.find[m_last];
        msg = g.complete(f) ? std::string("You have uncovered the whole of ") + kFindLower[f] + "."
                            : std::string("Dressed stone! You have struck ") + kFindLower[f] + ".";
    } else {
        int n = g.clue(m_last);
        msg = n == 0 ? "Rubble, and nothing in any square around it."
                     : "Rubble; but " + std::string(n == 1 ? "one of the squares around it hides" : std::to_string(n) + " of the squares around it hide") +
                           " something.";
    }
    textWrapped(msg, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 3, 5);
}

void DigApp::drawEnd() {
    const Dig& g = m_g;
    bool won = g.state == Dig::WON;
    head(won ? "Wonderful things" : "The season is over");
    int y = HEADER_H + 10;
    text(won ? "The site is cleared" : "The money has run out", MARGIN, y, FONT_BODY, BLACK, true);
    textRight(won ? GameKit::plural(g.daysLeft(), "day", "days") + " in hand" : std::to_string(g.found()) + " of 10 found",
              W - MARGIN, y, FONT_BODY, DARK);
    drawLegend(y + lineHeight(FONT_BODY) + 8);
    drawSite(true);

    const char* story = won ? "By candlelight you look through a hole in the sealed door. \"Can you see anything?\" "
                              "\"Yes, wonderful things.\""
                            : "The workmen are paid off and the concession lapses. Whatever still lies under the rubble "
                              "will wait for someone else.";
    y = textWrapped(story, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 3, 5) + 4;
    std::string rec = "Cleared " + std::to_string(m_won[g.level]) + " of " + GameKit::plural(m_played[g.level], "dig", "digs");
    if (m_newBest) rec += "  \xC2\xB7  a new best!";
    text(rec, MARGIN, y, SMALL, DARK, true);
    endButtons(won ? "Dig again" : "Try again", A_AGAIN);
}
