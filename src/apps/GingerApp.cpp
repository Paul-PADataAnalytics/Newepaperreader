#include "GingerApp.h"

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Stall;

namespace {
enum Action { A_NEW = 1, A_OPEN, A_DOZENS, A_PRICE = A_DOZENS + 4, A_BOARDS = A_PRICE + 2 };

const int kDozenStep[4] = {-5, -1, 1, 5};
const char* const kDay[6] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
const char* const kSky[4] = {"A hot, bright morning", "A fair morning", "A dull, grey morning", "Rain"};
const char* const kWas[4] = {"hot", "fair", "dull", "wet"};
const char* const kCrowd[3] = {"A shilling day: the crowds will come", "A half-crown day: fewer, and better off",
                               "A five-shilling day: carriage folk only"};

// Pounds, shillings and pence.
std::string lsd(int pence) {
    int p = pence < 0 ? -pence : pence;
    int pounds = p / 240, s = (p % 240) / 12, d = p % 12;
    std::string out = pence < 0 ? "-" : "";
    if (pounds) out += "\xC2\xA3" + grouped(pounds) + " ";
    if (pounds || s) out += std::to_string(s) + "s ";
    return out + std::to_string(d) + "d";
}
} // namespace

void GingerApp::io(GameArchive& a) {
    a(m_best);
    a(m_fortnights);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void GingerApp::forget() {
    m_g = Stall();
    m_active = false;
    m_best = m_fortnights = 0;
}

const GameShell::HelpPage* GingerApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The day's trade",
         "Each morning decide how many dozen bottles to brew, the price of a glass, and how many "
         "sandwich-board men to send round the park at sixpence each.\n"
         "Thirst follows the weather: a hot day sells half as much again as a fair one, a wet day a quarter. "
         "The morning sky is right about seven times in ten."},
        {"Who comes",
         "Monday to Thursday are shilling days, with great crowds who will pay a penny or tuppence and not "
         "much more. Friday is a half-crown day and Saturday a five-shilling day: far fewer people, who hardly "
         "mind the price.\n"
         "Now and then the Queen visits, and trade nearly doubles; or a thunderstorm empties the park."},
        {"The reckoning",
         "Half of what is not sold keeps until tomorrow; the rest is wasted. The brewer's price for a dozen "
         "rises as the summer goes on.\n"
         "You begin with ten shillings. Twelve pence make a shilling and twenty shillings a pound; your purse "
         "after the twelfth day is your score."},
    };
    count = 3;
    return pages;
}

void GingerApp::onAction(int action) {
    Stall& g = m_g;
    if (action == A_NEW) {
        g.start(m_rng);
        m_active = true;
        m_newBest = false;
        show(MORNING);
    } else if (action == A_OPEN) {
        g.open(m_rng);
        if (!g.over) {
            render();
            return;
        }
        m_fortnights++;
        m_newBest = g.cash > m_best;
        if (m_newBest) m_best = g.cash;
        m_active = false;
        show(END);
    } else if (action >= A_DOZENS && action < A_DOZENS + 4) {
        g.adjustDozens(kDozenStep[action - A_DOZENS]);
        render();
    } else if (action >= A_PRICE && action < A_PRICE + 2) {
        g.adjustPrice(action == A_PRICE ? -1 : 1);
        render();
    } else if (action >= A_BOARDS && action < A_BOARDS + 2) {
        g.adjustBoards(action == A_BOARDS ? -1 : 1);
        render();
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void GingerApp::drawScreen() {
    if (m_screen >= PLAY) {
        if (m_g.over) drawEnd();
        else drawMorning();
        return;
    }
    TitleInfo t;
    t.icon = ICON_BOTTLE;
    t.intro = "Hyde Park, the summer of 1851. Six million people are coming to see the Great Exhibition in its palace "
              "of glass, and they will be thirsty. You have a barrow, a licence and ten shillings.";
    if (m_fortnights) t.record = "Best " + lsd(m_best) + "  \xC2\xB7  " + GameKit::plural(m_fortnights, "fortnight", "fortnights");
    t.continueDetail = std::string(kDay[m_g.day % 6]) + ", day " + std::to_string(m_g.day + 1) + " of 12  \xC2\xB7  " + lsd(m_g.cash);
    t.optionsLabel = m_active ? "New fortnight (abandons this one)" : "The barrow is loaded";
    TitleOption o = {"Set up the stall", "Twelve days, ten shillings in hand", A_NEW};
    t.options.push_back(o);
    drawTitle(t);
}

void GingerApp::drawMorning() {
    const Stall& g = m_g;
    head(std::string(kDay[g.day % 6]) + ", day " + std::to_string(g.day + 1) + " of 12", "Rules");
    int y = HEADER_H + 12;

    std::string yesterday;
    if (g.day == 0) {
        yesterday = "The palace of glass shines across the park, and the first omnibuses are setting down at the gates.";
    } else {
        yesterday = std::string("A ") + kWas[g.weather] + " day. ";
        if (g.lastEvent == Stall::QUEEN) yesterday += "The Queen came, and half London after her. ";
        else if (g.lastEvent == Stall::THUNDER) yesterday += "A thunderstorm emptied the park. ";
        yesterday += "You sold " + grouped(g.sold) + (g.sold == 1 ? " glass" : " glasses") + " and took " + lsd(g.takings) + ". ";
        if (g.wanted > g.sold) yesterday += grouped(g.wanted - g.sold) + " more went away thirsty.";
        else if (g.spoiled > 0) yesterday += grouped(g.spoiled) + " bottles were wasted.";
    }
    y = card(y, g.day == 0 ? "The first of May" : "Yesterday", yesterday, 3) + 12;

    text(g.event == Stall::QUEEN ? std::string(kSky[g.forecast]) + ", and the Queen is expected" : kSky[g.forecast], MARGIN, y, FONT_BODY,
         BLACK, true);
    y += lineHeight(FONT_BODY) + 4;
    text(kCrowd[g.crowd()], MARGIN, y, SMALL, INK);
    y += lineHeight(SMALL) + 12;

    Cell c[3] = {
        {"Purse", lsd(g.cash), ""},
        {"In the cellar", GameKit::plural(g.kept, "bottle", "bottles"), ""},
        {"A dozen costs", std::to_string(g.dozenCost()) + "d", ""},
    };
    cells(y, c, 3);
    y += 76;
    hRule(y - 6);

    stepper(y, "Brew " + grouped(g.dozens) + " dozen", grouped(g.stock()) + " glasses to sell", A_DOZENS);
    y += 92;
    stepper(y, std::to_string(g.price) + "d a glass", g.price == 1 ? "A penny" : (g.price == 2 ? "Tuppence" : (g.price == 3 ? "Threepence"
                                                              : (g.price == 6 ? "Sixpence" : std::to_string(g.price) + " pence"))),
            A_PRICE, false);
    y += 92;
    stepper(y, GameKit::plural(g.boards, "board man", "board men"), "Sixpence each for the day", A_BOARDS, false);
    y += 100;

    text("The day's outlay", MARGIN, y, SMALL, INK);
    textRight(lsd(g.cost()) + " of " + lsd(g.cash), W - MARGIN, y, SMALL, BLACK, true);

    button(Rect(MARGIN, H - 16 - 68, W - 2 * MARGIN, 68), "Open the stall", A_OPEN, true);
}

void GingerApp::drawEnd() {
    const Stall& g = m_g;
    int c = g.cash;
    head("The fortnight's end");
    int y = HEADER_H + 20;
    icon(ICON_BOTTLE, MARGIN, y, 90);
    const char* headline = c < 120 ? "Out of pocket" : (c < 1200 ? "A living, barely" : (c < 2400 ? "A tidy trade" : (c < 3600
                         ? "The best pitch in the park" : "A fortune in pennies")));
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    const char* story = c < 120 ? "You go home with less than you came with. The barrow will have to be sold."
                      : c < 1200 ? "It has paid for your lodging and not much more. A sharper eye on the weather would have helped."
                      : c < 2400 ? "A fortnight's honest profit in copper and silver. The Exhibition has months to run yet."
                      : c < 3600 ? "The policemen know your pitch and the omnibus men recommend it. You are thinking of a second barrow."
                                 : "Messrs Schweppe paid a fortune for the right to sell inside the palace. You have done as "
                                   "well outside it for the price of a licence.";
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;
    row(y, "You began with", lsd(120));
    row(y, "Last day's takings", lsd(g.takings));
    y += 8;
    row(y, "Your purse", lsd(c), true);
    text(m_newBest ? "A new best!" : "Best " + lsd(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Another fortnight", A_NEW);
}
