#include "HansaApp.h"

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Hansa;

namespace {
enum Action {
    A_NEW = 1, A_SELL_ALL, A_CHART, A_STAY, A_LAY_UP, A_PAY, A_RUN, A_FIGHT,
    A_SELL,                      // + good
    A_BUY = A_SELL + Hansa::GOODS,
    A_SAIL = A_BUY + Hansa::GOODS,  // + port
};

const char* const kPort[Hansa::PORTS] = {"L\xC3\xBC" "beck", "Bergen", "London", "Bruges", "Novgorod"};
const char* const kGood[Hansa::GOODS] = {"Salt", "Stockfish", "Wool", "Cloth", "Furs"};
const char* const kGoodLower[Hansa::GOODS] = {"salt", "stockfish", "wool", "cloth", "furs"};
// What each port makes, and what it lacks.
const char* const kPortTrade[Hansa::PORTS] = {
    "Makes salt; wants fish and cloth", "Dries stockfish; wants salt and cloth", "Shears wool; wants furs and fish",
    "Weaves cloth; wants wool, furs, fish", "Traps furs; wants cloth and salt",
};

std::string marks(int v) { return grouped(v) + (v == 1 ? " mark" : " marks"); }

std::string weeksLeft(int week) {
    int left = Hansa::WEEKS - week;
    return left <= 0 ? "The season is over" : GameKit::plural(left, "week", "weeks") + " left";
}
} // namespace

void HansaApp::io(GameArchive& a) {
    a(m_best);
    a(m_seasons);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void HansaApp::forget() {
    m_g = Hansa();
    m_active = false;
    m_best = m_seasons = 0;
}

const GameShell::HelpPage* HansaApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Buying and selling",
         "Each port is cheap in the one thing it makes and pays well for what it lacks. Buy and Sell deal in "
         "ten lasts at a time, or as much as your purse and your hold allow. The hold takes sixty lasts.\n"
         "Each price is marked cheap, fair or dear against what the good fetches across the north."},
        {"Where to sail",
         "A passage takes from one week to five, and the season is thirty weeks long. Talk on the quay tells "
         "of a glut or a dearth in another port: it is true, and it lasts until you call there.\n"
         "What you land in a port stays on its market: come straight back with the same cargo and it will "
         "fetch less."},
        {"The sea",
         "Storms spoil cargo and fair winds save a week. The Victual Brothers may stop you: pay their toll, "
         "run for it at the risk of half your cargo, or fight, and win their plunder or lose everything "
         "in the hold and a fifth of your silver.\n"
         "When the season ends the cargo is sold where you lie and your marks are counted."},
    };
    count = 3;
    return pages;
}

void HansaApp::finish() {
    m_g.layUp();
    m_seasons++;
    m_newBest = m_g.marks > m_best;
    if (m_newBest) m_best = m_g.marks;
    m_active = false;
    show(END);
}

void HansaApp::afterVoyage() { show(m_g.phase == Hansa::PIRATES ? PIRATES : PORT); }

void HansaApp::onAction(int action) {
    if (action == A_NEW) {
        m_g.start(m_rng);
        m_active = true;
        m_newBest = false;
        show(PORT);
    } else if (action == A_SELL_ALL) {
        m_g.sellAll();
        render();
    } else if (action == A_CHART) {
        show(CHART);
    } else if (action == A_STAY) {
        show(PORT);
    } else if (action == A_LAY_UP) {
        finish();
    } else if (action == A_PAY || action == A_RUN || action == A_FIGHT) {
        m_g.pirates(action == A_PAY ? Hansa::PAY : (action == A_RUN ? Hansa::RUN : Hansa::FIGHT), m_rng);
        afterVoyage();
    } else if (action >= A_SELL && action < A_SELL + Hansa::GOODS) {
        m_g.sell(action - A_SELL, Hansa::LOT);
        render();
    } else if (action >= A_BUY && action < A_BUY + Hansa::GOODS) {
        m_g.buy(action - A_BUY, Hansa::LOT);
        render();
    } else if (action >= A_SAIL && action < A_SAIL + Hansa::PORTS) {
        m_g.sail(action - A_SAIL, m_rng);
        afterVoyage();
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void HansaApp::drawScreen() {
    // The playing screens follow the model, whatever screen number was saved.
    int screen = m_screen;
    if (screen >= PLAY) {
        if (m_g.phase == Hansa::OVER) screen = END;
        else if (m_g.phase == Hansa::PIRATES) screen = PIRATES;
        else if (screen != CHART) screen = PORT;
    }
    switch (screen) {
        case PORT: drawPort(); break;
        case CHART: drawChart(); break;
        case PIRATES: drawPirates(); break;
        case END: drawEnd(); break;
        default: {
            TitleInfo t;
            t.icon = ICON_COG;
            t.intro = "L\xC3\xBC" "beck, spring 1392. The ice is out of the Baltic and your cog lies ready at the quay "
                      "with three hundred marks in her strongbox. Thirty weeks of sailing lie ahead, and the Victual "
                      "Brothers are at sea.";
            if (m_seasons) t.record = "Best season " + marks(m_best) + "  \xC2\xB7  " + GameKit::plural(m_seasons, "season", "seasons");
            t.continueDetail = std::string(m_g.phase == Hansa::PIRATES ? "At sea" : kPort[m_g.port]) + "  \xC2\xB7  " +
                               weeksLeft(m_g.week) + "  \xC2\xB7  " + marks(m_g.marks);
            t.optionsLabel = m_active ? "New season (abandons this one)" : "The ice is out";
            TitleOption o = {"Begin the season", "A cog, sixty lasts of hold, 300 marks", A_NEW};
            t.options.push_back(o);
            drawTitle(t);
        }
    }
}

void HansaApp::drawPort() {
    const Hansa& g = m_g;
    head(kPort[g.port], "Rules");
    int y = HEADER_H + 12;
    text(weeksLeft(g.week), MARGIN, y, FONT_BODY, BLACK, true);
    textRight(marks(g.marks), W - MARGIN, y, FONT_BODY, BLACK, true);
    y += lineHeight(FONT_BODY) + 8;

    // What the passage brought, what the market is doing, and what they say on the quay.
    std::vector<std::string> news;
    switch (g.sea) {
        case Hansa::STORM:
            news.push_back(g.seaLoss ? "A storm on passage: " + std::to_string(g.seaLoss) + " lasts of cargo were spoiled."
                                     : "A storm on passage cost you a week.");
            break;
        case Hansa::FAIR_WIND: news.push_back("A fair wind all the way: you are a week early."); break;
        case Hansa::PAID: news.push_back("The Victual Brothers took their toll of " + marks(g.seaLoss) + "."); break;
        case Hansa::ESCAPED: news.push_back("You outran the Victual Brothers."); break;
        case Hansa::CAUGHT: news.push_back("They overhauled you and took " + std::to_string(g.seaLoss) + " lasts of cargo."); break;
        case Hansa::WON_FIGHT: news.push_back("You beat them off and took " + marks(g.seaLoss) + " of their plunder."); break;
        case Hansa::LOST_FIGHT: news.push_back("They boarded you and stripped the hold and a fifth of your silver."); break;
        default: break;
    }
    if (g.newsGood >= 0) {
        news.push_back(std::string(kGood[g.newsGood]) + (g.newsPct > 100 ? " is scarce here and fetching a high price."
                                                                       : " is plentiful here and going cheap."));
    }
    if (g.rumourGood >= 0 && g.rumourPort >= 0) {
        bool dear = g.shock[g.rumourPort][g.rumourGood] > 100;
        news.push_back(std::string("On the quay they say ") + kGoodLower[g.rumourGood] + (dear ? " is scarce in " : " is going cheap in ") +
                       kPort[g.rumourPort] + ".");
    }
    const int tableTop = 300;
    lines(y, news, tableTop - 4);

    // The market.
    const int rowH = 84;
    for (int i = 0; i < Hansa::GOODS; i++) {
        int ry = tableTop + i * rowH;
        hRule(ry);
        int pct = g.price[i] * 100 / Hansa::basePrice(i);
        const char* tag = pct < 85 ? "cheap" : (pct > 120 ? "dear" : "fair");
        text(kGood[i], MARGIN, ry + 10, FONT_BODY, BLACK, true);
        text(std::to_string(g.price[i]) + " a last, " + tag, MARGIN, ry + 10 + lineHeight(FONT_BODY) + 2, SMALL, DARK);
        textRight(std::to_string(g.hold[i]), 318, ry + 24, FONT_BODY, g.hold[i] ? BLACK : MID, true);
        Rect sell(332, ry + 12, 86, 60), buy(430, ry + 12, 86, 60);
        bool canBuy = g.room() > 0 && g.marks >= g.price[i];
        UI::button(sell, "Sell", ButtonStyle::SECONDARY, SMALL, g.hold[i] > 0);
        UI::button(buy, "Buy", ButtonStyle::SECONDARY, SMALL, canBuy);
        if (g.hold[i] > 0) addButton(Rect(sell.x - 6, ry, sell.w + 12, rowH), A_SELL + i);
        if (canBuy) addButton(Rect(buy.x - 6, ry, buy.w + 12, rowH), A_BUY + i);
    }
    int ty = tableTop + Hansa::GOODS * rowH;
    hRule(ty);
    text("In the hold", MARGIN, ty + 12, SMALL, INK);
    textRight(std::to_string(g.cargo()) + " of 60 lasts", W - MARGIN, ty + 12, SMALL, BLACK, true);
    progressBar(MARGIN + 150, ty + 22, W - 2 * MARGIN - 150 - 150, 8, g.cargo() / (float)Hansa::HOLD);

    int by = H - 16 - 68;
    Rect all(MARGIN, by, (W - 2 * MARGIN - 16) * 2 / 5, 68);
    Rect sea(all.x + all.w + 16, by, W - 2 * MARGIN - all.w - 16, 68);
    button(all, "Sell all", A_SELL_ALL, false, g.cargo() > 0);
    if (g.canSailAnywhere()) button(sea, "Put to sea", A_CHART, true);
    else button(sea, "Lay up for winter", A_LAY_UP, true);
}

void HansaApp::drawChart() {
    const Hansa& g = m_g;
    head("Put to sea");
    int y = HEADER_H + 14;
    y = textWrapped(std::string("You lie at ") + kPort[g.port] + " with " + std::to_string(g.cargo()) +
                        " lasts in the hold and " + marks(g.marks) + ". " + weeksLeft(g.week) + " in the season. Where bound?",
                    MARGIN, y, W - 2 * MARGIN, SMALL, INK, 0, 5) + 14;
    for (int p = 0; p < Hansa::PORTS; p++) {
        if (p == g.port) continue;
        int w = Hansa::weeksBetween(g.port, p);
        Rect r(MARGIN, y, W - 2 * MARGIN, 88);
        bool ok = g.canSail(p);
        std::string detail = ok ? std::string(kPortTrade[p]) : "Too far: the season would be over";
        if (ok && p == g.rumourPort && g.rumourGood >= 0) {
            detail = std::string("They say ") + kGoodLower[g.rumourGood] +
                     (g.shock[p][g.rumourGood] > 100 ? " is scarce there" : " is going cheap there");
        }
        option(r, std::string(kPort[p]) + "  \xC2\xB7  " + GameKit::plural(w, "week", "weeks"), detail, A_SAIL + p, false, ok);
        y += 98;
    }
    int by = H - 16 - 68;
    Rect stay(MARGIN, by, (W - 2 * MARGIN - 16) / 2, 68);
    Rect lay(stay.x + stay.w + 16, by, stay.w, 68);
    button(stay, "Stay in port", A_STAY);
    button(lay, "Lay up now", A_LAY_UP);
    textCentered("Laying up ends the season and sells the cargo here.", W / 2, by - 40, SMALL, DARK);
}

void HansaApp::drawPirates() {
    const Hansa& g = m_g;
    head("Sails astern!");
    int y = HEADER_H + 20;
    icon(ICON_COG, MARGIN, y, 90);
    textWrapped("The Victual Brothers", MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    y = textWrapped(std::string("Bound for ") + kPort[g.dest] + ", you sight two fast ships closing under the flag of the "
                        "Victual Brothers, \"God's friends and all the world's enemies\". They hail you to heave to.",
                    MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 18;
    row(y, "In the hold", std::to_string(g.cargo()) + " lasts");
    row(y, "In the strongbox", marks(g.marks));

    int by = H - 16 - 3 * 88 - 2 * 10;
    Rect pay(MARGIN, by, W - 2 * MARGIN, 88), run(MARGIN, by + 98, W - 2 * MARGIN, 88), fight(MARGIN, by + 196, W - 2 * MARGIN, 88);
    option(pay, "Pay their toll", marks(Hansa::toll(g.marks)) + ", and they let you pass", A_PAY, true);
    option(run, "Crowd on sail and run", "3 in 5 you escape; or lose half the cargo", A_RUN);
    option(fight, "Fight them off", "9 in 20 you win plunder; or lose cargo and silver", A_FIGHT);
}

void HansaApp::drawEnd() {
    const Hansa& g = m_g;
    head("Laid up for the winter");
    int y = HEADER_H + 20;
    icon(ICON_COG, MARGIN, y, 90);
    int m = g.marks;
    const char* rank = m < 300 ? "A ruinous season" : (m < 3000 ? "A pedlar's season" : (m < 8000 ? "A sound merchant"
                     : (m < 13000 ? "An alderman of the Hansa" : "Burgomaster of L\xC3\xBC" "beck")));
    textWrapped(rank, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    const char* story = m < 300 ? "You end the year poorer than you began it. The cog will have to be sold to pay the crew."
                      : m < 3000 ? "A little silver for a great deal of salt water. Next year you will know the markets better."
                      : m < 8000 ? "A good season's trade. Your credit is sound in every counting-house from Bruges to Novgorod."
                      : m < 13000 ? "The guild speaks of you with respect, and there is talk of a second ship in the spring."
                                  : "No merchant in the Hansa has done better. They will be naming you for the council.";
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;
    row(y, "Laid up at", kPort[g.port]);
    row(y, "Voyages", std::to_string(g.voyages));
    row(y, "Weeks of the season used", std::to_string(g.week) + " of 30");
    y += 8;
    row(y, "Silver", marks(g.marks), true);
    text(m_newBest ? "A new best!" : "Best " + marks(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Another season", A_NEW);
}
