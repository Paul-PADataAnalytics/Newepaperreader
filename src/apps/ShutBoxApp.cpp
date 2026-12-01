#include "ShutBoxApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::ShutBox;

namespace {
enum Action { A_NEW = 1, A_ROLL, A_ROLL_ONE, A_SHUT, A_NEXT };

constexpr int kTileW = 50, kTileGap = 4, kTileH = 132;
constexpr int kTilesX = (W - ShutBox::TILES * kTileW - (ShutBox::TILES - 1) * kTileGap) / 2;
constexpr int kTilesY = HEADER_H + 84;
constexpr int kDie = 104;
constexpr int kDiceY = kTilesY + kTileH + 70;
constexpr int kBelow = kDiceY + kDie + 26;

void die(int x, int y, int value, bool blank) {
    fillRoundRect(x, y, kDie, kDie, 16, blank ? MID : BLACK);
    fillRoundRect(x + 3, y + 3, kDie - 6, kDie - 6, 13, WHITE);
    if (blank) return;
    const int c = kDie / 2, o = 27, r = 9;
    bool tl = value >= 4, tr = value >= 2, ml = value == 6, mid = value % 2 == 1;
    if (tl) { fillCircle(x + c - o, y + c - o, r, BLACK); fillCircle(x + c + o, y + c + o, r, BLACK); }
    if (tr) { fillCircle(x + c + o, y + c - o, r, BLACK); fillCircle(x + c - o, y + c + o, r, BLACK); }
    if (ml) { fillCircle(x + c - o, y + c, r, BLACK); fillCircle(x + c + o, y + c, r, BLACK); }
    if (mid) fillCircle(x + c, y + c, r, BLACK);
}
} // namespace

void ShutBoxApp::io(GameArchive& a) {
    a(m_best);
    a(m_games);
    a(m_shut);
    a(m_active);
    a(m_thrown);
    a(m_newBest);
    m_g.io(a);
}

void ShutBoxApp::forget() {
    m_g = ShutBox();
    m_active = m_thrown = false;
    m_best = m_games = m_shut = 0;
}

const GameShell::HelpPage* ShutBoxApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Shutting tiles",
         "Nine tiles stand open, numbered one to nine. Throw the two dice, then shut any tiles that add up to "
         "your throw: for a nine you might shut the 9, or 4 and 5, or 1, 2 and 6. Tap the tiles you want, "
         "then Shut them, and throw again.\n"
         "Once the 7, 8 and 9 are all down you may throw a single die instead."},
        {"The reckoning",
         "A round ends when no open tiles will make your throw. The numbers on the tiles left standing are "
         "added up and count against you.\n"
         "Shut all nine and you have shut the box, which scores nothing against you. A game is five rounds, "
         "and the lowest total is best. High tiles are hard to shut late, so take them while you can."},
    };
    count = 2;
    return pages;
}

void ShutBoxApp::begin() {
    m_g.start();
    m_active = true;
    m_thrown = false;
    m_newBest = false;
    show(BOX);
}

bool ShutBoxApp::onTap(int x, int y) {
    if (m_screen < PLAY || m_g.phase != ShutBox::CHOOSE) return false;
    if (y < kTilesY - 12 || y > kTilesY + kTileH + 12 || x < kTilesX - kTileGap / 2) return false;
    int t = (x - kTilesX + kTileGap / 2) / (kTileW + kTileGap);
    if (t >= ShutBox::TILES || m_g.shut[t]) return false;
    m_g.pick(t);
    render();
    return true;
}

void ShutBoxApp::onAction(int action) {
    ShutBox& g = m_g;
    if (action == A_NEW) {
        begin();
    } else if (action == A_ROLL || action == A_ROLL_ONE) {
        if (g.phase != ShutBox::ROLL) return;
        g.roll(action == A_ROLL_ONE, m_rng);
        m_thrown = true;
        render();
    } else if (action == A_SHUT) {
        if (g.confirm()) render();
    } else if (action == A_NEXT) {
        if (g.phase != ShutBox::ROUND_OVER) return;
        g.nextRound();
        m_thrown = false;
        if (g.phase != ShutBox::OVER) {
            render();
            return;
        }
        m_games++;
        m_shut += g.boxesShut;
        m_newBest = m_best == 0 || g.total + 1 < m_best;
        if (m_newBest) m_best = g.total + 1;
        m_active = false;
        show(END);
    }
}

void ShutBoxApp::drawBox() {
    const ShutBox& g = m_g;
    const int bw = ShutBox::TILES * kTileW + (ShutBox::TILES - 1) * kTileGap;
    // The box: a rail the tiles hinge on, and a tray beneath.
    fillRoundRect(kTilesX - 12, kTilesY - 14, bw + 24, kTileH + 28, 10, BLACK);
    fillRoundRect(kTilesX - 8, kTilesY - 10, bw + 16, kTileH + 20, 7, LIGHT);
    for (int i = 0; i < ShutBox::TILES; i++) {
        int x = kTilesX + i * (kTileW + kTileGap);
        std::string n = std::to_string(i + 1);
        if (g.shut[i]) {
            // Folded down: only its edge shows.
            fillRoundRect(x, kTilesY + kTileH - 30, kTileW, 30, 5, DARK);
            textCentered(n, x + kTileW / 2, kTilesY + kTileH - 30 + (30 - lineHeight(20)) / 2, 20, LIGHT, true);
            continue;
        }
        bool picked = g.phase == ShutBox::CHOOSE && g.picked[i];
        fillRoundRect(x, kTilesY, kTileW, kTileH, 7, BLACK);
        if (!picked) fillRoundRect(x + 3, kTilesY + 3, kTileW - 6, kTileH - 6, 5, WHITE);
        textCentered(n, x + kTileW / 2, kTilesY + 30, 40, picked ? WHITE : BLACK, true);
        fillCircle(x + kTileW / 2, kTilesY + kTileH - 20, 5, picked ? WHITE : MID);
    }
}

void ShutBoxApp::drawScreen() {
    const ShutBox& g = m_g;
    if (m_screen >= PLAY && g.phase != ShutBox::OVER) {
        head("Round " + std::to_string(g.round + 1) + " of " + std::to_string((int)ShutBox::ROUNDS), "Rules");
        int y = HEADER_H + 14;
        text("Against you: " + std::to_string(g.total), MARGIN, y, FONT_BODY, BLACK, true);
        textRight(GameKit::plural(g.boxesShut, "box", "boxes") + " shut", W - MARGIN, y, FONT_BODY, DARK);
        drawBox();
        // The dice as last thrown.
        bool blank = !m_thrown;
        int n = m_thrown ? g.dice : 2;
        int dx = (W - n * kDie - (n - 1) * 28) / 2;
        for (int i = 0; i < n; i++) die(dx + i * (kDie + 28), kDiceY, g.die[i], blank);
        if (m_thrown) textCentered("You threw " + std::to_string(g.thrown()), W / 2, kDiceY - 44, FONT_BODY, BLACK, true);

        Rect wide(MARGIN, H - 16 - 72, W - 2 * MARGIN, 72);
        std::string msg;
        if (g.phase == ShutBox::ROLL) {
            msg = m_thrown ? "Tiles shut. Throw again." : "Every tile is open. Throw the dice.";
            if (g.mayThrowOne()) {
                msg = "The 7, 8 and 9 are down: you may throw one die or two.";
                Rect two(MARGIN, wide.y, (wide.w - 16) / 2, wide.h), one(two.x + two.w + 16, wide.y, two.w, wide.h);
                button(two, "Two dice", A_ROLL, true);
                button(one, "One die", A_ROLL_ONE, true);
            } else {
                button(wide, "Throw the dice", A_ROLL, true);
            }
        } else if (g.phase == ShutBox::CHOOSE) {
            int sum = g.pickedSum(), want = g.thrown();
            msg = sum == 0 ? "Tap tiles that add up to " + std::to_string(want) + "."
                : sum == want ? "That makes " + std::to_string(want) + "."
                : sum < want ? "Chosen " + std::to_string(sum) + ": " + std::to_string(want - sum) + " more to find."
                             : "Chosen " + std::to_string(sum) + ": that is " + std::to_string(sum - want) + " too many.";
            button(wide, sum == want ? "Shut them" : "Shut tiles making " + std::to_string(want), A_SHUT, true, sum == want);
        } else {
            int left = g.openSum();
            msg = left == 0 ? "Every tile is down. You have shut the box!"
                            : "Nothing open will make " + std::to_string(g.thrown()) + ". The tiles left standing count " +
                                  std::to_string(left) + " against you.";
            button(wide, g.round + 1 >= ShutBox::ROUNDS ? "The reckoning" : "Next round", A_NEXT, true);
        }
        textWrapped(msg, MARGIN, kBelow, W - 2 * MARGIN, FONT_BODY, INK, 3, 6);
    } else if (m_screen >= PLAY) {
        head("The reckoning");
        int y = HEADER_H + 30;
        textCentered(std::to_string(g.total), W / 2, y, 96, BLACK, true);
        y += lineHeight(96) + 4;
        textCentered("against you over five rounds", W / 2, y, FONT_BODY, DARK);
        y += lineHeight(FONT_BODY) + 30;
        const char* verdict = g.total <= 30 ? "The landlord sets a pint in front of you without being asked. Nobody at the bar has seen "
                                              "play like it."
                            : g.total <= 55 ? "A sound evening's play. The fishermen at the next table nod, and go back to their own "
                                              "box."
                            : g.total <= 80 ? "The dice were against you as often as not. They usually are."
                                            : "The high tiles stood all night and laughed at you. Your round, by the custom of the "
                                              "house.";
        y = card(y, g.boxesShut ? "You shut the box " + std::string(g.boxesShut == 1 ? "once" : std::to_string(g.boxesShut) + " times") : "The box stayed open",
                 verdict, 4) + 24;
        row(y, "This game", std::to_string(g.total), true);
        row(y, "Lowest total", m_newBest ? std::to_string(g.total) + "  (new)" : std::to_string(m_best - 1));
        row(y, "Games played", std::to_string(m_games));
        row(y, "Boxes shut, all told", std::to_string(m_shut));
        endButtons("Play again", A_NEW);
    } else {
        TitleInfo t;
        t.icon = ICON_SHUTBOX;
        t.intro = "A wooden tray, nine hinged tiles and a pair of dice: sailors and fishermen along the Channel coast have "
                  "played it in public houses for two hundred years. Shut every tile and the box is shut.";
        if (m_games) t.record = "Lowest total " + std::to_string(m_best - 1) + "  \xC2\xB7  " + GameKit::plural(m_shut, "box", "boxes") + " shut";
        t.continueDetail = "Round " + std::to_string(g.round + 1) + " of 5  \xC2\xB7  " + std::to_string(g.total) + " against you";
        t.optionsLabel = m_active ? "New game (abandons this one)" : "The dice are on the bar";
        TitleOption o = {"Play five rounds", "Lowest total wins", A_NEW};
        t.options.push_back(o);
        drawTitle(t);
    }
}
