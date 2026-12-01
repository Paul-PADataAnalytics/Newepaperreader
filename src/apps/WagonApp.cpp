#include "WagonApp.h"

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Trail;

namespace {
enum Action {
    A_LEVEL = 1, A_STEADY = A_LEVEL + Trail::LEVELS, A_HARD, A_HUNT, A_REST,
    A_RATIONS,                       // + 0..2
    A_FORD = A_RATIONS + 3, A_FLOAT, A_FERRY, A_WAIT,
    A_BUY,                           // + goods
    A_FORT_REST = A_BUY + 4, A_LEAVE,
};

const char* const kStop[Trail::STOPS + 1] = {
    "the Kansas River", "the Big Blue River", "Fort Kearny", "Fort Laramie", "Independence Rock", "the Green River",
    "Fort Bridger", "Fort Hall", "the Snake River", "Fort Boise", "The Dalles", "Oregon City",
};
const char* const kLevel[Trail::LEVELS] = {"A banker from Boston", "A carpenter from Ohio", "A farmer from Illinois"};
const char* const kRations[3] = {"Filling", "Meagre", "Bare bones"};
const char* const kGoods[4] = {"Food, 100 lb", "A yoke ox", "A spare wheel or axle", "A box of powder and shot"};

std::string capital(const std::string& s) {
    std::string out = s;
    if (out.compare(0, 4, "the ") == 0) out = "The " + out.substr(4);
    return out;
}

// The wagons leave Independence on the first of May.
std::string date(int week) {
    static const char* const kMonth[8] = {"May", "June", "July", "August", "September", "October", "November", "December"};
    static const int kDays[8] = {31, 30, 31, 31, 30, 31, 30, 31};
    int day = week * 7, m = 0;
    while (m < 7 && day >= kDays[m]) day -= kDays[m++];
    return std::to_string(day + 1) + " " + kMonth[m];
}

const char* healthWord(int h) { return h >= 75 ? "Good" : (h >= 50 ? "Fair" : (h >= 30 ? "Poor" : "Very poor")); }

std::string dollars(int v) { return "$" + grouped(v); }
} // namespace

void WagonApp::io(GameArchive& a) {
    a(m_best);
    a(m_journeys);
    a(m_arrived);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
    a(m_headline);
    a(m_log);
}

void WagonApp::forget() {
    m_g = Trail();
    m_active = false;
    m_headline.clear();
    m_log.clear();
    m_best = m_journeys = m_arrived = 0;
}

const GameShell::HelpPage* WagonApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The week",
         "Each week travel steadily, drive hard (further, but it wears everyone down and kills oxen), stop to "
         "hunt, which costs a box of powder and half the week's travel, or rest in camp.\n"
         "Set the rations too. Filling keeps the party well; meagre and bare bones save food and cost health. "
         "When health is poor people begin to die, and sickness can strike at any time."},
        {"Rivers and forts",
         "At a river, ford it if it is shallow, caulk the wagon and float it, pay the ferryman, or wait a week "
         "for the water to fall. A swamped wagon loses food, perhaps an ox, perhaps a life.\n"
         "The forts sell food, oxen, spare parts and powder, dearer the further west. A broken wheel with no "
         "spare costs days; with fewer than four oxen the wagon slows, and with none it stops for good."},
        {"The season",
         "It is two thousand miles and the going is slower in the mountains. From the middle of September "
         "snow can close the passes, and a party still on the trail in the middle of November is lost.\n"
         "The score counts the people who arrive, their health and what is left, doubled for the carpenter "
         "and trebled for the farmer, who start with less money."},
    };
    count = 3;
    return pages;
}

void WagonApp::begin(int level) {
    m_g.start(level, m_rng);
    m_active = true;
    m_newBest = false;
    m_headline = "Independence, Missouri";
    m_log.clear();
    m_log.push_back("The wagon is loaded and the oxen are yoked. The first of May: two thousand miles to go.");
    show(ROAD);
}

// Turns what the model says happened into a few lines for the page.
void WagonApp::report(const std::string& lead) {
    const Trail& g = m_g;
    m_log.clear();
    if (!lead.empty()) m_log.push_back(lead);
    switch (g.event) {
        case Trail::SICKNESS: m_log.push_back("Cholera in the camp."); break;
        case Trail::WHEEL_MENDED: m_log.push_back("A wheel broke on the rocks; the spare went on."); break;
        case Trail::WHEEL_LOST: m_log.push_back("A wheel broke and there was no spare. Days were lost mending it."); break;
        case Trail::OX_LOST: m_log.push_back("An ox died in the traces."); break;
        case Trail::THIEF: m_log.push_back("Thieves in the night: " + std::to_string(g.eventN) + " lb of food gone."); break;
        case Trail::GOOD_GRASS: m_log.push_back("Good grass and sweet water. Everyone is the better for it."); break;
        case Trail::SNOW: m_log.push_back("Snow in the passes. The wagon could barely move."); break;
        default: break;
    }
    if (g.mishap == Trail::SWAMPED) {
        std::string s = "The wagon swamped in mid-stream: " + std::to_string(g.lostFood) + " lb of food lost";
        if (g.lostOx) s += ", and an ox";
        m_log.push_back(s + ".");
    }
    if (g.starved) m_log.push_back("There is nothing left to eat.");
    if (g.died == 1) m_log.push_back(g.drowned ? "One of the party was drowned." : "One of the party died, and was buried beside the trail.");
    else if (g.died > 1) m_log.push_back(std::to_string(g.died) + " of the party died, and were buried beside the trail.");
}

void WagonApp::after() {
    if (m_g.phase != Trail::OVER) {
        render();
        return;
    }
    m_journeys++;
    if (m_g.end == Trail::ARRIVED) m_arrived++;
    m_newBest = m_g.score() > m_best;
    if (m_newBest) m_best = m_g.score();
    m_active = false;
    show(END);
}

void WagonApp::onAction(int action) {
    Trail& g = m_g;
    if (action >= A_LEVEL && action < A_LEVEL + Trail::LEVELS) {
        begin(action - A_LEVEL);
    } else if (action >= A_STEADY && action <= A_REST) {
        int act = action - A_STEADY;
        if (!g.can(act)) return;
        g.travel(act, m_rng);
        std::string lead = act == Trail::REST ? "A week in camp."
                         : act == Trail::HUNT ? "The hunters brought in " + std::to_string(g.shot) + " lb of meat, and you made " +
                                                    std::to_string(g.made) + " miles."
                                              : "You made " + std::to_string(g.made) + " miles.";
        m_headline = act == Trail::REST ? "In camp" : "On the trail";
        if (g.reached && g.phase != Trail::OVER) {
            int s = g.phase == Trail::ROAD ? g.stop - 1 : g.stop;
            lead += std::string(" You have come to ") + kStop[s] + ".";
            m_headline = capital(kStop[s]);
        }
        report(lead);
        after();
    } else if (action >= A_RATIONS && action < A_RATIONS + 3) {
        g.setRations(action - A_RATIONS);
        render();
    } else if (action >= A_FORD && action <= A_WAIT) {
        int how = action - A_FORD;
        if (!g.canCross(how)) return;
        std::string river = capital(kStop[g.stop]);
        g.cross(how, m_rng);
        if (how == Trail::WAIT) {
            m_headline = river;
            report("A week on the bank. The water now stands at " + GameKit::plural(g.depth, "foot", "feet") + ".");
        } else {
            m_headline = "Across " + std::string(kStop[g.stop - 1]);
            report(g.mishap == Trail::SAFE ? (how == Trail::FERRY ? "The ferryman poled you over, dry." : "The wagon came over safely.")
                                           : "");
        }
        after();
    } else if (action >= A_BUY && action < A_BUY + 4) {
        g.buy(action - A_BUY);
        render();
    } else if (action == A_FORT_REST) {
        g.restAtFort(m_rng);
        report("A week's rest inside the stockade.");
        after();
    } else if (action == A_LEAVE) {
        std::string fort = capital(kStop[g.stop]);
        g.leaveFort();
        m_headline = "On the trail";
        m_log.clear();
        m_log.push_back("The gates of " + fort + " close behind you.");
        after();
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void WagonApp::drawScreen() {
    if (m_screen >= PLAY) {
        // The page follows the journey, whatever screen number was saved.
        if (m_g.phase == Trail::OVER) drawEnd();
        else if (m_g.phase == Trail::RIVER) drawRiver();
        else if (m_g.phase == Trail::FORT) drawFort();
        else drawRoad();
        return;
    }
    TitleInfo t;
    t.icon = ICON_WAGON;
    t.intro = "Independence, Missouri, 1848. Five of you, six oxen and everything you own in one wagon. Oregon is "
              "two thousand miles off, beyond the plains, the Rockies and the Blue Mountains, and the snow comes early.";
    if (m_journeys) {
        t.record = "Best " + grouped(m_best) + "  \xC2\xB7  " + std::to_string(m_arrived) + " of " +
                   GameKit::plural(m_journeys, "journey", "journeys") + " reached Oregon";
    }
    t.continueDetail = date(m_g.week) + "  \xC2\xB7  mile " + grouped(m_g.miles) + "  \xC2\xB7  " + std::to_string(m_g.people) + " alive";
    t.optionsLabel = m_active ? "New journey (abandons this one)" : "Who are you?";
    for (int i = 0; i < Trail::LEVELS; i++) {
        TitleOption o;
        o.title = kLevel[i];
        o.detail = dollars(Trail::startCash(i)) + " in hand" + (i == 0 ? "" : (i == 1 ? "; the score counts double" : "; the score counts treble"));
        o.action = A_LEVEL + i;
        t.options.push_back(o);
    }
    drawTitle(t);
}

void WagonApp::drawStores(int y) {
    const Trail& g = m_g;
    Cell top[4] = {
        {"Party", std::to_string(g.people) + " of 5", ""},
        {"Health", healthWord(g.health), ""},
        {"Food", grouped(g.food) + " lb", ""},
        {"Oxen", std::to_string(g.oxen), ""},
    };
    cells(y, top, 4);
    Cell low[4] = {
        {"Spares", std::to_string(g.parts), ""},
        {"Powder", GameKit::plural(g.ammo, "box", "boxes"), ""},
        {"Cash", dollars(g.cash), ""},
        {"Eating", std::to_string(g.eats()) + " lb", ""},
    };
    cells(y + 68, low, 4);
}

void WagonApp::drawRoad() {
    const Trail& g = m_g;
    head(date(g.week), "Rules");
    int y = HEADER_H + 12;
    text(grouped(g.miles) + " of 2,000 miles", MARGIN, y, FONT_BODY, BLACK, true);
    int toNext = Trail::stopMile(g.stop) - g.miles;
    textRight(std::string(kStop[g.stop < Trail::STOPS ? g.stop : Trail::STOPS]) + ", " + std::to_string(toNext) + " mi", W - MARGIN, y + 2,
              SMALL, DARK);
    progressBar(MARGIN, y + lineHeight(FONT_BODY) + 8, W - 2 * MARGIN, 8, g.miles / (float)Trail::GOAL);
    y += lineHeight(FONT_BODY) + 26;
    drawStores(y);
    y += 140;

    Rect seg(MARGIN, y, W - 2 * MARGIN, 56);
    segmented(seg, {kRations[0], kRations[1], kRations[2]}, g.rations, SMALL);
    for (int i = 0; i < 3; i++) addButton(Rect(seg.x + i * seg.w / 3, seg.y - 6, seg.w / 3, seg.h + 12), A_RATIONS + i);
    y += 68;

    const int buttonsTop = H - 16 - 2 * 84 - 10;
    text(m_headline, MARGIN, y, FONT_BODY, BLACK, true);
    lines(y + lineHeight(FONT_BODY) + 6, m_log, buttonsTop - 6);

    int cw = (W - 2 * MARGIN - 12) / 2;
    Rect r1(MARGIN, buttonsTop, cw, 84), r2(MARGIN + cw + 12, buttonsTop, cw, 84);
    Rect r3(MARGIN, buttonsTop + 94, cw, 84), r4(MARGIN + cw + 12, buttonsTop + 94, cw, 84);
    option(r1, "Travel steadily", "About " + std::to_string(g.milesFor(Trail::STEADY)) + " miles", A_STEADY, true);
    option(r2, "Drive hard", "About " + std::to_string(g.milesFor(Trail::HARD)) + ", hard on all", A_HARD);
    option(r3, "Stop to hunt", g.ammo > 0 ? "Meat, and " + std::to_string(g.milesFor(Trail::HUNT)) + " miles" : "No powder left", A_HUNT,
           false, g.can(Trail::HUNT));
    option(r4, "Rest in camp", "Health mends; no miles", A_REST);
}

void WagonApp::drawRiver() {
    const Trail& g = m_g;
    head(capital(kStop[g.stop]), "Rules");
    int y = HEADER_H + 12;
    std::string water = "The water is " + GameKit::plural(g.depth, "foot", "feet") + " deep" +
                        (g.depth <= 2 ? " and slow." : (g.depth <= 4 ? " and running steadily." : " and running fast."));
    y = card(y, date(g.week), water + " The wagon must get across.", 2) + 12;
    drawStores(y);
    y += 144;
    lines(y, m_log, H - 16 - 4 * 86);

    int by = H - 16 - 4 * 86 + 6;
    const int bh = 78, pitch = 86;
    option(Rect(MARGIN, by, W - 2 * MARGIN, bh), "Ford the river", g.depth <= 2 ? "Shallow enough: little risk"
                                                                               : std::to_string(g.fordRisk()) + " in 100 she swamps",
           A_FORD, g.depth <= 2);
    option(Rect(MARGIN, by + pitch, W - 2 * MARGIN, bh), "Caulk the wagon and float it", std::to_string(g.floatRisk()) + " in 100 she swamps",
           A_FLOAT);
    option(Rect(MARGIN, by + 2 * pitch, W - 2 * MARGIN, bh), "Pay the ferryman",
           g.canCross(Trail::FERRY) ? dollars(Trail::FERRY_FARE) + ", and over dry" : "He wants " + dollars(Trail::FERRY_FARE), A_FERRY,
           g.depth > 2 && g.canCross(Trail::FERRY), g.canCross(Trail::FERRY));
    option(Rect(MARGIN, by + 3 * pitch, W - 2 * MARGIN, bh), "Wait a week", "The water may fall, or rise", A_WAIT);
}

void WagonApp::drawFort() {
    const Trail& g = m_g;
    head(capital(kStop[g.stop]), "Rules");
    int y = HEADER_H + 12;
    text(date(g.week), MARGIN, y, FONT_BODY, BLACK, true);
    textRight(dollars(g.cash) + " in hand", W - MARGIN, y, FONT_BODY, BLACK, true);
    y += lineHeight(FONT_BODY) + 10;
    drawStores(y);
    y += 144;
    GameKit::sectionLabel(y, "The sutler's prices");
    y += 34;
    for (int i = 0; i < 4; i++) {
        int ry = y + i * 74;
        hRule(ry);
        text(kGoods[i], MARGIN, ry + 20, FONT_BODY, BLACK, true);
        Rect buy(W - MARGIN - 150, ry + 8, 150, 58);
        bool ok = g.canBuy(i);
        UI::button(buy, dollars(Trail::price(i, g.fort())), ButtonStyle::SECONDARY, FONT_BODY, ok);
        if (ok) addButton(Rect(buy.x - 8, ry, buy.w + 16, 74), A_BUY + i);
    }
    y += 4 * 74;
    hRule(y);
    lines(y + 10, m_log, H - 16 - 68 - 8);

    int by = H - 16 - 68;
    Rect rest(MARGIN, by, (W - 2 * MARGIN - 16) / 2, 68);
    Rect leave(rest.x + rest.w + 16, by, rest.w, 68);
    button(rest, "Rest a week", A_FORT_REST);
    button(leave, "Move on", A_LEAVE, true);
}

void WagonApp::drawEnd() {
    const Trail& g = m_g;
    static const char* const kHead[5] = {"", "Oregon City", "The end of the trail", "Stranded", "Snowed in"};
    head(kHead[g.end]);
    int y = HEADER_H + 20;
    icon(ICON_WAGON, MARGIN, y, 90);
    const char* headline = g.end == Trail::ARRIVED ? "The Willamette Valley" : (g.end == Trail::PERISHED ? "No one is left"
                         : (g.end == Trail::STRANDED ? "No oxen to pull her" : "The passes are closed"));
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    std::string story;
    switch (g.end) {
        case Trail::ARRIVED:
            story = g.people == 5 ? "On " + date(g.week) + " the wagon rolls down into Oregon City with every one of you aboard. "
                                    "There is land here for the asking, and it is green."
                                  : "On " + date(g.week) + " the wagon rolls down into Oregon City. " +
                                        GameKit::plural(5 - g.people, "grave lies", "graves lie") + " behind you on the trail, but you are here.";
            break;
        case Trail::PERISHED:
            story = "The last of your party died near " + std::string(kStop[g.stop < Trail::STOPS ? g.stop : Trail::STOPS]) +
                    ". Another train found the wagon and wrote your names on a board.";
            break;
        case Trail::STRANDED:
            story = "The last ox is dead and the wagon will go no further. You walk on with what you can carry, and "
                    "are taken in by a train that passes a week later.";
            break;
        default:
            story = "Snow has closed the trail ahead and behind. You winter in a brush hut and come out in the "
                    "spring, those of you who come out at all.";
            break;
    }
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;
    row(y, "Miles travelled", grouped(g.miles) + " of 2,000");
    row(y, "Weeks on the trail", std::to_string(g.week));
    row(y, "Still living", std::to_string(g.people) + " of 5");
    y += 8;
    row(y, "Score", grouped(g.score()), true);
    text(m_newBest ? "A new best!" : "Best " + grouped(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Set out again", A_TITLE, "");
}
