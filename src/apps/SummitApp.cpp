#include "SummitApp.h"

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Everest;

namespace {
enum Action { A_OXYGEN = 1, A_NO_OXYGEN, A_CLIMB, A_REST, A_DOWN, A_BASE, A_ASSAULT, A_GO_ON, A_TURN_BACK };

const char* const kCamp[Everest::CAMPS] = {"Base Camp", "Camp III", "Camp IV", "Camp V", "Camp VI"};
const char* const kCampNote[Everest::CAMPS] = {"below the glacier", "under the North Col", "the North Col", "on the north ridge",
                                               "the last tent"};
const char* const kStage[Everest::STAGES] = {"the Yellow Band", "the First Step", "the Second Step", "the summit"};
const char* const kStageTitle[Everest::STAGES] = {"The Yellow Band", "The First Step", "The Second Step", "The summit"};
const char* const kWeather[3] = {"Clear and still", "A bitter wind", "Blizzard"};
const char* const kWeatherDay[3] = {
    "The mountain stands sharp against a dark blue sky.",
    "A plume of snow streams from the summit ridge.",
    "Driving snow. Nothing can move on the upper mountain.",
};
const char* const kForecast[3] = {"Tomorrow looks settled.", "The sky promises wind tomorrow.",
                                  "Cloud is banking up: a storm tomorrow."};

std::string feet(int f) { return grouped(f) + " ft"; }

// Day 0 is the 20th of May.
std::string date(int day) {
    int d = 20 + day;
    return d <= 31 ? std::to_string(d) + " May" : std::to_string(d - 31) + " June";
}

std::string oclock(int hour) {
    static const char* const kHour[13] = {"twelve", "one", "two", "three", "four", "five", "six",
                                          "seven",  "eight", "nine", "ten", "eleven", "twelve"};
    if (hour == 12) return "noon";
    if (hour >= 24) return "midnight";
    return std::string(kHour[hour % 12]) + (hour < 12 ? " in the morning" : (hour < 18 ? " in the afternoon" : " in the evening"));
}

std::string signedNum(int v) { return (v >= 0 ? "+" : "\xE2\x88\x92") + std::to_string(v < 0 ? -v : v); }
} // namespace

void SummitApp::io(GameArchive& a) {
    a(m_bestFeet);
    a(m_bestScore);
    a(m_expeditions);
    a(m_summits);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
    a(m_log);
}

void SummitApp::forget() {
    m_g = Everest();
    m_active = false;
    m_log.clear();
    m_bestFeet = m_bestScore = m_expeditions = m_summits = 0;
}

const GameShell::HelpPage* SummitApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The mountain",
         "Each day you climb to the next camp, rest, or go down. Climbing costs strength; the night that "
         "follows restores it at the low camps and drains it at Camp V and above.\n"
         "The first climb to a new camp is harder, and so is the first night there. After that you are "
         "used to the height: climb high, then come down to recover."},
        {"Weather and time",
         "Wind makes every climb dearer. A blizzard stops all climbing, and a night in one above the North "
         "Col is punishing. Each evening the sky gives a forecast for tomorrow, right about three times in four.\n"
         "The monsoon breaks some time between the 10th and the 15th of June and ends the expedition."},
        {"The summit day",
         "From Camp VI the ridge is climbed in four stretches. Before each you see what it is likely to cost; "
         "then go on or turn back. Keep enough to get down: your strength must not run out on the ridge, "
         "and after dark the descent costs much more.\n"
         "Oxygen makes the ridge far easier, but the apparatus is a load on the way up. Your score is the "
         "height you reach, with a bonus for the summit and for doing it without oxygen."},
    };
    count = 3;
    return pages;
}

void SummitApp::begin(bool oxygen) {
    m_g.start(oxygen, m_rng);
    m_active = true;
    m_newBest = false;
    m_log.clear();
    m_log.push_back(oxygen ? "The porters shoulder the oxygen cylinders. The way lies up the East Rongbuk Glacier."
                           : "No cylinders, no apparatus: only lungs and legs. The way lies up the East Rongbuk Glacier.");
    show(CAMP);
}

void SummitApp::report(int action, int fromPos, int stageBefore) {
    const Everest& g = m_g;
    m_log.clear();
    if (action == Everest::GO_ON || action == Everest::TURN_BACK) {
        if (action == Everest::GO_ON && g.stage > stageBefore) {
            m_log.push_back(std::string("You reach ") + kStage[stageBefore] + ", " + feet(Everest::stageFeet(stageBefore)) + ".");
        }
        if (g.stormTurned) m_log.push_back("A blizzard sweeps the ridge. There is nothing for it but to go down.");
        if (g.benighted) m_log.push_back("Darkness catches you on the ridge, and the descent is a nightmare.");
        if (g.cameDown) m_log.push_back("You stumble into the tent at Camp VI.");
    } else {
        switch (action) {
            case Everest::CLIMB:
                m_log.push_back(std::string("You climb to ") + kCamp[g.pos] + ", " + feet(Everest::campFeet(g.pos)) + ".");
                break;
            case Everest::REST: m_log.push_back(std::string("A day of rest at ") + kCamp[g.pos] + "."); break;
            case Everest::DOWN: m_log.push_back(std::string("You go down to ") + kCamp[g.pos] + "."); break;
            case Everest::TO_BASE: m_log.push_back("You go all the way down to Base Camp."); break;
            default: break;
        }
        (void)fromPos;
    }
    if (g.phase != Everest::RIDGE) {
        if (g.newHeight) m_log.push_back("The first night at this height is a wretched one.");
        else if (g.night < 0) m_log.push_back("Little sleep in the thin air.");
        else if (g.night > 0 && g.phase == Everest::CAMP) m_log.push_back("A night's sleep restores you.");
    }
}

void SummitApp::act(int action) {
    if (!m_g.can(action)) return;
    int fromPos = m_g.pos, stageBefore = m_g.stage;
    m_g.act(action, m_rng);
    if (action == Everest::ASSAULT) {
        m_log.clear();
        m_log.push_back(m_g.weather == Everest::WIND ? "You leave the tent late, into a rising wind."
                                                     : "You leave the tent at first light.");
    } else {
        report(action, fromPos, stageBefore);
    }
    if (m_g.phase != Everest::OVER) {
        show(m_g.phase == Everest::RIDGE ? RIDGE : CAMP);
        return;
    }
    m_expeditions++;
    if (m_g.end == Everest::SUMMIT) m_summits++;
    if (m_g.highest > m_bestFeet) m_bestFeet = m_g.highest;
    m_newBest = m_g.score() > m_bestScore;
    if (m_newBest) m_bestScore = m_g.score();
    m_active = false;
    show(END);
}

void SummitApp::onAction(int action) {
    switch (action) {
        case A_OXYGEN: begin(true); break;
        case A_NO_OXYGEN: begin(false); break;
        case A_CLIMB: act(Everest::CLIMB); break;
        case A_REST: act(Everest::REST); break;
        case A_DOWN: act(Everest::DOWN); break;
        case A_BASE: act(Everest::TO_BASE); break;
        case A_ASSAULT: act(Everest::ASSAULT); break;
        case A_GO_ON: act(Everest::GO_ON); break;
        case A_TURN_BACK: act(Everest::TURN_BACK); break;
        default: break;
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void SummitApp::drawScreen() {
    // The playing screens follow the model rather than the screen number,
    // so that a damaged save cannot open the ridge for a climber in camp.
    if (m_screen >= PLAY && m_g.phase == Everest::OVER) {
        drawEnd();
    } else if (m_screen >= PLAY && m_g.phase == Everest::RIDGE) {
        drawRidge();
    } else if (m_screen >= PLAY) {
        drawCamp();
    } else {
        TitleInfo t;
        t.icon = ICON_MOUNTAIN;
        t.intro = "Tibet, May 1924. The third expedition to Everest is camped below the Rongbuk Glacier. Five camps "
                  "lead to the summit ridge, the monsoon is three weeks away, and no one has ever stood on top.";
        if (m_expeditions) {
            t.record = "Highest " + feet(m_bestFeet) + "  \xC2\xB7  " + std::to_string(m_summits) + " of " +
                       GameKit::plural(m_expeditions, "expedition", "expeditions") + " to the top";
        }
        t.continueDetail = date(m_g.day) + "  \xC2\xB7  " + (m_g.phase == Everest::RIDGE ? "on the summit ridge" : kCamp[m_g.pos]);
        t.optionsLabel = m_active ? "New expedition (abandons this one)" : "How will you climb?";
        TitleOption a = {"With oxygen", "Heavy to carry, but the ridge is far easier", A_OXYGEN};
        TitleOption b = {"Without oxygen", "Lighter loads, and a greater prize", A_NO_OXYGEN};
        t.options.push_back(a);
        t.options.push_back(b);
        drawTitle(t);
    }
}

// The route as a ladder of camps (or of the ridge above Camp VI), highest
// at the top, with a marker where the climber stands. Returns its bottom.
int SummitApp::drawLadder(int y, bool ridge) {
    const int rowH = 40, x = MARGIN + 14;
    int rows = ridge ? Everest::STAGES + 1 : Everest::CAMPS + 1;
    fillRect(x - 1, y + rowH / 2, 3, rowH * (rows - 1), LIGHT);
    for (int i = 0; i < rows; i++) {
        int level = rows - 1 - i;  // 0 = lowest row
        int cy = y + i * rowH + rowH / 2;
        std::string label, ft;
        bool here, done = false;
        if (ridge) {
            label = level == 0 ? "Camp VI" : kStageTitle[level - 1];
            ft = feet(level == 0 ? Everest::campFeet(Everest::CAMP6) : Everest::stageFeet(level - 1));
            here = level == m_g.stage;
            done = level < m_g.stage;
        } else {
            bool top = level == Everest::CAMPS;
            label = top ? "The summit" : kCamp[level];
            ft = feet(top ? (int)Everest::SUMMIT_FT : Everest::campFeet(level));
            here = !top && level == m_g.pos;
            done = !top && level <= m_g.accl && !here;
            if (!top && level > 0) label += std::string(", ") + kCampNote[level];
        }
        if (here) {
            fillRoundRect(MARGIN, y + i * rowH + 2, W - 2 * MARGIN, rowH - 4, 8, PALE);
            fillCircle(x, cy, 10, BLACK);
        } else {
            fillCircle(x, cy, 8, WHITE);
            fillCircle(x, cy, 8, done ? DARK : LIGHT);
            if (!done) fillCircle(x, cy, 5, WHITE);
        }
        text(ellipsize(label, W - 2 * MARGIN - 150, SMALL, here), x + 24, cy - lineHeight(SMALL) / 2, SMALL, here ? BLACK : INK,
             here);
        textRight(ft, W - MARGIN - 8, cy - lineHeight(SMALL) / 2, SMALL, here ? BLACK : DARK, here);
    }
    return y + rows * rowH;
}

void SummitApp::drawCamp() {
    const Everest& g = m_g;
    head(date(g.day), "Rules");
    int y = card(HEADER_H + 12, kWeather[g.weather], std::string(kWeatherDay[g.weather]) + " " + kForecast[g.forecast], 2);
    y = drawLadder(y + 8, false) + 8;
    meter(y, "Strength", g.strength);
    y += 34;
    int early = 21 - g.day, late = 26 - g.day;
    std::string monsoon = early > 1 ? "The monsoon is " + std::to_string(early) + " to " + std::to_string(late) + " days off."
                                    : (late > 1 ? "The monsoon may break any day now." : "The monsoon is upon you.");
    text(monsoon, MARGIN, y, SMALL, DARK);
    textRight(g.oxygen ? "With oxygen" : "No oxygen", W - MARGIN, y, SMALL, DARK);
    y += lineHeight(SMALL) + 8;

    const int buttonsTop = H - 16 - 2 * 84 - 10;
    lines(y, m_log, buttonsTop - 6);

    int cw = (W - 2 * MARGIN - 12) / 2;
    Rect r1(MARGIN, buttonsTop, cw, 84), r2(MARGIN + cw + 12, buttonsTop, cw, 84);
    Rect r3(MARGIN, buttonsTop + 94, cw, 84), r4(MARGIN + cw + 12, buttonsTop + 94, cw, 84);
    bool storm = g.weather == Everest::STORM;
    if (g.pos == Everest::CAMP6) {
        option(r1, "Go for the top", storm ? "Not in a blizzard" : "The summit ridge", A_ASSAULT, true, g.can(Everest::ASSAULT));
    } else {
        std::string detail = storm ? "Not in a blizzard"
                                   : "Strength " + signedNum(-g.climbCost()) + ", night " + signedNum(g.nightGain(g.pos + 1));
        option(r1, std::string("Climb to ") + kCamp[g.pos + 1], detail, A_CLIMB, !storm, g.can(Everest::CLIMB));
    }
    option(r2, "Rest here", "Day " + signedNum(Everest::restGain(g.pos)) + ", night " + signedNum(g.nightGain(g.pos)), A_REST,
           storm && g.pos != Everest::CAMP6);
    if (g.pos > Everest::BASE) {
        option(r3, std::string("Down to ") + kCamp[g.pos - 1],
               "Strength " + signedNum(storm ? -6 : -3) + ", night " + signedNum(g.nightGain(g.pos - 1)), A_DOWN);
    } else {
        option(r3, "Go down", "This is Base Camp", A_DOWN, false, false);
    }
    option(r4, "Down to Base", g.pos > Everest::CAMP3 ? "Strength " + signedNum(-g.pos * (storm ? 6 : 3)) + ", night +24"
                                                      : "Only from high camps",
           A_BASE, false, g.can(Everest::TO_BASE));
}

void SummitApp::drawRidge() {
    const Everest& g = m_g;
    head("Summit day", "Rules");
    std::string where = g.stage == 0 ? "Camp VI" : kStageTitle[g.stage - 1];
    std::string body = "It is " + oclock(g.hour) + ". " + (g.weather == Everest::CLEAR ? "The air is still and bitterly cold."
                                                                                       : "The wind is tearing at the ridge.");
    int y = card(HEADER_H + 12, where, body, 2);
    y = drawLadder(y + 8, true) + 8;
    meter(y, "Strength", g.strength);
    y += 40;
    int lo, hi;
    g.legCost(lo, hi);
    if (lo < 1) lo = 1;
    int down = (g.stage + 1) * 4 + (g.stage + 1) / 2;
    std::string odds = std::string("The stretch to ") + kStage[g.stage] + " will cost " + std::to_string(lo) + " to " +
                       std::to_string(hi) + " strength and two or three hours. Getting down from there costs about " +
                       std::to_string(down) + ", and far more after dark.";
    y = textWrapped(odds, MARGIN, y, W - 2 * MARGIN, SMALL, INK, 0, 5) + 6;
    if (g.strength <= hi + down) {
        text(g.strength <= lo ? "You have not the strength for it." : "It may leave nothing for the way down.", MARGIN, y, SMALL,
             BLACK, true);
        y += lineHeight(SMALL) + 6;
    }

    const int buttonsTop = H - 16 - 2 * 88 - 10;
    lines(y, m_log, buttonsTop - 6);
    Rect go(MARGIN, buttonsTop, W - 2 * MARGIN, 88), back(MARGIN, buttonsTop + 98, W - 2 * MARGIN, 88);
    option(go, "Go on", std::string("To ") + kStage[g.stage] + ", " + feet(Everest::stageFeet(g.stage)), A_GO_ON, true);
    option(back, "Turn back", g.stage == 0 ? "Back into the tent" : "Down to Camp VI while you can", A_TURN_BACK);
}

void SummitApp::drawEnd() {
    const Everest& g = m_g;
    static const char* const kHead[5] = {"", "The summit", "The monsoon", "Carried down", "Lost on the ridge"};
    head(kHead[g.end]);
    int y = HEADER_H + 20;
    icon(ICON_MOUNTAIN, MARGIN, y, 90);
    const char* headline = g.end == Everest::SUMMIT ? "The top of the world"
                         : g.end == Everest::WITHDREW ? "The mountain is closed"
                         : g.end == Everest::CARRIED ? "The expedition is over" : "Last seen going strong";
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    std::string story;
    switch (g.end) {
        case Everest::SUMMIT:
            story = "You stood on the highest point of the Earth, with all Tibet and Nepal below, and you came down "
                    "again to tell of it. The news will go round the world.";
            break;
        case Everest::WITHDREW:
            story = "The monsoon has broken. Snow buries the camps and avalanches sweep the North Col; the "
                    "expedition turns for home. Your highest point was " + feet(g.highest) + ".";
            break;
        case Everest::CARRIED:
            story = g.topped ? "You reached the top, but the descent took everything you had. The porters carried you down "
                               "to Base Camp, frostbitten and snow-blind."
                             : "Your strength gave out high on the mountain. The porters carried you down to Base Camp, "
                               "frostbitten and snow-blind, and the attempt was abandoned.";
            break;
        default:
            story = g.topped ? "You were seen for a moment on the very summit. Then the mist closed in, and you were "
                               "never seen again."
                             : "You were last seen as a black dot on the ridge, going strong for the top. Then the mist "
                               "closed in. No one knows how high you went.";
            break;
    }
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;

    row(y, "Highest point", feet(g.highest));
    row(y, "Days on the mountain", std::to_string(g.day + 1));
    row(y, "Oxygen", g.oxygen ? "Carried" : "None");
    y += 8;
    row(y, "Score", grouped(g.score()), true);
    text(m_newBest ? "A new best!" : "Best " + grouped(m_bestScore), MARGIN, y, SMALL, DARK, true);
    endButtons("A new expedition", A_TITLE, "");
}
