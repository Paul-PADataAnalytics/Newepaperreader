#include "LabyrinthApp.h"
#include <cmath>

using namespace UI;
using GameKit::SMALL;
using Games::Labyrinth;

namespace {
enum Action { A_LEVEL = 1, A_AGAIN = A_LEVEL + Labyrinth::LEVELS, A_WALK, A_HURL };

const char* const kLevel[Labyrinth::LEVELS] = {"Youth of Athens", "Hero", "Legend"};
const char* const kLevelDetail[Labyrinth::LEVELS] = {"1 pit, 1 flock of bats, 5 spears", "2 pits, 2 flocks of bats, 3 spears",
                                                    "3 pits, 2 spears, and the beast prowls"};

constexpr int kCx = W / 2;
constexpr int kCy = HEADER_H + 292;
constexpr int kNode = 26;
constexpr int kToolH = 64;
constexpr int kToolY = H - 16 - kToolH;

// The twenty chambers on three rings, so that no passage crosses another.
void roomXY(int r, int& x, int& y) {
    const float kPi = 3.14159265f;
    float radius, deg;
    if (r < 5) {
        radius = 226.0f;
        deg = -90.0f + 72.0f * r;
    } else if (r < 15) {
        radius = 150.0f;
        deg = -90.0f + 36.0f * (r - 5);
    } else {
        radius = 70.0f;
        deg = -54.0f + 72.0f * (r - 15);
    }
    x = kCx + (int)std::lround(radius * std::cos(deg * kPi / 180.0f));
    y = kCy + (int)std::lround(radius * std::sin(deg * kPi / 180.0f));
}

std::string senses(int w) {
    std::string s;
    if (w & Labyrinth::SMELL) s += "S";
    if (w & Labyrinth::DRAUGHT) s += "D";
    if (w & Labyrinth::WINGS) s += "W";
    return s;
}
} // namespace

void LabyrinthApp::io(GameArchive& a) {
    a(m_played);
    a(m_won);
    a(m_best);
    a(m_active);
    a(m_hurl);
    a(m_newBest);
    m_g.io(a);
    a(m_noted);
}

void LabyrinthApp::forget() {
    m_g = Labyrinth();
    m_active = m_hurl = false;
    for (int i = 0; i < Labyrinth::ROOMS; i++) m_noted[i] = 0;
    for (int i = 0; i < Labyrinth::LEVELS; i++) m_played[i] = m_won[i] = m_best[i] = 0;
}

const GameShell::HelpPage* LabyrinthApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"In the dark",
         "The Labyrinth has twenty chambers, each with three passages. You stand in the black one; tap a "
         "chamber joined to it to walk there.\n"
         "You cannot see into the next chamber, but you can sense it. Each chamber you have stood in keeps "
         "the letters of what you sensed there; a dark ring with no letter means its neighbours were all safe."},
        {"What the letters mean",
         "S: the smell of the Minotaur, in a chamber next door. Walk in on it and you die.\n"
         "D: a draught from a pit next door. Step into a pit and you are lost.\n"
         "W: the wings of bats next door. They will carry you to some other chamber, and then roost "
         "somewhere new."},
        {"The spear",
         "When you know where the beast lies, choose Hurl a spear and tap its chamber. A hit ends the hunt.\n"
         "A miss costs the spear and may wake the beast: it will probably move one chamber, perhaps into "
         "yours. With no spears left you are helpless.\n"
         "On the hardest level the Minotaur moves on its own every few steps."},
    };
    count = 3;
    return pages;
}

void LabyrinthApp::begin(int level) {
    m_g.start(level, m_rng);
    for (int i = 0; i < Labyrinth::ROOMS; i++) m_noted[i] = 0;
    m_noted[m_g.room] = (uint8_t)m_g.warnings(m_g.room);
    m_active = true;
    m_hurl = false;
    m_newBest = false;
    show(MAZE);
}

void LabyrinthApp::after() {
    m_hurl = false;
    if (m_g.state == Labyrinth::PLAYING) {
        m_noted[m_g.room] = (uint8_t)m_g.warnings(m_g.room);
        render();
        return;
    }
    int lvl = m_g.level;
    m_played[lvl]++;
    m_newBest = false;
    if (m_g.state == Labyrinth::WON) {
        m_won[lvl]++;
        m_newBest = m_best[lvl] == 0 || m_g.moves < m_best[lvl];
        if (m_newBest) m_best[lvl] = m_g.moves;
    }
    m_active = false;
    show(END);
}

bool LabyrinthApp::onTap(int x, int y) {
    if (m_screen != MAZE || m_g.state != Labyrinth::PLAYING) return false;
    for (int k = 0; k < 3; k++) {
        int r = Labyrinth::exitOf(m_g.room, k), rx, ry;
        roomXY(r, rx, ry);
        int dx = x - rx, dy = y - ry;
        if (dx * dx + dy * dy > (kNode + 12) * (kNode + 12)) continue;
        if (m_hurl) m_g.hurl(r, m_rng);
        else m_g.move(r, m_rng);
        after();
        return true;
    }
    return false;
}

void LabyrinthApp::onAction(int action) {
    if (action >= A_LEVEL && action < A_LEVEL + Labyrinth::LEVELS) {
        begin(action - A_LEVEL);
    } else if (action == A_AGAIN) {
        begin(m_g.level);
    } else if (action == A_WALK || action == A_HURL) {
        bool hurl = action == A_HURL;
        if (hurl != m_hurl) {
            m_hurl = hurl;
            render();
        }
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void LabyrinthApp::drawScreen() {
    if (m_screen == MAZE) {
        drawPlay();
    } else if (m_screen == END) {
        drawEnd();
    } else {
        TitleInfo t;
        t.icon = ICON_LABYRINTH;
        t.intro = "Knossos, in the age of heroes. Somewhere in the dark under the palace sleeps the Minotaur. You have "
                  "a handful of spears, and your nose and ears to find it by.";
        t.continueDetail = std::string(kLevel[m_g.level]) + "  \xC2\xB7  " + GameKit::plural(m_g.spears, "spear", "spears") +
                           "  \xC2\xB7  " + GameKit::plural(m_g.moves, "move", "moves");
        t.optionsLabel = m_active ? "New hunt (abandons this one)" : "Who goes down?";
        for (int i = 0; i < Labyrinth::LEVELS; i++) {
            TitleOption o;
            o.title = kLevel[i];
            o.detail = kLevelDetail[i];
            if (m_played[i]) {
                o.detail = "Slain " + std::to_string(m_won[i]) + " of " + std::to_string(m_played[i]);
                if (m_best[i]) o.detail += "  \xC2\xB7  best " + GameKit::plural(m_best[i], "move", "moves");
            }
            o.action = A_LEVEL + i;
            t.options.push_back(o);
        }
        drawTitle(t);
    }
}

void LabyrinthApp::drawMaze(bool reveal) {
    const Labyrinth& g = m_g;
    // Passages: all of them faintly, the three from where you stand boldly.
    for (int r = 0; r < Labyrinth::ROOMS; r++) {
        int x0, y0;
        roomXY(r, x0, y0);
        for (int k = 0; k < 3; k++) {
            int n = Labyrinth::exitOf(r, k);
            if (n < r) continue;
            int x1, y1;
            roomXY(n, x1, y1);
            bool here = !reveal && (r == g.room || n == g.room);
            bool known = g.seen[r] || g.seen[n];
            line(x0, y0, x1, y1, here ? 5 : (known ? 3 : 2), here ? BLACK : (known ? DARK : LIGHT));
        }
    }
    for (int r = 0; r < Labyrinth::ROOMS; r++) {
        int x, y;
        roomXY(r, x, y);
        bool here = r == g.room;
        bool next = !reveal && Labyrinth::adjacent(g.room, r);
        std::string label = g.seen[r] ? senses(m_noted[r]) : "";
        bool dark = here;
        if (reveal) {
            if (r == g.beast) { label = "M"; dark = true; }
            else if (g.hasPit(r)) { label = "pit"; dark = true; }
            else if (g.hasBats(r)) { label = "bats"; dark = false; }
            else dark = false;
        }
        if (next) {
            fillCircle(x, y, kNode + 8, BLACK);
            fillCircle(x, y, kNode + 5, WHITE);
        }
        fillCircle(x, y, kNode, dark || g.seen[r] || next ? BLACK : MID);
        if (!dark) fillCircle(x, y, kNode - (g.seen[r] || next ? 3 : 2), WHITE);
        if (reveal && here && !dark) {
            // Where the hunter ended: a ring inside the chamber.
            fillCircle(x, y, kNode - 7, BLACK);
            fillCircle(x, y, kNode - 10, WHITE);
        }
        if (!label.empty()) {
            float size = label.size() > 3 ? 18.0f : (label.size() == 3 ? 20.0f : 24.0f);
            textCentered(label, x, y - lineHeight(size) / 2, size, dark ? WHITE : BLACK, true);
        }
    }
}

void LabyrinthApp::drawPlay() {
    const Labyrinth& g = m_g;
    head("The Labyrinth", "Rules");
    int y = HEADER_H + 10;
    text(GameKit::plural(g.spears, "spear", "spears"), MARGIN, y, FONT_BODY, BLACK, true);
    textRight(GameKit::plural(g.moves, "move", "moves"), W - MARGIN, y, FONT_BODY, DARK);
    drawMaze(false);

    std::vector<std::string> msg;
    switch (g.event) {
        case Labyrinth::CARRIED: msg.push_back("A cloud of bats lifts you off your feet and drops you in another chamber."); break;
        case Labyrinth::MISSED: msg.push_back("Your spear clatters on bare stone. Nothing stirs."); break;
        case Labyrinth::MISSED_STIRRED: msg.push_back("Your spear clatters on bare stone. Somewhere the beast wakes and moves."); break;
        case Labyrinth::PROWLED: msg.push_back("Hooves ring on stone, far off. The Minotaur is on the move."); break;
        default: break;
    }
    int w = g.warnings(g.room);
    std::string sense;
    if (w & Labyrinth::SMELL) sense += "A rank animal smell: the Minotaur is next door. ";
    if (w & Labyrinth::DRAUGHT) sense += "A cold draught blows from a pit. ";
    if (w & Labyrinth::WINGS) sense += "Leathery wings rustle close by. ";
    if (sense.empty()) sense = "This chamber is silent and still.";
    msg.push_back(sense);
    if (m_hurl) msg.push_back("Tap the chamber to hurl your spear into.");
    lines(kCy + 226 + kNode + 16, msg, kToolY - 8);

    Rect seg(MARGIN, kToolY, W - 2 * MARGIN, kToolH);
    segmented(seg, {"Walk", "Hurl a spear"}, m_hurl ? 1 : 0, FONT_BODY);
    addButton(Rect(seg.x, seg.y - 8, seg.w / 2, seg.h + 16), A_WALK);
    addButton(Rect(seg.x + seg.w / 2, seg.y - 8, seg.w / 2, seg.h + 16), A_HURL);
}

void LabyrinthApp::drawEnd() {
    const Labyrinth& g = m_g;
    static const char* const kHead[5] = {"", "The beast is dead", "The Minotaur", "The pit", "Unarmed"};
    head(kHead[g.state]);
    int y = HEADER_H + 10;
    text(kLevel[g.level], MARGIN, y, FONT_BODY, BLACK, true);
    textRight(GameKit::plural(g.moves, "move", "moves"), W - MARGIN, y, FONT_BODY, DARK);
    drawMaze(true);

    const char* story = g.state == Labyrinth::WON ? "Your spear flies true. A bellow shakes the stones, and then the Labyrinth is "
                                                    "silent. Athens will send no more tribute to Crete."
                      : g.state == Labyrinth::GORED ? "A hot breath in the dark, and the horns. The Minotaur has found you."
                      : g.state == Labyrinth::FELL ? "The floor is not there. You fall a long way."
                                                   : "Your last spear is gone. Now the beast hunts you, and it knows these passages.";
    y = textWrapped(story, MARGIN, kCy + 226 + kNode + 14, W - 2 * MARGIN, SMALL, INK, 3, 5) + 6;
    std::string rec = "Slain " + std::to_string(m_won[g.level]) + " in " + GameKit::plural(m_played[g.level], "hunt", "hunts");
    if (m_newBest) rec += "  \xC2\xB7  a new best!";
    else if (m_best[g.level]) rec += "  \xC2\xB7  best " + GameKit::plural(m_best[g.level], "move", "moves");
    text(rec, MARGIN, y, SMALL, DARK, true);
    endButtons(g.state == Labyrinth::WON ? "Hunt again" : "Try again", A_AGAIN);
}
