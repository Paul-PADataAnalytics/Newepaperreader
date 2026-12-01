#include "LampsApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Lamps;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + Lamps::LEVELS };

const char* const kLevel[Lamps::LEVELS] = {"A court", "A square", "The whole of Pall Mall"};
const char* const kLevelDetail[Lamps::LEVELS] = {"Sixteen lamps, set with four touches", "Twenty-five lamps, set with six",
                                                 "Twenty-five lamps, set with ten"};

constexpr int kTop = HEADER_H + 70;

int cellFor(int side) { return side <= 4 ? 112 : 92; }

void lamp(int cx, int cy, int r, bool lit) {
    if (!lit) {
        fillCircle(cx, cy, r, BLACK);
        fillCircle(cx, cy, r - 4, DARK);
        return;
    }
    // A flame in its glass, with rays.
    for (int i = 0; i < 8; i++) {
        static const int kDx[8] = {100, 71, 0, -71, -100, -71, 0, 71};
        static const int kDy[8] = {0, 71, 100, 71, 0, -71, -100, -71};
        line(cx + kDx[i] * (r + 3) / 100, cy + kDy[i] * (r + 3) / 100, cx + kDx[i] * (r + 11) / 100, cy + kDy[i] * (r + 11) / 100, 3, BLACK);
    }
    fillCircle(cx, cy, r, BLACK);
    fillCircle(cx, cy, r - 3, WHITE);
    GameKit::fillTriangle(cx - r / 3, cy + r / 4, cx + r / 3, cy + r / 4, cx, cy - r / 2, BLACK);
    fillCircle(cx, cy + r / 4, r / 3, BLACK);
}
} // namespace

void LampsApp::io(GameArchive& a) {
    a(m_solved);
    a(m_best);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void LampsApp::forget() {
    m_g = Lamps();
    m_active = false;
    for (int i = 0; i < Lamps::LEVELS; i++) m_solved[i] = m_best[i] = 0;
}

const GameShell::HelpPage* LampsApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The contrary lamps",
         "Touch a lamp and it changes: a dark one lights, a lit one goes out. So do the lamps directly above, "
         "below, left and right of it.\n"
         "The street is done when every lamp is alight."},
        {"Two things worth knowing",
         "Touching the same lamp twice puts everything back as it was, so no lamp ever needs touching more than "
         "once. And the order of your touches makes no difference at all, only which lamps you touch.\n"
         "Each street was put out with a known number of touches, so it can be lit again with as few. Fewest "
         "touches is the record."},
    };
    count = 2;
    return pages;
}

void LampsApp::begin(int level) {
    m_g.start(level, m_rng);
    m_active = true;
    m_newBest = false;
    show(STREET);
}

bool LampsApp::onTap(int x, int y) {
    if (m_screen < PLAY || m_g.solved()) return false;
    int cell = cellFor(m_g.side), x0 = (W - cell * m_g.side) / 2;
    if (x < x0 || y < kTop) return false;
    int c = (x - x0) / cell, r = (y - kTop) / cell;
    if (c >= m_g.side || r >= m_g.side) return false;
    m_g.press(r, c);
    if (!m_g.solved()) {
        render();
        return true;
    }
    int lvl = m_g.level;
    m_solved[lvl]++;
    m_newBest = m_best[lvl] == 0 || m_g.presses < m_best[lvl];
    if (m_newBest) m_best[lvl] = m_g.presses;
    m_active = false;
    show(END);
    return true;
}

void LampsApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + Lamps::LEVELS) begin(action - A_LEVEL);
    else if (action == A_AGAIN) begin(m_g.level);
}

void LampsApp::drawLamps() {
    const Lamps& g = m_g;
    int cell = cellFor(g.side), x0 = (W - cell * g.side) / 2;
    fillRoundRect(x0 - 8, kTop - 8, cell * g.side + 16, cell * g.side + 16, 14, PALE);
    for (int r = 0; r < g.side; r++)
        for (int c = 0; c < g.side; c++)
            lamp(x0 + c * cell + cell / 2, kTop + r * cell + cell / 2, cell / 2 - 18, g.lit[r * Lamps::MAX + c]);
}

void LampsApp::drawScreen() {
    const Lamps& g = m_g;
    if (m_screen >= PLAY) {
        bool done = g.solved();
        head(done ? "Every lamp alight" : kLevel[g.level], done ? nullptr : "Rules");
        int y = HEADER_H + 14;
        text(done ? "Lit in " + GameKit::plural(g.presses, "touch", "touches") : GameKit::plural(g.dark(), "lamp", "lamps") + " dark", MARGIN,
             y, FONT_BODY, BLACK, true);
        textRight(done ? "set with " + std::to_string(g.par) : GameKit::plural(g.presses, "touch", "touches"), W - MARGIN, y, FONT_BODY, DARK);
        drawLamps();
        int below = kTop + cellFor(g.side) * g.side + 26;
        if (!done) {
            textWrapped("The street was put out with " + std::to_string(g.par) + " touches. A touch changes the lamp and its neighbours.",
                        MARGIN, below, W - 2 * MARGIN, SMALL, DARK, 3, 5);
            return;
        }
        below = textWrapped(g.presses <= g.par ? "Not a touch wasted. The crowd that came to stare at Mr Winsor's gas lights goes home "
                                                 "content."
                                               : "Pall Mall is as bright as day, and the crowd that came to stare at Mr Winsor's gas "
                                                 "lights can see one another's faces.",
                            MARGIN, below, W - 2 * MARGIN, SMALL, INK, 3, 5) + 4;
        text(m_newBest ? "Your fewest touches yet!" : "Fewest " + std::to_string(m_best[g.level]) + "  \xC2\xB7  " +
                                                          std::to_string(m_solved[g.level]) + " lit",
             MARGIN, below, SMALL, DARK, true);
        endButtons("Another street", A_AGAIN);
        return;
    }
    TitleInfo t;
    t.icon = ICON_LAMP;
    t.intro = "London, 1807. Pall Mall is the first street in the world to be lit by gas, and the lamps are contrary "
              "things: touch one with your pole and its neighbours change as well.";
    t.continueDetail = std::string(kLevel[g.level]) + "  \xC2\xB7  " + GameKit::plural(g.dark(), "lamp", "lamps") + " dark";
    t.optionsLabel = m_active ? "New street (abandons this one)" : "Where shall we light?";
    for (int i = 0; i < Lamps::LEVELS; i++) {
        TitleOption o;
        o.title = kLevel[i];
        o.detail = kLevelDetail[i];
        if (m_solved[i]) o.detail = "Lit " + std::to_string(m_solved[i]) + "  \xC2\xB7  fewest " + GameKit::plural(m_best[i], "touch", "touches");
        o.action = A_LEVEL + i;
        t.options.push_back(o);
    }
    drawTitle(t);
}
