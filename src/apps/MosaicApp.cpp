#include "MosaicApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Nonogram;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + Nonogram::LEVELS, A_TILE, A_BARE };

const char* const kLevel[Nonogram::LEVELS] = {"A threshold", "A panel", "A floor"};
const char* const kLevelDetail[Nonogram::LEVELS] = {"Six tiles by six", "Eight by eight", "Ten by ten: small tiles, steady hands"};
} // namespace

void MosaicApp::io(GameArchive& a) {
    a(m_solved);
    a(m_best);
    a(m_active);
    a(m_bare);
    a(m_newBest);
    a.ranged(m_level, 0, Nonogram::LEVELS - 1);
    m_g.io(a);
    if (!a.writing() && m_g.side != Nonogram::sideFor(m_level)) a.fail();
}

void MosaicApp::forget() {
    m_g = Nonogram();
    m_level = 0;
    m_active = m_bare = false;
    for (int i = 0; i < Nonogram::LEVELS; i++) m_solved[i] = m_best[i] = 0;
}

const GameShell::HelpPage* MosaicApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The mason's tally",
         "The numbers beside a row, or above a column, are the lengths of its runs of dark tiles, in order. "
         "2 1 means a run of two, then at least one gap, then a single tile.\n"
         "With Lay tiles chosen, tap a square to lay a dark tile, and again to lift it. With Mark bare "
         "chosen, a tap puts a dot on a square you know is empty."},
        {"Working it out",
         "Start with the largest numbers. In a row of six, a run of five must cover the middle four squares "
         "wherever it lies; a run of six fills the row.\n"
         "A tally turns grey when its row or column agrees with it. The floor is finished when every tally "
         "is grey. It can always be done without guessing."},
    };
    count = 2;
    return pages;
}

void MosaicApp::begin(int level) {
    m_level = level;
    m_g.generate(level, m_rng);
    m_clock = GameKit::PlayClock();
    m_active = true;
    m_bare = false;
    m_newBest = false;
    show(FLOOR);
}

// Tile size, the width of the tallies, and the top-left corner of the floor.
void MosaicApp::geometry(int& cell, int& clue, int& x0, int& y0) const {
    int side = m_g.side;
    cell = side <= 6 ? 60 : (side <= 8 ? 46 : 38);
    int per = side <= 6 ? 28 : (side <= 8 ? 24 : 22);
    clue = ((side + 1) / 2) * per;
    x0 = (W - clue - side * cell) / 2 + clue;
    y0 = HEADER_H + 54 + clue;
}

bool MosaicApp::onTap(int x, int y) {
    if (m_screen < PLAY || m_g.solved()) return false;
    int cell, clue, x0, y0;
    geometry(cell, clue, x0, y0);
    if (x < x0 || y < y0) return false;
    int c = (x - x0) / cell, r = (y - y0) / cell;
    if (c >= m_g.side || r >= m_g.side) return false;
    int now = m_g.cell[m_g.at(r, c)];
    int want = m_bare ? (now == Nonogram::BARE ? Nonogram::OPEN : Nonogram::BARE)
                      : (now == Nonogram::TILE ? Nonogram::OPEN : Nonogram::TILE);
    m_g.set(r, c, want);
    if (!m_g.solved()) {
        render();
        return true;
    }
    m_clock.stop();
    int secs = (int)m_clock.seconds;
    if (secs < 1) secs = 1;
    m_solved[m_level]++;
    m_newBest = m_best[m_level] == 0 || secs < m_best[m_level];
    if (m_newBest) m_best[m_level] = secs;
    m_active = false;
    show(END);
    return true;
}

void MosaicApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + Nonogram::LEVELS) {
        begin(action - A_LEVEL);
    } else if (action == A_AGAIN) {
        begin(m_level);
    } else if (action == A_TILE || action == A_BARE) {
        bool bare = action == A_BARE;
        if (bare != m_bare) {
            m_bare = bare;
            render();
        }
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void MosaicApp::drawFloor(bool finished) {
    const Nonogram& g = m_g;
    int cell, clue, x0, y0, side = g.side;
    geometry(cell, clue, x0, y0);
    float size = side <= 6 ? 26.0f : (side <= 8 ? 22.0f : 20.0f);
    int per = clue / ((side + 1) / 2);
    int runs[Nonogram::MAX_RUNS + 1];
    for (int i = 0; i < side; i++) {
        // The tally for row i, right-aligned against the floor.
        int n = g.clue(true, i, runs);
        bool done = g.lineDone(true, i);
        int cy = y0 + i * cell + (cell - lineHeight(size)) / 2;
        for (int k = 0; k < n; k++)
            textCentered(std::to_string(runs[k]), x0 - 8 - (n - 1 - k) * per - per / 2 + 4, cy, size, done ? MID : BLACK, !done);
        if (n == 0) textCentered("0", x0 - 8 - per / 2 + 4, cy, size, done ? MID : BLACK, !done);
        // And for column i, stacked above it.
        n = g.clue(false, i, runs);
        done = g.lineDone(false, i);
        int cx = x0 + i * cell + cell / 2;
        for (int k = 0; k < n; k++)
            textCentered(std::to_string(runs[k]), cx, y0 - 6 - (n - k) * per + (per - lineHeight(size)) / 2, size, done ? MID : BLACK, !done);
        if (n == 0) textCentered("0", cx, y0 - 6 - per + (per - lineHeight(size)) / 2, size, done ? MID : BLACK, !done);
    }
    for (int r = 0; r < side; r++) {
        for (int c = 0; c < side; c++) {
            Rect q(x0 + c * cell, y0 + r * cell, cell, cell);
            int v = g.cell[g.at(r, c)];
            if (finished && v != Nonogram::TILE) v = Nonogram::OPEN;
            if (v == Nonogram::TILE) fillRoundRect(q.x + 2, q.y + 2, q.w - 3, q.h - 3, 4, BLACK);
            else if (v == Nonogram::BARE) fillCircle(q.x + cell / 2, q.y + cell / 2, cell / 10 + 1, DARK);
        }
    }
    for (int i = 0; i <= side; i++) {
        int t = (i % 5 == 0 || i == side) ? 2 : 1;
        uint8_t col = t == 2 ? BLACK : MID;
        fillRect(x0 + i * cell - t / 2, y0, t, side * cell, col);
        fillRect(x0, y0 + i * cell - t / 2, side * cell, t, col);
    }
    strokeRoundRect(x0 - 3, y0 - 3, side * cell + 6, side * cell + 6, 4, 3, BLACK);
}

void MosaicApp::drawScreen() {
    const Nonogram& g = m_g;
    if (m_screen >= PLAY) {
        bool finished = g.solved();
        head(finished ? "The floor is laid" : kLevel[m_level], finished ? nullptr : "Rules");
        int y = HEADER_H + 10;
        int done = 0;
        for (int i = 0; i < g.side; i++) done += (g.lineDone(true, i) ? 1 : 0) + (g.lineDone(false, i) ? 1 : 0);
        text(finished ? kLevel[m_level] : std::to_string(done) + " of " + std::to_string(2 * g.side) + " tallies met", MARGIN, y, FONT_BODY,
             BLACK, true);
        textRight(GameKit::clockText((int)m_clock.seconds), W - MARGIN, y, FONT_BODY, finished ? BLACK : DARK, finished);
        drawFloor(finished);
        if (finished) {
            int cell, clue, x0, y0;
            geometry(cell, clue, x0, y0);
            int by = y0 + g.side * cell + 16;
            by = textWrapped("Every tessera in its place. When the ash is cleared away, eighteen centuries from now, they "
                             "will find it just as you left it.",
                             MARGIN, by, W - 2 * MARGIN, SMALL, INK, 3, 5) + 4;
            text(m_newBest ? "Your quickest yet!" : "Best " + GameKit::clockText(m_best[m_level]) + "  \xC2\xB7  " +
                                                        std::to_string(m_solved[m_level]) + " laid",
                 MARGIN, by, SMALL, DARK, true);
            endButtons("Another floor", A_AGAIN);
            return;
        }
        Rect seg(MARGIN, H - 16 - 64, W - 2 * MARGIN, 64);
        segmented(seg, {"Lay tiles", "Mark bare"}, m_bare ? 1 : 0, FONT_BODY);
        addButton(Rect(seg.x, seg.y - 8, seg.w / 2, seg.h + 16), A_TILE);
        addButton(Rect(seg.x + seg.w / 2, seg.y - 8, seg.w / 2, seg.h + 16), A_BARE);
        return;
    }
    TitleInfo t;
    t.icon = ICON_MOSAIC;
    t.intro = "Pompeii, in the summer of the year 79. The master mosaicist has left you his tally of dark tiles for "
              "every row and column, and gone to the baths. The floor is to be finished by nightfall.";
    t.continueDetail = std::string(kLevel[m_level]) + "  \xC2\xB7  " + GameKit::clockText((int)m_clock.seconds);
    t.optionsLabel = m_active ? "New floor (abandons this one)" : "How large a floor?";
    for (int i = 0; i < Nonogram::LEVELS; i++) {
        TitleOption o;
        o.title = kLevel[i];
        o.detail = kLevelDetail[i];
        if (m_solved[i]) o.detail = "Laid " + std::to_string(m_solved[i]) + "  \xC2\xB7  best " + GameKit::clockText(m_best[i]);
        o.action = A_LEVEL + i;
        t.options.push_back(o);
    }
    drawTitle(t);
}
