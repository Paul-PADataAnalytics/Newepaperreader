#include "BalloonApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Balloon;

namespace {
enum Action { A_NEW = 1, A_HOLD, A_DROP_ONE, A_DROP_TWO, A_VALVE };

const char* const kItem[Balloon::ITEMS] = {"pamphlets", "provisions", "oars", "anchors", "brandy", "greatcoats",
                                           "trousers"};
const char* const kItemGone[Balloon::ITEMS] = {
    "The bundle of pamphlets flutters down to the sea like a flock of gulls.",
    "Biscuits, apples and the cold fowl: all over the side.",
    "The silk-covered oars and the rudder go spinning down.",
    "The anchors and their cords splash into the Channel.",
    "Dr Jeffries drinks a parting toast and drops the bottle.",
    "You strip off your greatcoats and fling them out.",
    "Your trousers follow the coats. It is January.",
};

std::string clockTime(int turn) {
    int minutes = 13 * 60 + turn * 10;  // they rose at one o'clock
    int h = (minutes / 60) % 12;
    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d pm", h == 0 ? 12 : h, minutes % 60);
    return buf;
}

std::string miles(int halfMiles) {
    std::string s = std::to_string(halfMiles / 2);
    if (halfMiles % 2) s = halfMiles / 2 ? s + "\xC2\xBD" : "\xC2\xBD";
    return s;
}

// The envelope, its netting and the car.
void balloon(int cx, int cy, int r, bool dark) {
    line(cx - r * 7 / 10, cy + r / 2, cx - r / 3, cy + r * 3 / 2, 2, BLACK);
    line(cx + r * 7 / 10, cy + r / 2, cx + r / 3, cy + r * 3 / 2, 2, BLACK);
    fillCircle(cx, cy, r, BLACK);
    if (!dark) fillCircle(cx, cy, r - 3, WHITE);
    fillRect(cx - r / 3 - 1, cy + r * 3 / 2, r * 2 / 3 + 2, r / 2, BLACK);
}
} // namespace

void BalloonApp::io(GameArchive& a) {
    a(m_best);
    a(m_flights);
    a(m_crossings);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
    a(m_log);
    a.ranged(m_trailN, 0, TRAIL);
    for (int i = 0; i < TRAIL; i++) a.ranged(m_trail[i], 0, 8 * Balloon::COAST + 7);
}

void BalloonApp::forget() {
    m_g = Balloon();
    m_active = false;
    m_log.clear();
    m_trailN = 0;
    m_best = m_flights = m_crossings = 0;
}

const GameShell::HelpPage* BalloonApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The crossing",
         "Each turn is ten minutes. The chart shows the wind in each band of air, in miles an hour towards "
         "France; it shifts a little every turn.\n"
         "Reach the French coast, twenty-one miles off, before the balloon comes down in the sea."},
        {"Height",
         "The balloon leaks, faster the higher she flies and faster as the afternoon goes on, so she keeps "
         "sinking.\n"
         "Throw something out to rise a band; open the valve to come down one. The lowest band skims the "
         "waves: sink from there and you are in the water."},
        {"Ballast and score",
         "When the sand is gone your belongings go overboard instead, down to your trousers.\n"
         "Landing in France scores 100, plus 20 for each belonging kept, 10 for each sandbag, and a bonus "
         "for a fast passage. A flight that ends in the sea scores the miles it made."},
    };
    count = 3;
    return pages;
}

void BalloonApp::newFlight() {
    m_g.start(m_rng);
    m_active = true;
    m_newBest = false;
    m_log.clear();
    m_log.push_back("The ropes are cast off and the cliffs of Dover fall away beneath the car.");
    m_trailN = 0;
    m_trail[m_trailN++] = m_g.dist * 8 + m_g.alt;
    show(FLIGHT);
}

void BalloonApp::step(int action) {
    if (!m_g.can(action)) return;
    m_g.step(action, m_rng);
    m_log.clear();
    int bags = (m_g.thrown[0] == Balloon::SANDBAG ? 1 : 0) + (m_g.thrown[1] == Balloon::SANDBAG ? 1 : 0);
    if (bags) m_log.push_back(bags == 2 ? "Two sandbags go over the side." : "A sandbag goes over the side.");
    for (int i = 0; i < 2; i++)
        if (m_g.thrown[i] >= 0 && m_g.thrown[i] < Balloon::ITEMS) m_log.push_back(kItemGone[m_g.thrown[i]]);
    if (action == Balloon::VALVE) m_log.push_back("You open the valve. Gas hisses out and she settles.");
    if (m_g.drift == -1) m_log.push_back("The balloon is losing gas: she sinks a band.");
    else if (m_g.drift <= -2) m_log.push_back("A cold downdraught! She drops two bands.");
    else if (m_g.drift > 0) m_log.push_back("The sun warms the gas and she rises a band.");
    if (m_g.outcome == Balloon::FLYING) {
        if (m_g.made > 0)
            m_log.push_back("The wind carries you " +
                            (m_g.made == 1 ? std::string("half a mile") : (m_g.made == 2 ? std::string("a mile") : miles(m_g.made) + " miles")) +
                            " towards France.");
        else if (m_g.made == 0) m_log.push_back("A dead calm. The balloon hangs where she is.");
        else m_log.push_back("The wind is setting you back towards England!");
        if (m_g.alt == 1) m_log.push_back("The car is skimming the wave-tops!");
    }
    if (m_trailN < TRAIL) m_trail[m_trailN++] = (m_g.dist > Balloon::COAST ? Balloon::COAST : m_g.dist) * 8 + m_g.alt;

    if (m_g.outcome == Balloon::FLYING) {
        render();
        return;
    }
    m_flights++;
    if (m_g.outcome == Balloon::LANDED) m_crossings++;
    m_newBest = m_g.score() > m_best;
    if (m_newBest) m_best = m_g.score();
    m_active = false;
    show(END);
}

void BalloonApp::onAction(int action) {
    switch (action) {
        case A_NEW: newFlight(); break;
        case A_HOLD: step(Balloon::HOLD); break;
        case A_DROP_ONE: step(Balloon::DROP_ONE); break;
        case A_DROP_TWO: step(Balloon::DROP_TWO); break;
        case A_VALVE: step(Balloon::VALVE); break;
        default: break;
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void BalloonApp::drawScreen() {
    if (m_screen == FLIGHT) {
        drawFlight();
    } else if (m_screen == END) {
        drawEnd();
    } else {
        TitleInfo t;
        t.icon = ICON_BALLOON;
        t.intro = "Dover, 7 January 1785. With Dr Jeffries you mean to be the first to cross the Channel by air. "
                  "The balloon leaks from the moment she rises, and France is twenty-one miles away.";
        if (m_flights) {
            t.record = "Best " + std::to_string(m_best) + " points  \xC2\xB7  " + std::to_string(m_crossings) + " of " +
                       GameKit::plural(m_flights, "flight", "flights") + " reached France";
        }
        t.continueDetail = clockTime(m_g.turn) + "  \xC2\xB7  " + miles(m_g.dist) + " of 21 miles";
        t.optionsLabel = m_active ? "New flight (abandons this one)" : "The balloon is filled";
        TitleOption o = {"Cast off", "One o'clock, a light air from the north-west", A_NEW};
        t.options.push_back(o);
        drawTitle(t);
    }
}

void BalloonApp::drawChart(int top, int bottom) {
    const int gutter = 124;                 // wind figures down the left
    const int x0 = MARGIN + gutter, x1 = W - MARGIN;
    const int seaH = 30;
    const int rowH = (bottom - top - seaH) / (Balloon::BANDS - 1);
    const int skyBottom = top + rowH * (Balloon::BANDS - 1);
    const int startX = x0 + 18, span = x1 - 24 - startX;

    for (int b = Balloon::BANDS - 1; b >= 1; b--) {
        int y = top + (Balloon::BANDS - 1 - b) * rowH;
        bool here = b == m_g.alt;
        if (here) fillRect(MARGIN, y + 1, W - 2 * MARGIN, rowH - 1, PALE);
        fillRect(MARGIN, y, W - 2 * MARGIN, 1, LIGHT);
        int w = m_g.wind[b];
        std::string label = w == 0 ? "calm" : std::to_string((w < 0 ? -w : w) * 3) + " mph";
        text(label, MARGIN + 32, y + (rowH - lineHeight(SMALL)) / 2, SMALL, here ? BLACK : INK, here);
        // An arrow for the way the wind sets.
        int ay = y + rowH / 2;
        if (w > 0) {
            line(MARGIN + 4, ay, MARGIN + 18, ay, 3, BLACK);
            GameKit::fillTriangle(MARGIN + 16, ay - 7, MARGIN + 16, ay + 7, MARGIN + 26, ay, BLACK);
        } else if (w < 0) {
            line(MARGIN + 12, ay, MARGIN + 26, ay, 3, BLACK);
            GameKit::fillTriangle(MARGIN + 14, ay - 7, MARGIN + 14, ay + 7, MARGIN + 4, ay, BLACK);
        }
    }
    // The sea, with the cliffs of Dover on the left and the French shore on the right.
    const int seaX = x0 - 8, seaBottom = skyBottom + seaH;
    fillRect(seaX, skyBottom, x1 - seaX, seaH, LIGHT);
    fillRect(seaX, skyBottom, x1 - seaX, 2, DARK);
    fillRect(seaX, skyBottom - 14, 16, seaH + 14, WHITE);
    line(seaX, skyBottom - 14, seaX + 16, skyBottom - 14, 3, BLACK);
    line(seaX + 16, skyBottom - 14, seaX + 16, seaBottom, 3, BLACK);
    fillRect(x1 - 18, skyBottom - 5, 18, seaH + 5, WHITE);
    line(x1 - 18, seaBottom, x1 - 18, skyBottom - 5, 3, BLACK);
    line(x1 - 18, skyBottom - 5, x1, skyBottom - 5, 3, BLACK);
    fillRect(seaX, seaBottom - 1, x1 - seaX, 2, BLACK);
    text("Dover", seaX, seaBottom + 6, SMALL, DARK);
    textRight("France", x1, seaBottom + 6, SMALL, DARK);
    textCentered("21 miles", (seaX + x1) / 2, seaBottom + 6, SMALL, MID);

    // The track so far and the balloon.
    int px = 0, py = 0;
    for (int i = 0; i < m_trailN; i++) {
        int d = m_trail[i] / 8, a = m_trail[i] % 8;
        int x = startX + d * span / Balloon::COAST;
        int y = a <= 0 ? skyBottom + 12 : top + (Balloon::BANDS - 1 - a) * rowH + rowH / 2;
        if (i > 0) line(px, py, x, y, 2, DARK);
        if (i + 1 < m_trailN) fillCircle(x, y, 4, DARK);
        px = x;
        py = y;
    }
    if (m_trailN) balloon(px, py - 6, 13, m_g.outcome == Balloon::DITCHED);
}

void BalloonApp::drawFlight() {
    head("Dover to Calais", "Rules");
    int y = HEADER_H + 12;
    text(clockTime(m_g.turn), MARGIN, y, FONT_BODY, BLACK, true);
    textRight(miles(m_g.dist) + " of 21 miles", W - MARGIN, y, FONT_BODY, BLACK, true);
    y += lineHeight(FONT_BODY) + 6;
    int p = m_g.sinkChance();
    const char* gas = p < 35 ? "The gas is holding well" : (p < 50 ? "She is leaking gas" : (p < 68 ? "She is leaking fast"
                                                                                                  : "The gas is pouring out"));
    text(gas, MARGIN, y, SMALL, DARK);
    textRight(GameKit::plural(m_g.sand, "sandbag", "sandbags") + ", " + std::to_string(m_g.items) + " belongings",
              W - MARGIN, y, SMALL, DARK);
    y += lineHeight(SMALL) + 10;

    const int chartBottom = y + 5 * 54 + 30;
    drawChart(y, chartBottom);
    y = chartBottom + 44;

    const int buttonsTop = H - 16 - 2 * 84 - 10;
    lines(y, m_log, buttonsTop - 8);

    int cw = (W - 2 * MARGIN - 12) / 2;
    Rect one(MARGIN, buttonsTop, cw, 84), two(MARGIN + cw + 12, buttonsTop, cw, 84);
    Rect hold(MARGIN, buttonsTop + 94, cw, 84), valve(MARGIN + cw + 12, buttonsTop + 94, cw, 84);
    std::string what = m_g.sand > 0 ? "Drop a sandbag" : (m_g.items > 0 ? std::string("Throw the ") + kItem[Balloon::ITEMS - m_g.items]
                                                                      : "Nothing left");
    bool top = m_g.alt >= Balloon::BANDS - 1;
    option(one, what, top ? "She will go no higher" : "Rise one band", A_DROP_ONE, false, m_g.can(Balloon::DROP_ONE));
    option(two, m_g.sand >= 2 ? "Drop two" : "Throw two things", m_g.alt >= Balloon::BANDS - 2 ? "No room above" : "Rise two bands",
           A_DROP_TWO, false, m_g.can(Balloon::DROP_TWO));
    option(hold, "Hold on", "Ride this wind", A_HOLD, true);
    option(valve, "Open the valve", m_g.alt == 2 ? "Down to the wave-tops" : (m_g.alt < 2 ? "Too low already" : "Sink one band"),
           A_VALVE, false, m_g.can(Balloon::VALVE));
}

void BalloonApp::drawEnd() {
    bool landed = m_g.outcome == Balloon::LANDED;
    head(landed ? "France!" : "In the Channel");
    int y = HEADER_H + 20;
    icon(ICON_BALLOON, MARGIN, y, 90);
    textWrapped(landed ? "Across the Channel by air" : "Down in the sea", MARGIN + 108, y + 8, W - 2 * MARGIN - 108,
                FONT_TITLE, BLACK, 2, 4);
    y += 108;
    std::string story;
    if (landed) {
        story = m_g.items == 0 ? "You come down among the trees of the forest of Guines in your underclothes, having thrown out "
                                 "everything else, and are carried to Calais in triumph."
              : m_g.items <= 3 ? "The car brushes the treetops of the forest of Guines and settles. You have crossed the sea "
                                 "by air, and kept a little of your dignity."
                               : "The balloon settles gently in a field beyond Calais. The first crossing of the Channel by "
                                 "air, with your baggage to prove it.";
    } else {
        story = m_g.dist < 6 ? "The car strikes the water within sight of Dover. A pilot boat hauls you out, wet and "
                               "laughing, to try another day."
                             : "The car strikes the water " + miles(Balloon::COAST - m_g.dist) +
                                   " miles short of France. A fishing lugger hauls you from the wreck of silk and cordage.";
    }
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;

    row(y, "Distance made", miles(m_g.dist > Balloon::COAST ? Balloon::COAST : m_g.dist) + " of 21 miles");
    row(y, "Time aloft", std::to_string(m_g.turn / 6) + " h " + std::to_string((m_g.turn % 6) * 10) + " min");
    row(y, "Sandbags left", std::to_string(m_g.sand));
    row(y, "Belongings kept", std::to_string(m_g.items) + " of " + std::to_string((int)Balloon::ITEMS));
    y += 8;
    row(y, "Score", std::to_string(m_g.score()), true);
    text(m_newBest ? "A new best!" : "Best " + std::to_string(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Fly again", A_NEW);
}
