#include "EagleApp.h"
#include <cmath>

using namespace UI;
using GameKit::SMALL;
using GameKit::grouped;
using Games::Lander;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + Lander::LEVELS, A_BURN };

const char* const kLevel[Lander::LEVELS] = {"The simulator", "The flight plan", "As it was flown"};
const char* const kLevelDetail[Lander::LEVELS] = {"Fuel to spare while you learn", "A fair margin",
                                                  "Seconds of fuel to spare"};
const char* const kBurn[Lander::THROTTLES] = {"Engine off", "Burn 20%", "Burn 40%", "Burn 60%", "Burn 80%", "Full burn"};

std::string ft(float v) { return grouped((int)(v + 0.5f)) + " ft"; }

std::string rate(float v) {
    int n = (int)(std::fabs(v) + 0.5f);
    if (n == 0) return "hovering";
    return std::to_string(n) + (v > 0 ? " ft/s down" : " ft/s up");
}

// The lander as seen from the side, feet at (cx, y).
void lander(int cx, int y) {
    fillRect(cx - 9, y - 30, 18, 12, BLACK);
    fillRect(cx - 14, y - 18, 28, 8, BLACK);
    line(cx - 12, y - 12, cx - 20, y - 1, 3, BLACK);
    line(cx + 12, y - 12, cx + 20, y - 1, 3, BLACK);
    fillRect(cx - 25, y - 2, 10, 3, BLACK);
    fillRect(cx + 15, y - 2, 10, 3, BLACK);
}
} // namespace

void EagleApp::io(GameArchive& a) {
    a(m_best);
    a(m_flown);
    a(m_landed);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
    a(m_radio);
}

void EagleApp::forget() {
    m_g = Lander();
    m_active = false;
    m_radio.clear();
    for (int i = 0; i < Lander::LEVELS; i++) m_best[i] = m_flown[i] = m_landed[i] = 0;
}

const GameShell::HelpPage* EagleApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"The descent",
         "The lander starts 7,500 feet up, falling at 125 feet a second, and the Moon pulls her down a little "
         "over five feet a second faster every second.\n"
         "Each turn choose how hard to burn the engine. Each button shows the height and speed that burn "
         "would leave you with. Turns are ten seconds long high up, five below 1,500 feet and two below 250."},
        {"Fuel",
         "A harder burn uses more fuel; at about 40% the engine just holds her speed steady. Falling fast "
         "and braking late and hard uses least, but leaves no room for a mistake.\n"
         "When the tanks are dry the engine stops and she falls."},
        {"Touchdown",
         "Touch down at 12 feet a second or less to land safely; 5 or less is a perfect landing. Up to 25 "
         "the crew live but the lander is wrecked.\n"
         "A safe landing scores 100 plus the fuel left, with 50 more for a perfect one."},
    };
    count = 3;
    return pages;
}

void EagleApp::begin(int level) {
    m_g.start(level);
    m_active = true;
    m_newBest = false;
    m_radio = "\"Eagle, Houston. You are go for powered descent.\"";
    show(DESCENT);
}

void EagleApp::burn(int throttle) {
    if (m_g.state != Lander::FLYING) return;
    float before = m_g.fuel, altBefore = m_g.alt;
    m_g.burn(throttle);
    float full = Lander::startFuel(m_g.level);
    if (m_g.state == Lander::FLYING) {
        // The talk on the loop, as it went on the day.
        if (m_g.fuel <= 0.0f && before > 0.0f) m_radio = "The engine dies. The tanks are dry.";
        else if (m_g.fuel < full * 0.12f && before >= full * 0.12f) m_radio = "\"Thirty seconds.\"";
        else if (m_g.fuel < full * 0.25f && before >= full * 0.25f) m_radio = "\"Sixty seconds.\" The fuel is running low.";
        else if (m_g.alt < 250.0f && altBefore >= 250.0f) m_radio = "\"Picking up some dust.\"";
        else if (m_g.alt < 1500.0f && altBefore >= 1500.0f) m_radio = "\"Eagle, you're looking great. You're go for landing.\"";
        else if (m_g.burns == 2) m_radio = "\"Program alarm. It's a 1202.\" \"We're go on that alarm.\"";
        else if (m_g.vel < -1.0f) m_radio = "She is climbing: that fuel is being wasted.";
        else m_radio.clear();
        render();
        return;
    }
    int lvl = m_g.level;
    m_flown[lvl]++;
    if (m_g.state == Lander::LANDED) m_landed[lvl]++;
    m_newBest = m_g.score() > m_best[lvl];
    if (m_newBest) m_best[lvl] = m_g.score();
    m_active = false;
    show(END);
}

void EagleApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + Lander::LEVELS) begin(action - A_LEVEL);
    else if (action == A_AGAIN) begin(m_g.level);
    else if (action >= A_BURN && action < A_BURN + Lander::THROTTLES) burn(action - A_BURN);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void EagleApp::drawScreen() {
    if (m_screen == DESCENT) {
        drawDescent();
    } else if (m_screen == END) {
        drawEnd();
    } else {
        TitleInfo t;
        t.icon = ICON_LANDER;
        t.intro = "20 July 1969. The lunar module Eagle is 7,500 feet above the Sea of Tranquility and falling. "
                  "Bring her down gently before the descent engine runs dry.";
        t.continueDetail = std::string(kLevel[m_g.level]) + "  \xC2\xB7  " + ft(m_g.alt);
        t.optionsLabel = m_active ? "New descent (abandons this one)" : "Choose the fuel load";
        for (int i = 0; i < Lander::LEVELS; i++) {
            TitleOption o;
            o.title = kLevel[i];
            o.detail = kLevelDetail[i];
            if (m_flown[i]) {
                o.detail = "Landed " + std::to_string(m_landed[i]) + " of " + std::to_string(m_flown[i]);
                if (m_best[i]) o.detail += "  \xC2\xB7  best " + std::to_string(m_best[i]);
            }
            o.action = A_LEVEL + i;
            t.options.push_back(o);
        }
        drawTitle(t);
    }
}

void EagleApp::drawDescent() {
    const Lander& g = m_g;
    head("Powered descent", "Rules");

    // Height gauge on the left: a square-root scale, so that the last few
    // hundred feet are not squeezed into nothing.
    const int top = HEADER_H + 26, bottom = 608, gx = MARGIN + 84;
    const float maxAlt = 8000.0f;
    struct Scale {
        static int y(float alt, int top, int bottom, float maxAlt) {
            if (alt < 0) alt = 0;
            if (alt > maxAlt) alt = maxAlt;
            return bottom - (int)((bottom - top) * std::sqrt(alt / maxAlt) + 0.5f);
        }
    };
    fillRect(gx, top, 3, bottom - top, BLACK);
    static const int kTicks[] = {0, 250, 1000, 2000, 4000, 6000, 8000};
    for (size_t i = 0; i < sizeof(kTicks) / sizeof(kTicks[0]); i++) {
        int y = Scale::y((float)kTicks[i], top, bottom, maxAlt);
        fillRect(gx - 8, y - 1, 10, 2, BLACK);
        if (kTicks[i]) textRight(grouped(kTicks[i]), gx - 14, y - lineHeight(FONT_SMALL) / 2, FONT_SMALL, DARK);
    }
    fillRect(MARGIN, bottom, 150, 14, LIGHT);
    fillRect(MARGIN, bottom, 150, 2, BLACK);
    lander(gx + 44, Scale::y(g.alt, top, bottom, maxAlt));

    // Readouts on the right.
    const int rx = 216;
    int y = top - 6;
    struct Readout {
        static void draw(int x, int& y, const char* label, const std::string& value) {
            text(label, x, y, SMALL, DARK);
            text(value, x, y + lineHeight(SMALL), FONT_TITLE, BLACK, true);
            y += lineHeight(SMALL) + lineHeight(FONT_TITLE) + 14;
        }
    };
    Readout::draw(rx, y, "Height", ft(g.alt));
    Readout::draw(rx, y, "Speed", rate(g.vel));
    float full = Lander::startFuel(g.level);
    text("Fuel", rx, y, SMALL, DARK);
    text(std::to_string((int)(g.fuel + 0.5f)), rx, y + lineHeight(SMALL), FONT_TITLE, BLACK, true);
    progressBar(rx + 90, y + lineHeight(SMALL) + 16, W - MARGIN - rx - 90, 10, g.fuel / full);
    y += lineHeight(SMALL) + lineHeight(FONT_TITLE) + 14;
    int secs = (int)(g.time + 0.5f);
    Readout::draw(rx, y, "Time", GameKit::clockText(secs));
    if (!m_radio.empty()) textWrapped(m_radio, rx, y + 2, W - MARGIN - rx, SMALL, INK, 4, 4);

    // One button for each burn, saying where it leads.
    const int bh = 80, gap = 8;
    int by = H - 16 - 3 * bh - 2 * gap;
    GameKit::sectionLabel(by - 34, "The next " + std::to_string((int)g.stepSeconds()) + " seconds");
    int cw = (W - 2 * MARGIN - 12) / 2;
    for (int t = 0; t < Lander::THROTTLES; t++) {
        Rect r(MARGIN + (t % 2) * (cw + 12), by + (t / 2) * (bh + gap), cw, bh);
        bool dry = g.fuel <= 0.0f;
        Lander n = g.after(t);
        std::string detail;
        if (n.state == Lander::FLYING) detail = ft(n.alt) + ", " + (n.vel >= 0 ? std::to_string((int)(n.vel + 0.5f)) + " down"
                                                                             : std::to_string((int)(-n.vel + 0.5f)) + " up");
        else if (n.state == Lander::LANDED) detail = "Touchdown at " + std::to_string((int)(n.impact + 0.5f)) + " ft/s";
        else detail = "Hits at " + std::to_string((int)(n.impact + 0.5f)) + " ft/s";
        if (t > 0 && !dry && n.fuel <= 0.0f && n.state == Lander::FLYING) detail += ", dry";
        option(r, kBurn[t], detail, A_BURN + t, n.state == Lander::LANDED, t == 0 || !dry);
    }
}

void EagleApp::drawEnd() {
    const Lander& g = m_g;
    bool safe = g.state == Lander::LANDED;
    head(safe ? "Tranquility Base" : (g.state == Lander::HARD ? "A hard landing" : "Lost"));
    int y = HEADER_H + 20;
    icon(ICON_LANDER, MARGIN, y, 90);
    textWrapped(g.perfect() ? "The Eagle has landed" : (safe ? "Contact light" : (g.state == Lander::HARD ? "Down, but broken"
                                                                                                      : "A new crater")),
                MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    int speed = (int)(g.impact + 0.5f);
    std::string story;
    if (g.perfect()) {
        story = "\"Houston, Tranquility Base here. The Eagle has landed.\" \"Roger, Tranquility. You got a bunch of "
                "guys about to turn blue. We're breathing again.\"";
    } else if (safe) {
        story = "The footpads thump into the dust at " + std::to_string(speed) + " feet a second and she rocks, and "
                "settles. \"Engine stop.\" Outside the window lies the Moon.";
    } else if (g.state == Lander::HARD) {
        story = "She comes down at " + std::to_string(speed) + " feet a second and a landing leg folds under her. "
                "The crew are alive, but the ascent stage will never lift off.";
    } else {
        story = "Eagle strikes the surface at " + std::to_string(speed) + " feet a second. In Houston the "
                "telemetry stops, and no one in the room speaks.";
    }
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;

    row(y, "Fuel load", kLevel[g.level]);
    row(y, "Touchdown speed", std::to_string(speed) + " ft/s");
    row(y, "Fuel left", std::to_string((int)(g.fuel + 0.5f)));
    row(y, "Time of descent", GameKit::clockText((int)(g.time + 0.5f)));
    y += 8;
    row(y, "Score", std::to_string(g.score()), true);
    text(m_newBest ? "A new best!" : "Best " + std::to_string(m_best[g.level]), MARGIN, y, SMALL, DARK, true);
    endButtons("Fly it again", A_AGAIN);
}
