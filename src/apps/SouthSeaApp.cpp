#include "SouthSeaApp.h"

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Bubble;

namespace {
enum Action { A_NEW = 1, A_BUY, A_SELL, A_BUY_ALL, A_SELL_ALL, A_BORROW, A_REPAY, A_WAIT };

const char* const kRumour[Bubble::RUMOURS] = {
    "The coffee-houses are quiet.",
    "They say the Company is to have the whole trade of the South Seas.",
    "A duchess has pawned her jewels to buy stock.",
    "The directors promise a dividend of fifty in the hundred.",
    "It is said the King himself has subscribed.",
    "A director's footman was seen selling his master's stock.",
    "The Sword Blade Bank is slow to pay out in coin.",
    "Parliament talks of an Act against bubble companies.",
    "Dutch money is said to be going home to Amsterdam.",
    "There is a run on the Sword Blade Bank.",
    "Exchange Alley is full of sellers, and no buyers.",
};

std::string pounds(int v) { return (v < 0 ? "-\xC2\xA3" : "\xC2\xA3") + grouped(v < 0 ? -v : v); }

std::string fortnight(int turn) {
    static const char* const kMonth[12] = {"January", "February", "March", "April", "May", "June",
                                           "July", "August", "September", "October", "November", "December"};
    if (turn >= Bubble::TURNS) return "The year's end";
    return std::string(turn % 2 ? "Late " : "Early ") + kMonth[turn / 2];
}
} // namespace

void SouthSeaApp::io(GameArchive& a) {
    a(m_best);
    a(m_years);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
    for (int i = 0; i <= Bubble::TURNS; i++) a.ranged(m_history[i], 0, 100000);
}

void SouthSeaApp::forget() {
    m_g = Bubble();
    m_active = false;
    for (int i = 0; i <= Bubble::TURNS; i++) m_history[i] = 0;
    m_best = m_years = 0;
}

const GameShell::HelpPage* SouthSeaApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The market",
         "The year runs in fortnights. Each one, buy or sell South Sea shares at the day's price, five at a "
         "time or all at once, then wait a fortnight for the next price.\n"
         "The stock rises, with stumbles, until some fortnight between spring and autumn when it breaks. After "
         "that it falls by a third or more each fortnight. No one rings a bell."},
        {"Talk and credit",
         "The talk of Exchange Alley is worth hearing. Uneasy talk is heard most often in the last weeks "
         "before the break, but it is sometimes heard for no reason, and sometimes not at all.\n"
         "The Sword Blade Bank will lend 500 pounds at a time on your shares, up to six-tenths of their value, "
         "at two in the hundred a fortnight. If the shares fall until the loan is nearly their whole value, the "
         "bank sells them."},
        {"The year's end",
         "At the end of December everything is turned into money and the loan repaid. What is left of your "
         "thousand pounds is your score.\n"
         "Sir Isaac Newton sold early at a profit, bought back near the top, and lost twenty thousand."},
    };
    count = 3;
    return pages;
}

void SouthSeaApp::onAction(int action) {
    Bubble& g = m_g;
    switch (action) {
        case A_NEW:
            g.start(m_rng);
            for (int i = 0; i <= Bubble::TURNS; i++) m_history[i] = 0;
            m_history[0] = g.price;
            m_active = true;
            m_newBest = false;
            show(MARKET);
            return;
        case A_BUY: g.buy(Bubble::LOT); break;
        case A_SELL: g.sell(Bubble::LOT); break;
        case A_BUY_ALL: g.buy(g.canBuy()); break;
        case A_SELL_ALL: g.sell(g.shares); break;
        case A_BORROW: g.borrow(); break;
        case A_REPAY: g.repay(); break;
        case A_WAIT:
            g.next(m_rng);
            if (g.turn >= 0 && g.turn <= Bubble::TURNS) m_history[g.turn] = g.price;
            if (g.over) {
                m_years++;
                m_newBest = g.cash > m_best;
                if (m_newBest) m_best = g.cash;
                m_active = false;
                show(END);
                return;
            }
            break;
        default: return;
    }
    render();
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void SouthSeaApp::drawScreen() {
    if (m_screen >= PLAY) {
        if (m_g.over) drawEnd();
        else drawMarket();
        return;
    }
    TitleInfo t;
    t.icon = ICON_BUBBLE;
    t.intro = "London, January 1720. The South Sea Company has taken over the national debt, its stock is rising by "
              "the day, and all the town is in Exchange Alley. You have a thousand pounds.";
    if (m_years) t.record = "Best year " + pounds(m_best) + "  \xC2\xB7  " + GameKit::plural(m_years, "year", "years");
    t.continueDetail = fortnight(m_g.turn) + "  \xC2\xB7  worth " + pounds(m_g.worth());
    t.optionsLabel = m_active ? "New year (abandons this one)" : "Exchange Alley";
    TitleOption o = {"Go into the Alley", "A year of fortnights, \xC2\xA3" "1,000 to venture", A_NEW};
    t.options.push_back(o);
    drawTitle(t);
}

// The price so far, a fortnight to a step.
void SouthSeaApp::drawChart(int y, int h) {
    int top = 200;
    for (int i = 0; i <= m_g.turn && i <= Bubble::TURNS; i++)
        if (m_history[i] > top) top = m_history[i];
    top = (top / 100 + 1) * 100;
    const int x0 = MARGIN + 54, x1 = W - MARGIN;
    fillRect(x0, y, 2, h, BLACK);
    fillRect(x0, y + h - 2, x1 - x0, 2, BLACK);
    text("\xC2\xA3" + std::to_string(top), MARGIN, y - 4, FONT_SMALL, DARK);
    text("\xC2\xA3" "0", MARGIN + 20, y + h - 24, FONT_SMALL, DARK);
    int px = 0, py = 0;
    for (int i = 0; i <= m_g.turn && i <= Bubble::TURNS; i++) {
        int x = x0 + 6 + i * (x1 - x0 - 12) / Bubble::TURNS;
        int yy = y + h - 2 - m_history[i] * (h - 6) / top;
        if (i > 0) line(px, py, x, yy, 3, BLACK);
        px = x;
        py = yy;
    }
    fillCircle(px, py, 6, BLACK);
    for (int m = 0; m <= 12; m += 3) fillRect(x0 + 6 + m * 2 * (x1 - x0 - 12) / Bubble::TURNS, y + h, 2, 6, DARK);
}

void SouthSeaApp::drawMarket() {
    const Bubble& g = m_g;
    head(fortnight(g.turn) + " 1720", "Rules");
    int y = HEADER_H + 12;
    text(pounds(g.price) + " a share", MARGIN, y, FONT_TITLE, BLACK, true);
    int change = g.price - g.before;
    if (g.turn > 0) textRight((change >= 0 ? "up " : "down ") + pounds(change < 0 ? -change : change), W - MARGIN, y + 8, FONT_BODY, DARK);
    y += lineHeight(FONT_TITLE) + 16;
    drawChart(y, 150);
    y += 166;

    std::string talk = kRumour[g.rumour];
    if (g.soldUp) talk = "The Sword Blade Bank has sold your shares to cover its loan. " + talk;
    y = textWrapped(talk, MARGIN, y, W - 2 * MARGIN, SMALL, INK, 3, 5) + 10;

    Cell c[4] = {
        {"In coin", pounds(g.cash), ""},
        {"Shares", std::to_string(g.shares), pounds(g.shares * g.price)},
        {"Owed", pounds(g.debt), ""},
        {"Worth", pounds(g.worth()), ""},
    };
    cells(y, c, 4);

    const int bh = 62, gap = 8;
    int by = H - 16 - 72 - 3 * (bh + gap);
    int cw = (W - 2 * MARGIN - 12) / 2;
    button(Rect(MARGIN, by, cw, bh), "Buy 5", A_BUY, false, g.canBuy() > 0, SMALL);
    button(Rect(MARGIN + cw + 12, by, cw, bh), "Sell 5", A_SELL, false, g.shares > 0, SMALL);
    button(Rect(MARGIN, by + bh + gap, cw, bh), "Buy all I can", A_BUY_ALL, false, g.canBuy() > 0, SMALL);
    button(Rect(MARGIN + cw + 12, by + bh + gap, cw, bh), "Sell everything", A_SELL_ALL, false, g.shares > 0, SMALL);
    button(Rect(MARGIN, by + 2 * (bh + gap), cw, bh), "Borrow \xC2\xA3" "500", A_BORROW, false, g.canBorrow(), SMALL);
    button(Rect(MARGIN + cw + 12, by + 2 * (bh + gap), cw, bh), "Repay \xC2\xA3" "500", A_REPAY, false, g.debt > 0 && g.cash > 0, SMALL);
    button(Rect(MARGIN, H - 16 - 68, W - 2 * MARGIN, 68), g.turn + 1 >= Bubble::TURNS ? "Close the year's books" : "Wait a fortnight",
           A_WAIT, true);
}

void SouthSeaApp::drawEnd() {
    const Bubble& g = m_g;
    int w = g.cash;
    head("The year's end");
    int y = HEADER_H + 20;
    icon(ICON_BUBBLE, MARGIN, y, 90);
    const char* headline = w < 0 ? "The Fleet prison" : (w < 600 ? "Ruined with the rest" : (w < 1000 ? "Bitten" : (w < 2000
                         ? "Out with a whole skin" : (w < 5000 ? "A fortune made" : "As rich as Thomas Guy"))));
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    const char* story = w < 0 ? "The bank has your shares and still you owe. The bailiffs come for you before the new year."
                      : w < 600 ? "You held as the stock fell, with half of London. \"I can calculate the motions of the "
                                  "heavenly bodies,\" said Newton, \"but not the madness of people.\""
                      : w < 1000 ? "You come out of the Alley poorer than you went in, and count yourself lucky beside your neighbours."
                      : w < 2000 ? "A profit, and no debts. Not many who went into Exchange Alley this year can say as much."
                      : w < 5000 ? "You sold while there were still buyers. Your neighbours ask how you knew; you say it was "
                                   "plain arithmetic."
                                 : "Thomas Guy the bookseller sold out near the top and built a hospital with the money. "
                                   "You have done as well.";
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 14;
    drawChart(y + 8, 130);
    y += 160;
    row(y, "You began with", pounds(Bubble::START));
    y += 8;
    row(y, "You end with", pounds(w), true);
    text(m_newBest ? "A new best!" : "Best " + pounds(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Another year", A_NEW);
}
