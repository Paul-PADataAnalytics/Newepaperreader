#include "PegsApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Pegs;

namespace {
enum Action { A_PUZZLE = 1, A_PICK = A_PUZZLE + Pegs::PUZZLES, A_NEXT, A_UNDO, A_RESTART };

const char* const kPuzzle[Pegs::PUZZLES] = {"The Cross", "The Plus", "The Fireplace", "The Pyramid",
                                            "The Arrow", "The Diamond", "The Full Board"};

constexpr int kCell = 68;
constexpr int kBoardX = (W - Pegs::SIDE * kCell) / 2;
constexpr int kBoardY = HEADER_H + 60;
constexpr int kBelow = kBoardY + Pegs::SIDE * kCell + 10;

int startPegs(int puzzle) {
    int n = 0;
    for (const char* p = Pegs::pattern(puzzle); *p; p++) n += *p == 'o' ? 1 : 0;
    return n;
}
} // namespace

void PegsApp::io(GameArchive& a) {
    for (int i = 0; i < Pegs::PUZZLES; i++) a.ranged(m_best[i], 0, 32);
    a(m_solved);
    a(m_active);
    a.ranged(m_sel, -1, Pegs::CELLS - 1);
    m_g.io(a);
}

void PegsApp::forget() {
    m_g = Pegs();
    m_active = false;
    m_sel = -1;
    for (int i = 0; i < Pegs::PUZZLES; i++) {
        m_best[i] = 0;
        m_solved[i] = false;
    }
}

const GameShell::HelpPage* PegsApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Jumping",
         "A peg moves by jumping over the peg next to it, along a row or a column, into the empty hole "
         "just beyond. The peg that was jumped over is taken off the board.\n"
         "Tap a peg, and the holes it can reach are marked; then tap the hole it is to land in."},
        {"The aim",
         "Clear the board until a single peg is left, standing in the centre hole. Every pattern here can "
         "be finished that way.\n"
         "Undo takes back jumps one at a time, as far as you like. When no jump is left, the pegs still "
         "standing are your result; the fewest for each pattern is remembered."},
    };
    count = 2;
    return pages;
}

void PegsApp::onLeave() { m_sel = -1; }

int PegsApp::nextPuzzle() const {
    for (int i = 0; i < Pegs::PUZZLES; i++)
        if (!m_solved[i]) return i;
    return Pegs::PUZZLES - 1;
}

void PegsApp::begin(int puzzle) {
    m_g.start(puzzle);
    m_active = true;
    m_sel = -1;
    show(BOARD);
}

void PegsApp::afterJump() {
    m_sel = -1;
    if (!m_g.stuck()) {
        render();
        return;
    }
    int left = m_g.pegs(), p = m_g.puzzle;
    if (m_best[p] == 0 || left < m_best[p]) m_best[p] = left;
    if (m_g.solved()) {
        m_solved[p] = true;
        m_active = false;
        show(END);
    } else {
        render();
    }
}

bool PegsApp::onTap(int x, int y) {
    if (m_screen != BOARD) return false;
    Rect board(kBoardX, kBoardY, Pegs::SIDE * kCell, Pegs::SIDE * kCell);
    if (!board.contains(x, y)) return false;
    int c = ((y - kBoardY) / kCell) * Pegs::SIDE + (x - kBoardX) / kCell;
    if (!Pegs::onBoard(c)) return false;
    if (m_sel >= 0 && m_g.canJump(m_sel, c)) {
        m_g.jump(m_sel, c);
        afterJump();
        return true;
    }
    if (m_g.cell[c] != Pegs::PEG) {
        if (m_sel < 0) return false;
        m_sel = -1;
        render();
        return true;
    }
    int sel = (m_g.jumpsFrom(c, nullptr) == 0 || c == m_sel) ? -1 : c;
    if (sel == m_sel) return false;
    m_sel = sel;
    render();
    return true;
}

void PegsApp::onAction(int action) {
    if (action >= A_PUZZLE && action < A_PUZZLE + Pegs::PUZZLES) {
        begin(action - A_PUZZLE);
    } else if (action == A_PICK) {
        show(PICK);
    } else if (action == A_NEXT) {
        begin(m_g.puzzle + 1 < Pegs::PUZZLES ? m_g.puzzle + 1 : 0);
    } else if (action == A_UNDO) {
        if (m_g.undo()) {
            m_sel = -1;
            render();
        }
    } else if (action == A_RESTART) {
        begin(m_g.puzzle);
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void PegsApp::drawScreen() {
    switch (m_screen) {
        case PICK: drawPick(); break;
        case BOARD: drawPlay(); break;
        case END: drawEnd(); break;
        default: {
            TitleInfo t;
            t.icon = ICON_PEGS;
            t.intro = "Versailles, 1697. The ladies of the court have a new amusement: a board of holes and a handful "
                      "of pegs, to be played alone. Jump one peg over another until a single peg is left.";
            int solved = 0;
            for (int i = 0; i < Pegs::PUZZLES; i++) solved += m_solved[i] ? 1 : 0;
            if (solved) t.record = std::to_string(solved) + " of " + std::to_string((int)Pegs::PUZZLES) + " patterns solved";
            t.continueDetail = std::string(kPuzzle[m_g.puzzle]) + "  \xC2\xB7  " + GameKit::plural(m_g.pegs(), "peg", "pegs") + " left";
            t.optionsLabel = m_active ? "Another pattern (abandons this one)" : "Set out the pegs";
            int next = nextPuzzle();
            TitleOption a = {kPuzzle[next], GameKit::plural(startPegs(next), "peg", "pegs") + (m_solved[next] ? "" : ", not yet solved"),
                             A_PUZZLE + next};
            TitleOption b = {"All seven patterns", "From the Cross to the Full Board", A_PICK};
            t.options.push_back(a);
            t.options.push_back(b);
            drawTitle(t);
        }
    }
}

void PegsApp::drawPick() {
    head("Patterns");
    for (int i = 0; i < Pegs::PUZZLES; i++) {
        Rect r(MARGIN, HEADER_H + 16 + i * 94, W - 2 * MARGIN, 84);
        std::string detail = GameKit::plural(startPegs(i), "peg", "pegs");
        if (m_solved[i]) detail += "  \xC2\xB7  solved";
        else if (m_best[i]) detail += "  \xC2\xB7  best: " + std::to_string(m_best[i]) + " left";
        option(r, kPuzzle[i], detail, A_PUZZLE + i);
        if (m_solved[i]) GameKit::tick(r.x + r.w - 56, r.y + 26, 30);
    }
}

void PegsApp::drawBoard(int y0) {
    int dests[4], n = m_sel >= 0 ? m_g.jumpsFrom(m_sel, dests) : 0;
    for (int c = 0; c < Pegs::CELLS; c++) {
        if (!Pegs::onBoard(c)) continue;
        int cx = kBoardX + (c % Pegs::SIDE) * kCell + kCell / 2, cy = y0 + (c / Pegs::SIDE) * kCell + kCell / 2;
        fillRoundRect(cx - kCell / 2 + 2, cy - kCell / 2 + 2, kCell - 4, kCell - 4, 10, PALE);
        bool target = false;
        for (int i = 0; i < n; i++) target = target || dests[i] == c;
        if (m_g.cell[c] == Pegs::PEG) {
            if (c == m_sel) {
                fillCircle(cx, cy, 31, BLACK);
                fillCircle(cx, cy, 28, PALE);
            }
            fillCircle(cx, cy, 23, BLACK);
            fillCircle(cx - 8, cy - 8, 5, DARK);
        } else if (target) {
            fillCircle(cx, cy, 23, BLACK);
            fillCircle(cx, cy, 19, WHITE);
            fillCircle(cx, cy, 6, BLACK);
        } else {
            fillCircle(cx, cy, 11, MID);
            fillCircle(cx, cy, 8, WHITE);
        }
    }
}

void PegsApp::drawPlay() {
    head(kPuzzle[m_g.puzzle], "Rules");
    int y = HEADER_H + 10;
    text(GameKit::plural(m_g.pegs(), "peg", "pegs"), MARGIN, y, FONT_BODY, BLACK, true);
    textRight(GameKit::plural(m_g.moves, "jump", "jumps"), W - MARGIN, y, FONT_BODY, DARK);
    drawBoard(kBoardY);

    std::string msg;
    bool stuck = m_g.stuck();
    if (m_g.solved()) {
        msg = "One peg, in the centre hole: solved.";
    } else if (stuck) {
        msg = m_g.pegs() == 1 ? "One peg left, but not in the centre hole. Undo a few jumps, or start again."
                              : "No jump is left, and " + std::to_string(m_g.pegs()) + " pegs remain. Undo a few jumps, or start again.";
    } else if (m_sel >= 0) {
        msg = "Tap the hole this peg is to land in.";
    } else {
        msg = "Tap a peg to jump it over its neighbour. Finish with one peg, in the centre.";
    }
    textWrapped(msg, MARGIN, kBelow, W - 2 * MARGIN, SMALL, stuck ? BLACK : INK, 3, 5);

    int by = H - 16 - 68;
    Rect undo(MARGIN, by, (W - 2 * MARGIN - 16) / 2, 68);
    Rect again(undo.x + undo.w + 16, by, undo.w, 68);
    button(undo, "Undo", A_UNDO, stuck, m_g.moves > 0);
    button(again, "Start again", A_RESTART, false, m_g.moves > 0);
}

void PegsApp::drawEnd() {
    head("Solved");
    int y = HEADER_H + 10;
    text(kPuzzle[m_g.puzzle], MARGIN, y, FONT_BODY, BLACK, true);
    textRight(GameKit::plural(m_g.moves, "jump", "jumps"), W - MARGIN, y, FONT_BODY, DARK);
    drawBoard(kBoardY);
    int solved = 0;
    for (int i = 0; i < Pegs::PUZZLES; i++) solved += m_solved[i] ? 1 : 0;
    y = textWrapped("One peg, in the centre hole. The Princesse de Soubise herself could do no better.", MARGIN, kBelow,
                    W - 2 * MARGIN, SMALL, INK, 3, 5) + 4;
    text(std::to_string(solved) + " of " + std::to_string((int)Pegs::PUZZLES) + " patterns solved", MARGIN, y, SMALL, DARK, true);
    endButtons(m_g.puzzle + 1 < Pegs::PUZZLES ? "Next pattern" : "First pattern", A_NEXT, "Patterns", A_PICK);
}
