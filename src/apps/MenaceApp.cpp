#include "MenaceApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Menace;

namespace {
enum Action { A_PLAY = 1, A_EMPTY };

constexpr int kCell = 124;
constexpr int kBoardX = (W - 3 * kCell) / 2;
constexpr int kBoardY = HEADER_H + 62;
constexpr int kBelow = kBoardY + 3 * kCell + 18;

void nought(int cx, int cy) {
    fillCircle(cx, cy, 38, BLACK);
    fillCircle(cx, cy, 29, WHITE);
}

void cross(int cx, int cy) {
    line(cx - 32, cy - 32, cx + 32, cy + 32, 9, BLACK);
    line(cx + 32, cy - 32, cx - 32, cy + 32, 9, BLACK);
}
} // namespace

void MenaceApp::io(GameArchive& a) {
    a(m_started);
    m_g.io(a);
}

void MenaceApp::forget() {
    m_g.forgetAll();
    m_started = false;
    m_confirm = false;
}

const GameShell::HelpPage* MenaceApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The machine",
         "In 1961 Donald Michie, who had broken codes at Bletchley, built a machine from 304 matchboxes to show "
         "that a thing with no understanding at all could learn a game.\n"
         "Each box stands for one position and holds beads, a colour for each square that is free. To move, the "
         "machine opens the box for the position in front of it and draws a bead at random."},
        {"How it learns",
         "After a game the beads it drew are dealt with. If it won, three more of the same colour go into each "
         "box it used. For a draw, one more. If it lost, the bead is taken away, and that move becomes less "
         "likely for ever.\n"
         "The small figures on the board are the beads that were in the box it last opened: its odds of "
         "choosing each square."},
        {"Playing it",
         "The machine plays noughts and always moves first. You play crosses: tap an empty square.\n"
         "Play it badly and it learns bad habits. Play it well and after a few dozen games it will stop "
         "losing. The strip under the tally shows the latest games: a dark mark where it won, a hollow one "
         "where you did, grey for a draw."},
    };
    count = 3;
    return pages;
}

void MenaceApp::begin() {
    m_g.newGame(m_rng);
    m_started = true;
    m_confirm = false;
    show(BOARD);
}

bool MenaceApp::onTap(int x, int y) {
    if (m_screen != BOARD || m_g.result != Menace::PLAYING) return false;
    if (x < kBoardX || y < kBoardY) return false;
    int c = (x - kBoardX) / kCell, r = (y - kBoardY) / kCell;
    if (c >= 3 || r >= 3) return false;
    if (!m_g.play(r * 3 + c, m_rng)) return false;
    render();
    return true;
}

void MenaceApp::onAction(int action) {
    if (action == A_PLAY) {
        begin();
    } else if (action == A_EMPTY) {
        if (!m_confirm) {
            m_confirm = true;
        } else {
            m_g.forgetAll();
            m_started = false;
            m_confirm = false;
        }
        render();
    }
}

void MenaceApp::drawBoard() {
    const Menace& g = m_g;
    for (int i = 1; i < 3; i++) {
        fillRect(kBoardX + i * kCell - 3, kBoardY + 6, 6, 3 * kCell - 12, BLACK);
        fillRect(kBoardX + 6, kBoardY + i * kCell - 3, 3 * kCell - 12, 6, BLACK);
    }
    for (int i = 0; i < 9; i++) {
        int x = kBoardX + (i % 3) * kCell, y = kBoardY + (i / 3) * kCell, cx = x + kCell / 2, cy = y + kCell / 2;
        if (g.board[i] == Menace::MACHINE) nought(cx, cy);
        else if (g.board[i] == Menace::YOU) cross(cx, cy);
        // The beads that lay in the box the machine last opened.
        if (g.shown[i] >= 0) {
            bool here = g.board[i] == Menace::MACHINE;
            textCentered(std::to_string(g.shown[i]), cx, here ? cy - lineHeight(24) / 2 : y + kCell - 38, here ? 24 : 22, here ? BLACK : DARK, here);
        }
    }
    if (g.line[0] >= 0 && g.line[2] >= 0) {
        int a = g.line[0], b = g.line[2];
        int ax = kBoardX + (a % 3) * kCell + kCell / 2, ay = kBoardY + (a / 3) * kCell + kCell / 2;
        int bx = kBoardX + (b % 3) * kCell + kCell / 2, by = kBoardY + (b / 3) * kCell + kCell / 2;
        line(ax, ay, bx, by, 11, WHITE);
        line(ax, ay, bx, by, 5, BLACK);
    }
}

// Games played, and how the latest of them went.
void MenaceApp::drawTally(int y) {
    const Menace& g = m_g;
    Cell c[3];
    c[0].label = "Machine";
    c[0].value = std::to_string(g.machineWins);
    c[1].label = "Drawn";
    c[1].value = std::to_string(g.draws);
    c[2].label = "You";
    c[2].value = std::to_string(g.yourWins);
    cells(y, c, 3);
    y += 96;
    const int w = (W - 2 * MARGIN) / Menace::HISTORY;
    for (int i = 0; i < g.historyN; i++) {
        int x = MARGIN + i * w, r = g.history[i];
        if (r == Menace::MACHINE_WON) {
            fillRect(x + 1, y, w - 2, 22, BLACK);
        } else if (r == Menace::YOU_WON) {
            fillRect(x + 1, y, w - 2, 22, BLACK);
            fillRect(x + 3, y + 2, w - 6, 18, WHITE);
        } else {
            fillRect(x + 1, y + 6, w - 2, 10, MID);
        }
    }
    if (g.historyN == 0) text("No games yet.", MARGIN, y - 4, SMALL, DARK);
    hRule(y + 28);
}

void MenaceApp::drawScreen() {
    const Menace& g = m_g;
    if (m_screen >= PLAY) {
        m_confirm = false;
        bool playing = g.result == Menace::PLAYING;
        const char* title = playing ? "Your move" : g.result == Menace::MACHINE_WON ? "The machine wins" : g.result == Menace::YOU_WON ? "You win" : "A draw";
        head(title, "Rules");
        int y = HEADER_H + 10;
        text("Game " + std::to_string(g.games + (playing ? 1 : 0)), MARGIN, y, FONT_BODY, BLACK, true);
        textRight(GameKit::plural(g.boxes, "box", "boxes") + ", " + GameKit::grouped(g.beadsLeft()) + " beads", W - MARGIN, y, FONT_BODY, DARK);
        drawBoard();
        std::string msg;
        if (playing) {
            msg = "It drew a bead and played its nought. The figures are the beads that were in the box. Tap a square.";
        } else if (g.result == Menace::MACHINE_WON) {
            msg = "Three beads are added to every box it used" + (g.change ? " (" + std::to_string(g.change) + " in all)." : std::string("."));
        } else if (g.result == Menace::DRAWN) {
            msg = "One bead is added to every box it used" + (g.change ? " (" + std::to_string(g.change) + " in all)." : std::string("."));
        } else {
            msg = g.change < 0 ? "The " + std::string(g.change == -1 ? "bead" : std::to_string(-g.change) + " beads") +
                                     " it drew are confiscated. It will be less likely to play that way again."
                               : "It had no beads left to lose in the boxes it used.";
        }
        y = textWrapped(msg, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 3, 5);
        drawTally(H - 16 - 68 - 16 - 128);
        if (!playing) endButtons("Play again", A_PLAY);
        return;
    }
    TitleInfo t;
    t.icon = ICON_MATCHBOX;
    t.intro = "Edinburgh, 1961. Donald Michie has glued together 304 matchboxes, each with a few coloured beads inside, "
              "and bets that the contraption can learn to play noughts and crosses. It only needs someone to play it.";
    if (g.games)
        t.record = GameKit::plural(g.games, "game", "games") + ": machine " + std::to_string(g.machineWins) + ", you " +
                   std::to_string(g.yourWins) + ", drawn " + std::to_string(g.draws);
    t.continueDetail = "Game " + std::to_string(g.games + 1) + " is on the table";
    t.optionsLabel = g.games ? "The matchboxes remember" : "The matchboxes are freshly filled";
    TitleOption play = {inProgress() ? "A new game" : "Play the machine", g.games ? "It has learnt from " + GameKit::plural(g.games, "game", "games")
                                                                                 : "It knows nothing yet", A_PLAY};
    t.options.push_back(play);
    if (g.games || g.boxes) {
        TitleOption empty = {m_confirm ? "Really empty them? Tap again" : "Empty the matchboxes",
                             m_confirm ? "Everything it has learnt will be lost" : "Start it again from nothing", A_EMPTY};
        t.options.push_back(empty);
    }
    drawTitle(t);
}
