#include "RutherfordApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::BlackBox;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + BlackBox::LEVELS, A_DECLARE };

const char* const kLevel[BlackBox::LEVELS] = {"Four atoms", "Five atoms"};

constexpr int kCell = 46;
constexpr int kFoilX = (W - kCell * (BlackBox::N + 2)) / 2 + kCell;  // the foil itself; ports lie one square outside
constexpr int kFoilY = HEADER_H + 62 + kCell;
constexpr int kBelow = kFoilY + kCell * (BlackBox::N + 1) + 10;

Rect squareAt(int x, int y) { return Rect(kFoilX + x * kCell, kFoilY + y * kCell, kCell, kCell); }

// One port's mark: what came of the particle fired from it.
void portMark(const Rect& r, int result, int label, bool latest) {
    Rect in(r.x + 4, r.y + 4, r.w - 8, r.h - 8);
    if (result == BlackBox::UNUSED) {
        fillCircle(r.x + r.w / 2, r.y + r.h / 2, 4, MID);
        return;
    }
    std::string s = result == BlackBox::HIT ? "A" : (result == BlackBox::REFLECT ? "R" : std::to_string(label));
    bool dark = result == BlackBox::HIT;
    fillRoundRect(in.x, in.y, in.w, in.h, 8, BLACK);
    if (!dark) fillRoundRect(in.x + (latest ? 4 : 2), in.y + (latest ? 4 : 2), in.w - (latest ? 8 : 4), in.h - (latest ? 8 : 4), 6, WHITE);
    textCentered(s, r.x + r.w / 2, r.y + (r.h - lineHeight(22)) / 2, 22, dark ? WHITE : BLACK, true);
}
} // namespace

void RutherfordApp::io(GameArchive& a) {
    a(m_played);
    a(m_perfect);
    a(m_best);
    a(m_active);
    a(m_newBest);
    a.ranged(m_last, -1, BlackBox::PORTS - 1);
    m_g.io(a);
}

void RutherfordApp::forget() {
    m_g = BlackBox();
    m_active = false;
    m_last = -1;
    for (int i = 0; i < BlackBox::LEVELS; i++) m_played[i] = m_perfect[i] = m_best[i] = 0;
}

const GameShell::HelpPage* RutherfordApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Firing particles",
         "Tap a dot on the edge to fire a particle straight in from there. One of three things happens.\n"
         "A: absorbed. It struck an atom head on.\n"
         "R: returned. It came back out where it went in.\n"
         "A number: it came out somewhere else, and both ends of its path carry that number."},
        {"How atoms turn a particle",
         "A particle about to pass an atom diagonally ahead of it is turned a right angle away from that "
         "atom, and goes on.\n"
         "With an atom diagonally ahead on both sides it is turned right round. An atom at the very edge, "
         "beside the square it would enter by, sends it back at once. Both of these show as R."},
        {"Declaring",
         "Tap squares of the foil to mark where you think the atoms are, and tap again to unmark. When you "
         "have marked them all, Declare.\n"
         "Each particle costs a point, two if it came out elsewhere. Each mark in the wrong place costs "
         "five. The lowest score is best."},
    };
    count = 3;
    return pages;
}

void RutherfordApp::drawHelpExtra(int page, int y) {
    if (page != 1) return;
    // One atom, and a particle turned aside by it.
    const int cs = 48, x0 = (W - 5 * cs) / 2;
    for (int i = 0; i <= 5; i++) {
        fillRect(x0 + i * cs, y, 1, 3 * cs, MID);
        if (i <= 3) fillRect(x0, y + i * cs, 5 * cs, 1, MID);
    }
    fillCircle(x0 + 3 * cs + cs / 2, y + 2 * cs + cs / 2, 15, BLACK);
    int py = y + cs + cs / 2;
    line(x0 - 30, py, x0 + 2 * cs + cs / 2, py, 3, BLACK);
    line(x0 + 2 * cs + cs / 2, py, x0 + 2 * cs + cs / 2, y - 26, 3, BLACK);
    GameKit::fillTriangle(x0 + 2 * cs + cs / 2 - 8, y - 20, x0 + 2 * cs + cs / 2 + 8, y - 20, x0 + 2 * cs + cs / 2, y - 34, BLACK);
}

void RutherfordApp::begin(int level) {
    m_g.start(level, m_rng);
    m_active = true;
    m_last = -1;
    m_newBest = false;
    show(FOIL);
}

bool RutherfordApp::onTap(int x, int y) {
    if (m_screen < PLAY || m_g.declared) return false;
    int cx = (x - kFoilX + kCell) / kCell - 1, cy = (y - kFoilY + kCell) / kCell - 1;
    if (x < kFoilX - kCell || y < kFoilY - kCell) return false;
    if (cx >= 0 && cy >= 0 && cx < BlackBox::N && cy < BlackBox::N) {
        m_g.toggle(cy * BlackBox::N + cx);
        render();
        return true;
    }
    int p = BlackBox::portAt(cx, cy);
    if (p < 0 || !m_g.fire(p)) return false;
    m_last = p;
    render();
    return true;
}

void RutherfordApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + BlackBox::LEVELS) {
        begin(action - A_LEVEL);
    } else if (action == A_AGAIN) {
        begin(m_g.level);
    } else if (action == A_DECLARE) {
        if (!m_g.declare()) return;
        int lvl = m_g.level, pts = m_g.points();
        m_played[lvl]++;
        if (m_g.wrong() == 0) m_perfect[lvl]++;
        m_newBest = m_g.wrong() == 0 && (m_best[lvl] == 0 || pts + 1 < m_best[lvl]);
        if (m_newBest) m_best[lvl] = pts + 1;
        m_active = false;
        show(END);
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void RutherfordApp::drawFoil(bool reveal) {
    const BlackBox& g = m_g;
    const int N = BlackBox::N;
    fillRect(kFoilX, kFoilY, N * kCell, N * kCell, PALE);
    for (int i = 1; i < N; i++) {
        fillRect(kFoilX + i * kCell, kFoilY, 1, N * kCell, MID);
        fillRect(kFoilX, kFoilY + i * kCell, N * kCell, 1, MID);
    }
    strokeRoundRect(kFoilX - 3, kFoilY - 3, N * kCell + 6, N * kCell + 6, 4, 3, BLACK);
    for (int c = 0; c < BlackBox::CELLS; c++) {
        Rect r = squareAt(c % N, c / N);
        int cx = r.x + kCell / 2, cy = r.y + kCell / 2;
        if (reveal && g.atom[c]) {
            fillCircle(cx, cy, 16, g.mark[c] ? BLACK : DARK);
            if (!g.mark[c]) fillCircle(cx, cy, 6, WHITE);  // one you missed
        } else if (g.mark[c]) {
            fillCircle(cx, cy, 16, BLACK);
            fillCircle(cx, cy, 12, WHITE);
            if (reveal) {  // a mark with nothing under it
                line(r.x + 10, r.y + 10, r.x + kCell - 10, r.y + kCell - 10, 3, BLACK);
                line(r.x + kCell - 10, r.y + 10, r.x + 10, r.y + kCell - 10, 3, BLACK);
            }
        }
    }
    for (int p = 0; p < BlackBox::PORTS; p++) {
        int x, y, dx, dy;
        BlackBox::port(p, x, y, dx, dy);
        bool latest = !reveal && (p == m_last || (m_last >= 0 && g.result[m_last] == p));
        portMark(squareAt(x, y), g.result[p], g.label[p], latest);
    }
}

void RutherfordApp::drawScreen() {
    const BlackBox& g = m_g;
    if (m_screen >= PLAY && !g.declared) {
        head(kLevel[g.level], "Rules");
        int y = HEADER_H + 10;
        text(GameKit::plural(g.rays, "particle", "particles") + ", " + GameKit::plural(g.points(), "point", "points"), MARGIN, y, FONT_BODY,
             BLACK, true);
        textRight(std::to_string(g.marks()) + " of " + std::to_string(g.atoms) + " marked", W - MARGIN, y, FONT_BODY, DARK);
        drawFoil(false);
        std::string msg = "Tap a dot on the edge to fire a particle; tap the foil to mark an atom.";
        if (m_last >= 0) {
            int r = g.result[m_last];
            msg = r == BlackBox::HIT ? "Absorbed: it struck an atom head on."
                : r == BlackBox::REFLECT ? "It came straight back out where it went in."
                                         : "It was turned aside, and came out at the other " + std::to_string((int)g.label[m_last]) + ".";
        }
        textWrapped(msg, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 2, 5);
        button(Rect(MARGIN, H - 16 - 68, W - 2 * MARGIN, 68),
               g.marks() == g.atoms ? "Declare" : "Mark " + GameKit::plural(g.atoms - g.marks(), "more atom", "more atoms") + " to declare",
               A_DECLARE, true, g.marks() == g.atoms);
    } else if (m_screen >= PLAY) {
        int wrong = g.wrong();
        head(wrong == 0 ? "Every atom found" : "Not quite");
        int y = HEADER_H + 10;
        text(GameKit::plural(g.points(), "point", "points"), MARGIN, y, FONT_BODY, BLACK, true);
        textRight(wrong == 0 ? "All correct" : GameKit::plural(wrong, "mark", "marks") + " misplaced", W - MARGIN, y, FONT_BODY, DARK);
        drawFoil(true);
        const char* story = wrong == 0 ? "\"It was as if you fired a fifteen-inch shell at a piece of tissue paper and it came back "
                                         "and hit you.\" Now you know what it hit."
                                       : "The solid dots are the atoms; the ringed ones you missed, and your crossed marks stood "
                                         "over nothing.";
        y = textWrapped(story, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 3, 5) + 4;
        std::string rec = "All found in " + std::to_string(m_perfect[g.level]) + " of " + GameKit::plural(m_played[g.level], "trial", "trials");
        if (m_newBest) rec += "  \xC2\xB7  a new best!";
        else if (m_best[g.level]) rec += "  \xC2\xB7  best " + std::to_string(m_best[g.level] - 1);
        text(rec, MARGIN, y, SMALL, DARK, true);
        endButtons("Another foil", A_AGAIN);
    } else {
        TitleInfo t;
        t.icon = ICON_ATOM;
        t.intro = "Manchester, 1911. Professor Rutherford fires particles at a leaf of gold foil. Most go straight "
                  "through; a few are turned aside; one in thousands comes straight back. Something small and hard "
                  "is in there.";
        t.continueDetail = std::string(kLevel[g.level]) + "  \xC2\xB7  " + GameKit::plural(g.rays, "particle", "particles") + " fired";
        t.optionsLabel = m_active ? "New foil (abandons this one)" : "How many atoms in the foil?";
        for (int i = 0; i < BlackBox::LEVELS; i++) {
            TitleOption o;
            o.title = kLevel[i];
            o.detail = i == 0 ? "The usual trial" : "Harder: paths cross and combine";
            if (m_played[i]) {
                o.detail = "All found in " + std::to_string(m_perfect[i]) + " of " + std::to_string(m_played[i]);
                if (m_best[i]) o.detail += "  \xC2\xB7  best " + GameKit::plural(m_best[i] - 1, "point", "points");
            }
            o.action = A_LEVEL + i;
            t.options.push_back(o);
        }
        drawTitle(t);
    }
}
