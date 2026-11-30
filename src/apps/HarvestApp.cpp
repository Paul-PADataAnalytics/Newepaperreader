#include "HarvestApp.h"

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Sumer;

namespace {
enum Action {
    A_NEW = 1, A_SEAL, A_RESET,
    A_LAND,   // four steps each: big down, down, up, big up
    A_FEED = A_LAND + 4,
    A_PLANT = A_FEED + 4,
};

const int kLandStep[4] = {-100, -10, 10, 100};
const int kFeedStep[4] = {-25, -5, 5, 25};  // people
const int kPlantStep[4] = {-100, -10, 10, 100};

std::string bushels(int n) { return grouped(n) + (n == 1 ? " bushel" : " bushels"); }
} // namespace

void HarvestApp::io(GameArchive& a) {
    a(m_best);
    a(m_reigns);
    a(m_golden);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void HarvestApp::forget() {
    m_g = Sumer();
    m_active = false;
    m_best = m_reigns = m_golden = 0;
}

const GameShell::HelpPage* HarvestApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The year's orders",
         "Each person needs 20 bushels of grain a year. Each can till 10 acres, and an acre takes half a "
         "bushel of seed. The harvest brings between one and five bushels an acre.\n"
         "Set how much land to buy or sell, how many people to feed and how many acres to sow, then seal "
         "the orders. The single arrows change a figure a little, the double arrows a lot."},
        {"Lean years",
         "The price of land changes every year. In a lean year, sell fields to buy grain: a hungry city "
         "grows nothing next year either. In a fat year, buy fields while they are cheap.\n"
         "Rats may eat part of the store, plague may halve the city, and new people come when nobody has "
         "starved and the granary is full."},
        {"Judgement",
         "Let more than 45 in every 100 starve in one year and you are driven from the city at once.\n"
         "After ten harvests you are judged on how many starved and on how much land there is for each "
         "citizen: ten acres a head, and almost no one starved, is a golden age."},
    };
    count = 3;
    return pages;
}

void HarvestApp::onAction(int action) {
    if (action == A_NEW) {
        m_g.start(m_rng);
        m_active = true;
        m_newBest = false;
        show(PLAN);
    } else if (action == A_RESET) {
        m_g.defaultPlan();
        render();
    } else if (action == A_SEAL) {
        m_g.commit(m_rng);
        if (!m_g.over) {
            render();
            return;
        }
        m_reigns++;
        if (m_g.rating() == 3) m_golden++;
        m_newBest = m_g.score() > m_best;
        if (m_newBest) m_best = m_g.score();
        m_active = false;
        show(END);
    } else if (action >= A_LAND && action < A_LAND + 4) {
        m_g.adjustLand(kLandStep[action - A_LAND]);
        render();
    } else if (action >= A_FEED && action < A_FEED + 4) {
        m_g.adjustFeed(kFeedStep[action - A_FEED] * Sumer::RATION);
        render();
    } else if (action >= A_PLANT && action < A_PLANT + 4) {
        m_g.adjustPlant(kPlantStep[action - A_PLANT]);
        render();
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void HarvestApp::drawScreen() {
    if (m_screen == PLAN) {
        drawPlan();
    } else if (m_screen == END) {
        drawEnd();
    } else {
        TitleInfo t;
        t.icon = ICON_ZIGGURAT;
        t.intro = "Ur, in the land of Sumer, four thousand years ago. The king has made you steward of the city's "
                  "grain and fields for ten years. Feed the people, sow the land, and buy or sell fields as the "
                  "price turns.";
        if (m_reigns) {
            t.record = "Best " + grouped(m_best) + "  \xC2\xB7  " + std::to_string(m_golden) + " golden " +
                       (m_golden == 1 ? "age" : "ages") + " in " + GameKit::plural(m_reigns, "reign", "reigns");
        }
        t.continueDetail = "Year " + std::to_string(m_g.year) + " of 10  \xC2\xB7  " + GameKit::plural(m_g.people, "person", "people");
        t.optionsLabel = m_active ? "New reign (abandons this one)" : "The king's seal";
        TitleOption o = {"Take up the seal", "Ten harvests as steward of the city", A_NEW};
        t.options.push_back(o);
        drawTitle(t);
    }
}

// One line of the plan: what is ordered on the left, four arrows on the right.
void HarvestApp::stepper(int y, const std::string& title, const std::string& detail, int firstAction) {
    const int bw = 56, bh = 60, gap = 6;
    int bx = W - MARGIN - 4 * bw - 3 * gap;
    int tw = bx - MARGIN - 10;
    text(ellipsize(title, tw, FONT_BODY, true), MARGIN, y + 6, FONT_BODY, BLACK, true);
    text(ellipsize(detail, tw, SMALL), MARGIN, y + 6 + lineHeight(FONT_BODY) + 4, SMALL, DARK);
    for (int i = 0; i < 4; i++) {
        Rect r(bx + i * (bw + gap), y + 10, bw, bh);
        fillRoundRect(r.x, r.y, r.w, r.h, 10, WHITE);
        strokeRoundRect(r.x, r.y, r.w, r.h, 10, 2, BLACK);
        int cx = r.x + bw / 2, cy = r.y + bh / 2;
        bool left = i < 2, twice = i == 0 || i == 3;
        if (twice) {
            if (left) { chevronLeft(cx - 7, cy, 22); chevronLeft(cx + 7, cy, 22); }
            else { chevronRight(cx - 7, cy, 22); chevronRight(cx + 7, cy, 22); }
        } else if (left) {
            chevronLeft(cx, cy, 22);
        } else {
            chevronRight(cx, cy, 22);
        }
        addButton(Rect(r.x - gap / 2, y, bw + gap, bh + 20), firstAction + i);
    }
    hRule(y + 88);
}

void HarvestApp::drawPlan() {
    const Sumer& g = m_g;
    head("Year " + std::to_string(g.year) + " of 10", "Rules");

    std::string report;
    if (g.year == 1) {
        report = "The old steward leaves you a full granary. Last year the fields gave three bushels an acre, and "
                 "the rats ate two hundred.";
    } else {
        report = "The harvest was " + std::to_string(g.yield) + (g.yield == 1 ? " bushel" : " bushels") + " an acre, " +
                 bushels(g.harvest) + " in all. ";
        if (g.rats > 0) report += "Rats ate " + grouped(g.rats) + ". ";
        if (g.starved > 0) report += GameKit::plural(g.starved, "person", "people") + " starved. ";
        else report += GameKit::plural(g.arrived, "person", "people") + " came to the city. ";
        if (g.plague > 0) report += "A plague carried off " + std::to_string(g.plague) + "!";
    }
    int y = card(HEADER_H + 12, g.year == 1 ? "You take office" : "The scribes report", report, 3) + 12;

    Cell c[4] = {
        {"People", grouped(g.people), ""},
        {"Grain", grouped(g.grain), "bushels"},
        {"Land", grouped(g.land), "acres"},
        {"Land price", std::to_string(g.price), "bu an acre"},
    };
    cells(y, c, 4);
    y += 98;
    hRule(y - 6);

    std::string land = g.planLand > 0 ? "Buying " + grouped(g.planLand) + " for " + grouped(g.planLand * g.price)
                     : g.planLand < 0 ? "Selling " + grouped(-g.planLand) + " for " + grouped(-g.planLand * g.price)
                                      : "No land changes hands";
    stepper(y, "Land", land, A_LAND);
    y += 92;
    int fed = g.fed();
    stepper(y, "Feed " + grouped(fed > g.people ? g.people : fed) + " of " + grouped(g.people), bushels(g.planFeed), A_FEED);
    y += 92;
    int tillable = g.landAfter() < g.people * Sumer::TILL ? g.landAfter() : g.people * Sumer::TILL;
    stepper(y, "Sow " + grouped(g.planPlant) + " acres", "Of " + grouped(tillable) + " that can be tilled", A_PLANT);
    y += 100;

    text("Left in the granary", MARGIN, y, SMALL, INK);
    textRight(bushels(g.grainLeft()), W - MARGIN, y, SMALL, BLACK, true);
    y += lineHeight(SMALL) + 6;
    int hungry = g.people - fed;
    if (hungry > 0) {
        bool fatal = hungry * 100 > 45 * g.people;
        text(fatal ? GameKit::plural(hungry, "person", "people") + " will starve: the city will rise against you!"
                   : GameKit::plural(hungry, "person", "people") + " will starve this year.",
             MARGIN, y, SMALL, BLACK, true);
    } else if (g.planPlant < tillable) {
        text(grouped(tillable - g.planPlant) + " acres will lie fallow.", MARGIN, y, SMALL, DARK);
    } else {
        text("Everyone is fed and every field is sown.", MARGIN, y, SMALL, DARK);
    }

    int by = H - 16 - 68;
    Rect reset(MARGIN, by, (W - 2 * MARGIN - 16) * 2 / 5, 68);
    Rect seal(reset.x + reset.w + 16, by, W - 2 * MARGIN - reset.w - 16, 68);
    button(reset, "Reset plan", A_RESET);
    button(seal, "Seal the orders", A_SEAL, true);
}

void HarvestApp::drawEnd() {
    const Sumer& g = m_g;
    static const char* const kHead[4] = {"A poor steward", "A hard master", "A fair steward", "A golden age"};
    int rating = g.rating();
    head(g.deposed ? "Driven from the city" : kHead[rating]);
    int y = HEADER_H + 20;
    icon(ICON_ZIGGURAT, MARGIN, y, 90);
    textWrapped(g.deposed ? "The people have risen" : (g.year > Sumer::YEARS ? "Ten harvests are in" : "The city is empty"),
                MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    std::string story;
    if (g.deposed) {
        story = GameKit::plural(g.starved, "person", "people") + " starved in a single year. A crowd broke down the granary doors, "
                "and you fled the city by night with nothing but your seal.";
    } else if (rating == 0) {
        story = "The people remember hunger and crowded fields. When your term ends, no one comes to the gate to see "
                "you go, and the scribes leave your name off the tablets.";
    } else if (rating == 1) {
        story = "The city has survived you, and that is the best that can be said. The people who are left would "
                "like to see you hanged from the ziggurat.";
    } else if (rating == 2) {
        story = "You have done no worse than most stewards. Some grumble still, but the granary stands and the "
                "fields are green.";
    } else {
        story = "The granaries are full, the fields are wide and no child has gone hungry. The scribes set your name "
                "beside the wisest kings of Sumer.";
    }
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;

    row(y, "People", grouped(g.people));
    row(y, "Land", grouped(g.land) + " acres, " + std::to_string(g.acresPerHead()) + " a head");
    row(y, "Starved in your time", grouped(g.totalStarved));
    row(y, "Grain in store", bushels(g.grain));
    y += 8;
    row(y, "Score", grouped(g.score()), true);
    text(m_newBest ? "A new best!" : "Best " + grouped(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Rule again", A_NEW);
}
