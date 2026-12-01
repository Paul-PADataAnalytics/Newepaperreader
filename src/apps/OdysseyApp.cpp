#include "OdysseyApp.h"

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Odyssey;

namespace {
enum Action { A_NEW = 1, A_MODE, A_TASK = A_MODE + 3 };  // A_MODE + power, A_TASK + task

const char* const kMode[3] = {"Least", "Low", "Full"};

std::string signedNum(int v) { return (v >= 0 ? "+" : "\xE2\x88\x92") + std::to_string(v < 0 ? -v : v); }

// Ground elapsed time: the tank blew at fifty-six hours out.
std::string get(int watch) { return std::to_string(56 + watch * 8) + " hours out"; }

const char* corridor(int error) {
    int e = error < 0 ? -error : error;
    return e == 0 ? "Dead centre of the corridor" : (e == 1 ? (error > 0 ? "A little steep, but inside" : "A little shallow, but inside")
                  : (error > 0 ? "Too steep: she would burn up" : "Too shallow: she would skip off"));
}
} // namespace

void OdysseyApp::io(GameArchive& a) {
    a(m_best);
    a(m_flights);
    a(m_home);
    a(m_active);
    a(m_newBest);
    a.ranged(m_mode, Odyssey::MINIMUM, Odyssey::FULL);
    m_g.io(a);
    a(m_log);
}

void OdysseyApp::forget() {
    m_g = Odyssey();
    m_active = false;
    m_mode = Odyssey::REDUCED;
    m_log.clear();
    m_best = m_flights = m_home = 0;
}

const GameShell::HelpPage* OdysseyApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Power and water",
         "Each watch is eight hours. Choose how much power to run: the least keeps the ship just alive but "
         "the cabin near freezing, which wears the crew down and lets them sleep very little; full power is "
         "warm, and cannot be afforded for long.\n"
         "Power also boils off cooling water. Run out of either and the ship dies. At the end 250 "
         "ampere-hours must be left to wake the command module."},
        {"The watch's work",
         "Then choose what the crew do. Sleep restores them. The lunar module's air scrubbers last two "
         "watches; after that the carbon dioxide climbs until someone builds the adaptor for the command "
         "module's square canisters.\n"
         "A course correction costs extra power and may fail if the crew are worn out or the ship is cold. "
         "In the first watch only, a long burn brings splashdown a whole watch nearer."},
        {"Coming home",
         "Escaping gas pushes the ship off course from time to time. At the end she must be inside the entry "
         "corridor: dead centre is best, a little steep or shallow will do.\n"
         "A tired crew may fumble the power-up checklist. Splashdown scores 100, plus the crew's fitness, the "
         "power and water in hand, and 50 for a dead-centre entry."},
    };
    count = 3;
    return pages;
}

void OdysseyApp::stand(int task) {
    Odyssey& g = m_g;
    if (!g.can(task)) return;
    int errorBefore = g.error, co2Before = g.co2;
    g.stand(m_mode, task, m_rng);
    m_log.clear();
    switch (task) {
        case Odyssey::SLEEP:
            m_log.push_back(m_mode == Odyssey::MINIMUM ? "The crew doze in a cabin a few degrees above freezing."
                                                       : "Two sleep while one watches the gauges.");
            break;
        case Odyssey::MAILBOX:
            m_log.push_back("Out of a flight-plan cover, a sock and grey tape comes an adaptor for the square canisters. "
                            "The carbon dioxide begins to fall.");
            break;
        case Odyssey::CORRECT:
            m_log.push_back(g.taskWorked ? "The burn is good. The Earth stays in the window to the last second."
                                         : "The burn is ragged, and leaves her no better placed.");
            break;
        default:
            m_log.push_back("The descent engine burns for four and a half minutes. Splashdown comes a watch sooner.");
            break;
    }
    if (g.drift) m_log.push_back("Something is venting. She is drifting " + std::string(g.drift > 0 ? "steeper." : "shallower."));
    else if (g.error != errorBefore && task != Odyssey::CORRECT) m_log.push_back("The trajectory has shifted.");
    if (!g.mailbox && g.co2 >= 6 && co2Before < 6) m_log.push_back("The carbon dioxide warning light is on.");
    if (g.end == Odyssey::NONE) {
        render();
        return;
    }
    m_flights++;
    if (g.end == Odyssey::SPLASHDOWN) m_home++;
    m_newBest = g.score() > m_best;
    if (m_newBest) m_best = g.score();
    m_active = false;
    show(END);
}

void OdysseyApp::onAction(int action) {
    if (action == A_NEW) {
        m_g.start(m_rng);
        m_active = true;
        m_newBest = false;
        m_mode = Odyssey::REDUCED;
        m_log.clear();
        m_log.push_back("\"Houston, we've had a problem.\" The command module is dying. The three of you move into Aquarius.");
        show(WATCH);
    } else if (action >= A_MODE && action < A_MODE + 3) {
        m_mode = action - A_MODE;
        render();
    } else if (action >= A_TASK && action < A_TASK + 4) {
        stand(action - A_TASK);
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void OdysseyApp::drawScreen() {
    if (m_screen >= PLAY) {
        if (m_g.end != Odyssey::NONE) drawEnd();
        else drawWatch();
        return;
    }
    TitleInfo t;
    t.icon = ICON_CAPSULE;
    t.intro = "13 April 1970, two hundred thousand miles from Earth. An oxygen tank has burst and the command module "
              "Odyssey is dead. The lunar module must keep three men alive for four days. It was built to keep two "
              "alive for two.";
    if (m_flights) {
        t.record = "Best " + std::to_string(m_best) + "  \xC2\xB7  home " + std::to_string(m_home) + " of " +
                   GameKit::plural(m_flights, "flight", "flights");
    }
    t.continueDetail = "Watch " + std::to_string(m_g.watch + 1) + " of " + std::to_string(m_g.watches) + "  \xC2\xB7  " +
                       grouped(m_g.power) + " Ah left";
    t.optionsLabel = m_active ? "New flight (abandons this one)" : "Aquarius";
    TitleOption o = {"Power up the lifeboat", "Ten watches to splashdown", A_NEW};
    t.options.push_back(o);
    drawTitle(t);
}

void OdysseyApp::drawWatch() {
    const Odyssey& g = m_g;
    int left = g.watches - g.watch;
    head("Watch " + std::to_string(g.watch + 1) + " of " + std::to_string(g.watches), "Rules");
    int y = HEADER_H + 12;
    text(get(g.watch), MARGIN, y, FONT_BODY, BLACK, true);
    textRight(GameKit::plural(left, "watch", "watches") + " to entry", W - MARGIN, y, FONT_BODY, DARK);
    y += lineHeight(FONT_BODY) + 10;

    meter(y, "Batteries", g.power * 100 / 1900, grouped(g.power) + " Ah");
    meter(y + 34, "Water", g.water * 100 / 190, std::to_string(g.water) + " lb");
    meter(y + 68, "Crew", g.crew, g.crew >= 70 ? "fit" : (g.crew >= 45 ? "tired" : (g.crew >= 25 ? "worn" : "spent")));
    meter(y + 102, "Bad air", g.co2 * 100 / 12, g.co2 < 4 ? "clean" : (g.co2 < 6 ? "rising" : (g.co2 < 9 ? "foul" : "deadly")));
    y += 140;
    text(corridor(g.error), MARGIN, y, SMALL, (g.error >= 2 || g.error <= -2) ? BLACK : INK, g.error >= 2 || g.error <= -2);
    y += lineHeight(SMALL) + 4;
    int need = left * Odyssey::amps(Odyssey::MINIMUM) + Odyssey::RESERVE;
    text("On least power the rest needs " + grouped(need) + " Ah and " + std::to_string(left * Odyssey::waterFor(Odyssey::MINIMUM)) + " lb.", MARGIN,
         y, SMALL, DARK);
    y += lineHeight(SMALL) + 10;

    const int controlsTop = H - 16 - 2 * 84 - 10 - 104;
    lines(y, m_log, controlsTop - 6);

    GameKit::sectionLabel(controlsTop, "Power this watch: " + std::to_string(Odyssey::amps(m_mode)) + " Ah, " +
                                           std::to_string(Odyssey::waterFor(m_mode)) + " lb of water");
    Rect seg(MARGIN, controlsTop + 34, W - 2 * MARGIN, 56);
    segmented(seg, {kMode[0], kMode[1], kMode[2]}, m_mode, SMALL);
    for (int i = 0; i < 3; i++) addButton(Rect(seg.x + i * seg.w / 3, seg.y - 6, seg.w / 3, seg.h + 12), A_MODE + i);

    const int buttonsTop = H - 16 - 2 * 84 - 10;
    int cw = (W - 2 * MARGIN - 12) / 2;
    Rect r1(MARGIN, buttonsTop, cw, 84), r2(MARGIN + cw + 12, buttonsTop, cw, 84);
    Rect r3(MARGIN, buttonsTop + 94, cw, 84), r4(MARGIN + cw + 12, buttonsTop + 94, cw, 84);
    int rest = Odyssey::crewFor(m_mode) + Odyssey::sleepFor(m_mode);
    option(r1, "Sleep", "Crew " + signedNum(rest), A_TASK + Odyssey::SLEEP, true);
    option(r2, "Build the adaptor", g.mailbox ? "Done: the air is clearing" : "Scrubs the bad air", A_TASK + Odyssey::MAILBOX, false,
           g.can(Odyssey::MAILBOX));
    option(r3, "Correct the course", g.error == 0 ? "No need: dead centre"
                                                  : std::to_string(g.correctChance(m_mode)) + " in 100; 40 Ah more",
           A_TASK + Odyssey::CORRECT, false, g.can(Odyssey::CORRECT));
    option(r4, "The long burn", g.can(Odyssey::FAST_RETURN) ? "Saves a watch; 150 Ah" : (g.burned ? "Made" : "Too late now"),
           A_TASK + Odyssey::FAST_RETURN, false, g.can(Odyssey::FAST_RETURN));
}

void OdysseyApp::drawEnd() {
    const Odyssey& g = m_g;
    bool home = g.end == Odyssey::SPLASHDOWN;
    head(home ? "Splashdown" : "Lost");
    int y = HEADER_H + 20;
    icon(ICON_CAPSULE, MARGIN, y, 90);
    const char* headline = home ? "A successful failure"
                         : g.end == Odyssey::DEAD_SHIP ? "The batteries are flat"
                         : g.end == Odyssey::DRY ? "The water is gone"
                         : g.end == Odyssey::SUFFOCATED ? "The air gave out"
                         : g.end == Odyssey::EXHAUSTED ? "The crew are spent"
                         : g.end == Odyssey::MISSED ? "Outside the corridor" : "A switch out of order";
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    const char* story;
    switch (g.end) {
        case Odyssey::SPLASHDOWN:
            story = "Three parachutes open over the Pacific. \"Odyssey, Houston. Welcome home.\" The lunar module that "
                    "carried you burns up somewhere over Fiji.";
            break;
        case Odyssey::DEAD_SHIP:
            story = g.watch >= g.watches ? "Aquarius has nothing left to give. The command module's panels stay dark, and it "
                                           "meets the atmosphere as a dead weight."
                                         : "The last battery falls off the line. The radios go quiet and the cabin begins to freeze.";
            break;
        case Odyssey::DRY:
            story = "With no water to carry the heat away, the guidance and radios fail one after another. Houston "
                    "calls for a long time.";
            break;
        case Odyssey::SUFFOCATED:
            story = "The carbon dioxide passed the point where a man can think. Nobody built the adaptor in time.";
            break;
        case Odyssey::EXHAUSTED:
            story = "Cold, thirst and four days without sleep have done what the explosion did not. Nobody aboard "
                    "can work the ship any longer.";
            break;
        case Odyssey::MISSED:
            story = g.error > 0 ? "She meets the air too steeply. The heat shield was not made for it."
                                : "She meets the air too shallowly, skips like a stone, and goes on round the Sun.";
            break;
        default:
            story = "The power-up checklist runs to pages, and tired hands threw one switch out of turn. The command "
                    "module never woke properly.";
            break;
    }
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;
    row(y, "Watches flown", std::to_string(g.watch) + " of " + std::to_string(g.watches));
    row(y, "Batteries", grouped(g.power > 0 ? g.power : 0) + " Ah");
    row(y, "Water", std::to_string(g.water > 0 ? g.water : 0) + " lb");
    row(y, "Crew", std::to_string(g.crew > 0 ? g.crew : 0) + " in 100");
    y += 8;
    row(y, "Score", std::to_string(g.score()), true);
    text(m_newBest ? "A new best!" : "Best " + std::to_string(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Fly it again", A_NEW);
}
