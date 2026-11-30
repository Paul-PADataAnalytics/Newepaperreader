#include "FifteenApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Fifteen;

namespace {
enum Action { A_SIZE = 1, A_AGAIN = A_SIZE + 3 };

const char* const kSize[3] = {"Eight", "Fifteen", "Twenty-four"};
const char* const kSizeDetail[3] = {"Three by three: a gentle start", "Four by four: the puzzle of 1880",
                                    "Five by five: an evening's work"};

constexpr int kBoard = 480;
constexpr int kBoardX = (W - kBoard) / 2;
constexpr int kBoardY = HEADER_H + 66;
constexpr int kBelow = kBoardY + kBoard + 24;
} // namespace

void FifteenApp::io(GameArchive& a) {
    a(m_solved);
    a(m_bestMoves);
    a(m_bestTime);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void FifteenApp::forget() {
    m_g = Fifteen();
    m_active = false;
    for (int i = 0; i < SIZES; i++) m_solved[i] = m_bestMoves[i] = m_bestTime[i] = 0;
}

const GameShell::HelpPage* FifteenApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Sliding the tiles",
         "Tap a tile in the same row or column as the empty space and it slides towards the space, pushing "
         "along any tiles in between.\n"
         "Put the tiles in order, reading across each row from the top, with the empty space in the bottom "
         "right corner. Tiles already in their places are shaded."},
        {"Moves and time",
         "Each tile slid counts as a move. The clock runs only while the board is being played, and stops if "
         "the puzzle is left on the table.\n"
         "Every shuffle here can be solved. The famous prize of 1880 was for a board with only the 14 and "
         "the 15 changed over, which cannot."},
    };
    count = 2;
    return pages;
}

void FifteenApp::begin(int side) {
    m_g.start(side, m_rng);
    m_clock = GameKit::PlayClock();
    m_active = true;
    m_newBest = false;
    show(BOARD);
}

bool FifteenApp::onTap(int x, int y) {
    if (m_screen != BOARD) return false;
    Rect board(kBoardX, kBoardY, kBoard, kBoard);
    if (!board.contains(x, y)) return false;
    int ts = kBoard / m_g.side;
    int col = (x - kBoardX) / ts, row = (y - kBoardY) / ts;
    if (col >= m_g.side || row >= m_g.side) return false;
    if (!m_g.tap(row * m_g.side + col)) return false;
    if (!m_g.solved()) {
        render();
        return true;
    }
    m_clock.stop();
    int i = m_g.side - 3, secs = (int)m_clock.seconds;
    if (secs < 1) secs = 1;
    m_solved[i]++;
    m_newBest = m_bestMoves[i] == 0 || m_g.moves < m_bestMoves[i];
    if (m_newBest) m_bestMoves[i] = m_g.moves;
    if (m_bestTime[i] == 0 || secs < m_bestTime[i]) m_bestTime[i] = secs;
    m_active = false;
    show(END);
    return true;
}

void FifteenApp::onAction(int action) {
    if (action >= A_SIZE && action < A_SIZE + SIZES) begin(action - A_SIZE + 3);
    else if (action == A_AGAIN) begin(m_g.side);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void FifteenApp::drawBoard() {
    int side = m_g.side, n = side * side, ts = kBoard / side;
    float size = side == 3 ? 72.0f : (side == 4 ? 56.0f : 44.0f);
    fillRoundRect(kBoardX - 8, kBoardY - 8, kBoard + 16, kBoard + 16, 14, BLACK);
    fillRoundRect(kBoardX - 4, kBoardY - 4, kBoard + 8, kBoard + 8, 10, LIGHT);
    for (int i = 0; i < n; i++) {
        int v = m_g.tile[i];
        if (!v) continue;
        Rect r(kBoardX + (i % side) * ts + 3, kBoardY + (i / side) * ts + 3, ts - 6, ts - 6);
        bool home = v == i + 1;
        fillRoundRect(r.x, r.y, r.w, r.h, 12, BLACK);
        fillRoundRect(r.x + 3, r.y + 3, r.w - 6, r.h - 6, 9, home ? PALE : WHITE);
        textCentered(std::to_string(v), r.x + r.w / 2, r.y + (r.h - lineHeight(size)) / 2, size, BLACK, true);
    }
}

void FifteenApp::drawScreen() {
    int i = m_g.side - 3;
    if (m_screen == BOARD) {
        head(kSize[i], "Rules");
        int y = HEADER_H + 12;
        text(GameKit::plural(m_g.moves, "move", "moves"), MARGIN, y, FONT_BODY, BLACK, true);
        textRight(GameKit::clockText((int)m_clock.seconds), W - MARGIN, y, FONT_BODY, DARK);
        drawBoard();
        textWrapped("Tap a tile in line with the space to slide it.", MARGIN, kBelow, W - 2 * MARGIN, SMALL, DARK, 2, 5);
        if (m_bestMoves[i])
            text("Best: " + GameKit::plural(m_bestMoves[i], "move", "moves") + ", " + GameKit::clockText(m_bestTime[i]), MARGIN,
                 kBelow + lineHeight(SMALL) + 10, SMALL, DARK);
    } else if (m_screen == END) {
        head("In order");
        int y = HEADER_H + 12;
        text(GameKit::plural(m_g.moves, "move", "moves"), MARGIN, y, FONT_BODY, BLACK, true);
        textRight(GameKit::clockText((int)m_clock.seconds), W - MARGIN, y, FONT_BODY, BLACK, true);
        drawBoard();
        y = textWrapped("Every tile in its place. In 1880 they said the puzzle drove men from their work and "
                        "preachers from their pulpits.",
                        MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 3, 5) + 4;
        text(m_newBest ? "Your fewest moves yet!" : "Best: " + GameKit::plural(m_bestMoves[i], "move", "moves") + ", " +
                                                        GameKit::clockText(m_bestTime[i]),
             MARGIN, y, SMALL, DARK, true);
        endButtons("Shuffle again", A_AGAIN);
    } else {
        TitleInfo t;
        t.icon = ICON_FIFTEEN;
        t.intro = "Boston, 1880. A little tray of numbered blocks has become a mania: fifteen tiles, one empty space, "
                  "and the whole country sliding them about. Put them in order.";
        t.continueDetail = std::string(kSize[i]) + "  \xC2\xB7  " + GameKit::plural(m_g.moves, "move", "moves") + "  \xC2\xB7  " +
                           GameKit::clockText((int)m_clock.seconds);
        t.optionsLabel = m_active ? "New shuffle (abandons this one)" : "How many tiles?";
        for (int k = 0; k < SIZES; k++) {
            TitleOption o;
            o.title = kSize[k];
            o.detail = kSizeDetail[k];
            if (m_solved[k]) {
                o.detail = "Solved " + std::to_string(m_solved[k]) + "  \xC2\xB7  best " + GameKit::plural(m_bestMoves[k], "move", "moves") +
                           ", " + GameKit::clockText(m_bestTime[k]);
            }
            o.action = A_SIZE + k;
            t.options.push_back(o);
        }
        drawTitle(t);
    }
}
