#include "ReversiApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Reversi;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + Reversi::LEVELS };

const char* const kLevel[Reversi::LEVELS] = {"A novice", "A club player", "A master"};
const char* const kLevelDetail[Reversi::LEVELS] = {"Takes what it can see", "Thinks a move ahead", "Plays for the corners"};

constexpr int kCell = 60;
constexpr int kBoardX = (W - 8 * kCell) / 2;
constexpr int kBoardY = HEADER_H + 64;
constexpr int kBelow = kBoardY + 8 * kCell + 16;

void disc(int cx, int cy, int r, bool dark) {
    fillCircle(cx, cy, r, BLACK);
    if (!dark) fillCircle(cx, cy, r - 3, WHITE);
}

std::string square(int pos) {
    std::string s(1, (char)('a' + pos % 8));
    return s + std::to_string(pos / 8 + 1);
}
} // namespace

void ReversiApp::io(GameArchive& a) {
    a(m_won);
    a(m_lost);
    a(m_drawn);
    a(m_active);
    a.ranged(m_level, 0, Reversi::LEVELS - 1);
    m_g.io(a);
    a(m_note);
}

void ReversiApp::forget() {
    m_g = Reversi();
    m_active = false;
    m_level = 0;
    m_note.clear();
    for (int i = 0; i < Reversi::LEVELS; i++) m_won[i] = m_lost[i] = m_drawn[i] = 0;
}

const GameShell::HelpPage* ReversiApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Placing a disc",
         "You play the dark discs and move first. Place a disc so that it traps one or more light discs in a "
         "straight line, along a row, a column or a diagonal, between itself and another dark disc. All the "
         "discs so trapped are turned dark.\n"
         "Small dots mark the squares where you may play."},
        {"Passing and winning",
         "A move must turn at least one disc. If you have no such move you miss your turn; so does the "
         "reader.\n"
         "The game ends when neither side can move. Whoever then has more discs on the board has won.\n"
         "A disc in a corner can never be turned, and the squares beside an empty corner are dangerous."},
    };
    count = 2;
    return pages;
}

void ReversiApp::begin(int level) {
    m_g.start();
    m_level = level;
    m_active = true;
    m_note = "Your move: dark plays first.";
    show(BOARD);
}

void ReversiApp::finish() {
    int you = m_g.count(Reversi::BLACK), it = m_g.count(Reversi::WHITE);
    if (you > it) m_won[m_level]++;
    else if (you < it) m_lost[m_level]++;
    else m_drawn[m_level]++;
    m_active = false;
    show(END);
}

bool ReversiApp::onTap(int x, int y) {
    if (m_screen != BOARD || m_g.turn != Reversi::BLACK) return false;
    Rect board(kBoardX, kBoardY, 8 * kCell, 8 * kCell);
    if (!board.contains(x, y)) return false;
    int pos = ((y - kBoardY) / kCell) * 8 + (x - kBoardX) / kCell;
    if (!m_g.play(pos)) return false;
    if (m_g.over()) {
        finish();
        return true;
    }
    if (m_g.turn == Reversi::BLACK) {
        m_note = "The reader has no move. Play again.";
        render();
        return true;
    }
    // Show the move just made, then let the reader answer.
    m_note = "The reader is thinking...";
    render();
    int replies = 0, last = -1;
    while (!m_g.over() && m_g.turn == Reversi::WHITE) {
        int m = m_g.bestMove(m_level, m_rng);
        if (m < 0 || !m_g.play(m)) break;
        last = m;
        replies++;
    }
    if (m_g.over()) {
        finish();
        return true;
    }
    m_note = "The reader plays " + square(last) + ".";
    if (replies > 1) m_note = "You had no move, and the reader played again, last at " + square(last) + ".";
    render();
    return true;
}

void ReversiApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + Reversi::LEVELS) begin(action - A_LEVEL);
    else if (action == A_AGAIN) begin(m_level);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void ReversiApp::drawCounts(int y) {
    int you = m_g.count(Reversi::BLACK), it = m_g.count(Reversi::WHITE);
    disc(MARGIN + 14, y + 17, 14, true);
    text("You " + std::to_string(you), MARGIN + 38, y, FONT_BODY, BLACK, true);
    std::string r = "The reader " + std::to_string(it);
    int rw = textWidth(r, FONT_BODY, true);
    textRight(r, W - MARGIN, y, FONT_BODY, BLACK, true);
    disc(W - MARGIN - rw - 24, y + 17, 14, false);
}

void ReversiApp::drawBoard(bool hints) {
    fillRect(kBoardX, kBoardY, 8 * kCell, 8 * kCell, PALE);
    for (int i = 1; i < 8; i++) {
        fillRect(kBoardX + i * kCell, kBoardY, 1, 8 * kCell, MID);
        fillRect(kBoardX, kBoardY + i * kCell, 8 * kCell, 1, MID);
    }
    strokeRoundRect(kBoardX - 3, kBoardY - 3, 8 * kCell + 6, 8 * kCell + 6, 4, 3, BLACK);
    for (int pos = 0; pos < 64; pos++) {
        int cx = kBoardX + (pos % 8) * kCell + kCell / 2, cy = kBoardY + (pos / 8) * kCell + kCell / 2;
        int c = m_g.cell[pos];
        if (c != Reversi::EMPTY) {
            disc(cx, cy, 24, c == Reversi::BLACK);
            if (pos == m_g.last) fillCircle(cx, cy, 5, c == Reversi::BLACK ? WHITE : BLACK);
        } else if (hints && m_g.turn == Reversi::BLACK && m_g.flips(pos, Reversi::BLACK)) {
            fillCircle(cx, cy, 5, DARK);
        }
    }
    // Files and ranks, for reading the reader's moves.
    for (int i = 0; i < 8; i++) {
        textCentered(std::string(1, (char)('a' + i)), kBoardX + i * kCell + kCell / 2, kBoardY + 8 * kCell + 4, 20, MID);
        text(std::to_string(i + 1), kBoardX - 20, kBoardY + i * kCell + (kCell - lineHeight(20)) / 2, 20, MID);
    }
}

void ReversiApp::drawScreen() {
    if (m_screen == BOARD) {
        head(kLevel[m_level], "Rules");
        drawCounts(HEADER_H + 12);
        drawBoard(true);
        textWrapped(m_note, MARGIN, kBelow + 20, W - 2 * MARGIN, FONT_BODY, INK, 3, 6);
    } else if (m_screen == END) {
        int you = m_g.count(Reversi::BLACK), it = m_g.count(Reversi::WHITE);
        head(you > it ? "You have won" : (you < it ? "The reader wins" : "A drawn game"));
        drawCounts(HEADER_H + 12);
        drawBoard(false);
        std::string result = you > it ? "You win by " + std::to_string(you) + " discs to " + std::to_string(it) + "."
                           : you < it ? "The reader wins by " + std::to_string(it) + " discs to " + std::to_string(you) + "."
                                      : "Thirty-two discs each: honours are even.";
        int y = textWrapped(result, MARGIN, kBelow + 20, W - 2 * MARGIN, FONT_BODY, BLACK, 2, 6) + 6;
        text(std::string("Against ") + (m_level == 0 ? "a novice" : (m_level == 1 ? "a club player" : "a master")) + ": won " +
                 std::to_string(m_won[m_level]) + ", lost " + std::to_string(m_lost[m_level]) + ", drawn " +
                 std::to_string(m_drawn[m_level]),
             MARGIN, y, SMALL, DARK);
        endButtons("Play again", A_AGAIN);
    } else {
        TitleInfo t;
        t.icon = ICON_REVERSI;
        t.intro = "London, 1883. A new game for two is the talk of the drawing-rooms: sixty-four discs, dark on one "
                  "face and light on the other, and a board of sixty-four squares. Your opponent is the reader itself.";
        t.continueDetail = std::string(kLevel[m_level]) + "  \xC2\xB7  you " + std::to_string(m_g.count(Reversi::BLACK)) +
                           ", the reader " + std::to_string(m_g.count(Reversi::WHITE));
        t.optionsLabel = m_active ? "New game (abandons this one)" : "Choose your opponent";
        for (int i = 0; i < Reversi::LEVELS; i++) {
            TitleOption o;
            o.title = kLevel[i];
            o.detail = kLevelDetail[i];
            if (m_won[i] + m_lost[i] + m_drawn[i]) {
                o.detail = "Won " + std::to_string(m_won[i]) + ", lost " + std::to_string(m_lost[i]) + ", drawn " +
                           std::to_string(m_drawn[i]);
            }
            o.action = A_LEVEL + i;
            t.options.push_back(o);
        }
        drawTitle(t);
    }
}
