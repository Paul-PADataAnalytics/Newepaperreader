#include "MistressApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::FourRow;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + FourRow::LEVELS };

const char* const kLevel[FourRow::LEVELS] = {"The cabin boy", "The bosun", "The captain"};
const char* const kLevelDetail[FourRow::LEVELS] = {"Sees a four when it is there", "Looks a move ahead", "Looks six ahead, and waits"};
const char* const kAgainst[FourRow::LEVELS] = {"the cabin boy", "the bosun", "the captain"};

constexpr int kCell = 68;
constexpr int kBoardX = (W - FourRow::W * kCell) / 2;
constexpr int kBoardY = HEADER_H + 92;
constexpr int kBelow = kBoardY + FourRow::H * kCell + 30;

void disc(int cx, int cy, int r, int who) {
    if (who == FourRow::EMPTY) {
        fillCircle(cx, cy, r, WHITE);
        return;
    }
    fillCircle(cx, cy, r, BLACK);
    if (who == FourRow::READER) {
        fillCircle(cx, cy, r - 4, WHITE);
        fillCircle(cx, cy, r - 12, BLACK);
        fillCircle(cx, cy, r - 15, WHITE);
    }
}
} // namespace

void MistressApp::io(GameArchive& a) {
    a(m_won);
    a(m_lost);
    a(m_drawn);
    a(m_active);
    a.ranged(m_level, 0, FourRow::LEVELS - 1);
    m_g.io(a);
    a(m_note);
}

void MistressApp::forget() {
    m_g = FourRow();
    m_active = false;
    m_level = 0;
    m_note.clear();
    for (int i = 0; i < FourRow::LEVELS; i++) m_won[i] = m_lost[i] = m_drawn[i] = 0;
}

const GameShell::HelpPage* MistressApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Four in a row",
         "You play the dark discs and move first. Tap a column and your disc drops to the lowest empty place in "
         "it. Then the reader drops a light one.\n"
         "The first to have four discs in an unbroken line has won: upright, level or slanting. If the frame "
         "fills first, the game is drawn."},
        {"Playing well",
         "The middle column is worth most, since more fours pass through it than any other.\n"
         "Watch for a place where the other side would complete a four, and take it yourself. Better still, "
         "make two threats at once, for only one can be stopped. A threat that sits directly above another "
         "wins when the column fills up to it."},
    };
    count = 2;
    return pages;
}

void MistressApp::begin(int level) {
    m_g.start();
    m_level = level;
    m_active = true;
    m_note = "Your move: tap a column.";
    show(BOARD);
}

void MistressApp::finish() {
    if (m_g.winner == FourRow::YOU) m_won[m_level]++;
    else if (m_g.winner == FourRow::READER) m_lost[m_level]++;
    else m_drawn[m_level]++;
    m_active = false;
    show(END);
}

bool MistressApp::onTap(int x, int y) {
    if (m_screen < PLAY || m_g.winner != FourRow::EMPTY || m_g.turn != FourRow::YOU) return false;
    Rect board(kBoardX, kBoardY - 50, FourRow::W * kCell, FourRow::H * kCell + 60);
    if (!board.contains(x, y)) return false;
    int col = (x - kBoardX) / kCell;
    if (!m_g.drop(col)) return false;
    if (m_g.winner != FourRow::EMPTY) {
        finish();
        return true;
    }
    // Show the disc just dropped, then let the reader answer.
    m_note = "The reader is thinking...";
    render();
    int m = m_g.bestMove(m_level, m_rng);
    if (m < 0 || !m_g.drop(m)) {
        // Cannot happen while the frame has room; give the move back rather than hang.
        m_g.turn = FourRow::YOU;
        m_note = "Your move.";
        render();
        return true;
    }
    if (m_g.winner != FourRow::EMPTY) {
        finish();
        return true;
    }
    m_note = "The reader plays column " + std::to_string(m + 1) + ". Your move.";
    render();
    return true;
}

void MistressApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + FourRow::LEVELS) begin(action - A_LEVEL);
    else if (action == A_AGAIN) begin(m_level);
}

void MistressApp::drawBoard() {
    const FourRow& g = m_g;
    const int bw = FourRow::W * kCell, bh = FourRow::H * kCell;
    bool playing = g.winner == FourRow::EMPTY;
    // Column numbers, and a pointer over each column that will take a disc.
    for (int c = 0; c < FourRow::W; c++) {
        int cx = kBoardX + c * kCell + kCell / 2;
        bool open = playing && g.canDrop(c);
        textCentered(std::to_string(c + 1), cx, kBoardY - 46, 22, open ? BLACK : MID, open);
        if (open) GameKit::fillTriangle(cx - 8, kBoardY - 18, cx + 8, kBoardY - 18, cx, kBoardY - 8, DARK);
    }
    fillRoundRect(kBoardX - 8, kBoardY - 4, bw + 16, bh + 12, 14, BLACK);
    fillRoundRect(kBoardX - 5, kBoardY - 1, bw + 10, bh + 6, 11, LIGHT);
    fillRect(kBoardX - 16, kBoardY + bh + 8, bw + 32, 8, BLACK);
    for (int i = 0; i < FourRow::CELLS; i++) {
        int cx = kBoardX + (i % FourRow::W) * kCell + kCell / 2, cy = kBoardY + (i / FourRow::W) * kCell + kCell / 2 + 2;
        fillCircle(cx, cy, 29, BLACK);
        fillCircle(cx, cy, 27, WHITE);
        if (g.cell[i] != FourRow::EMPTY) disc(cx, cy, 25, g.cell[i]);
        if (i == g.last && playing) fillCircle(cx, cy, 5, g.cell[i] == FourRow::YOU ? WHITE : BLACK);
    }
    // The winning four, joined.
    if (g.line[0] >= 0 && g.line[3] >= 0) {
        int a = g.line[0], b = g.line[3];
        int ax = kBoardX + (a % FourRow::W) * kCell + kCell / 2, ay = kBoardY + (a / FourRow::W) * kCell + kCell / 2 + 2;
        int bx = kBoardX + (b % FourRow::W) * kCell + kCell / 2, by = kBoardY + (b / FourRow::W) * kCell + kCell / 2 + 2;
        line(ax, ay, bx, by, 9, WHITE);
        line(ax, ay, bx, by, 5, BLACK);
    }
}

void MistressApp::drawScreen() {
    const FourRow& g = m_g;
    if (m_screen >= PLAY) {
        bool playing = g.winner == FourRow::EMPTY;
        const char* title = playing ? kLevel[m_level] : g.winner == FourRow::YOU ? "Four in a row!" : g.winner == FourRow::READER ? "The reader has four" : "A drawn game";
        head(title, playing ? "Rules" : nullptr);
        int y = HEADER_H + 10;
        disc(MARGIN + 14, y + 17, 14, FourRow::YOU);
        text("You", MARGIN + 38, y, FONT_BODY, BLACK, true);
        std::string r = "The reader";
        textRight(r, W - MARGIN, y, FONT_BODY, BLACK, true);
        disc(W - MARGIN - textWidth(r, FONT_BODY, true) - 24, y + 17, 14, FourRow::READER);
        drawBoard();
        if (playing) {
            textWrapped(m_note, MARGIN, kBelow, W - 2 * MARGIN, FONT_BODY, INK, 2, 5);
            return;
        }
        const char* story = g.winner == FourRow::YOU
                                ? "Four in a line, and the frame is yours. They say Captain Cook played this so many hours in his "
                                  "cabin that the crew named it for him."
                                : g.winner == FourRow::READER ? "Four light discs in a line. The captain would have seen that coming; he had long "
                                                                "enough at sea to practise."
                                                              : "Forty-two discs and not a four among them. Honours even.";
        y = textWrapped(story, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 3, 5) + 4;
        text("Against " + std::string(kAgainst[m_level]) + ": won " + std::to_string(m_won[m_level]) + ", lost " + std::to_string(m_lost[m_level]) +
                 (m_drawn[m_level] ? ", drawn " + std::to_string(m_drawn[m_level]) : std::string()),
             MARGIN, y, SMALL, DARK, true);
        endButtons("Play again", A_AGAIN);
        return;
    }
    TitleInfo t;
    t.icon = ICON_FOUR;
    t.intro = "The story goes that Captain Cook spent so many evenings of his long voyages at this game that his crew "
              "called it the captain's mistress. Seven columns, six rows; four in a line wins.";
    int discs = 0;
    for (int i = 0; i < FourRow::CELLS; i++) discs += g.cell[i] != FourRow::EMPTY ? 1 : 0;
    t.continueDetail = std::string(kLevel[m_level]) + "  \xC2\xB7  " + GameKit::plural(discs, "disc", "discs") + " played";
    t.optionsLabel = m_active ? "New game (abandons this one)" : "Who will you play?";
    for (int i = 0; i < FourRow::LEVELS; i++) {
        TitleOption o;
        o.title = kLevel[i];
        o.detail = kLevelDetail[i];
        if (m_won[i] + m_lost[i] + m_drawn[i])
            o.detail = "Won " + std::to_string(m_won[i]) + ", lost " + std::to_string(m_lost[i]) + ", drawn " + std::to_string(m_drawn[i]);
        o.action = A_LEVEL + i;
        t.options.push_back(o);
    }
    drawTitle(t);
}
