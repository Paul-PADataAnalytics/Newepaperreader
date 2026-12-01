#include "LifelineApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Mortar;

namespace {
enum Action { A_NEW = 1, A_FIRE, A_NEXT, A_ELEV, A_CHARGE = A_ELEV + 2 };

const char* const kShip[] = {"the brig Snipe", "the collier Nancy", "the brig Elizabeth", "the schooner Hope",
                             "the barque Friendship", "the ketch Mary Ann", "the sloop Providence", "the snow Good Intent"};
constexpr int kShips = sizeof(kShip) / sizeof(kShip[0]);
const char* const kWind[6] = {"The wind has dropped", "A fresh breeze off the sea", "A strong wind in your face",
                              "Half a gale in your face", "A full gale in your face", "A storm of wind in your face"};
constexpr int kSeaYards = 460;  // the width of the picture
} // namespace

void LifelineApp::io(GameArchive& a) {
    a(m_best);
    a(m_winters);
    a(m_active);
    a(m_newBest);
    a.ranged(m_ship, 0, kShips - 1);
    m_g.io(a);
}

void LifelineApp::forget() {
    m_g = Mortar();
    m_active = false;
    m_ship = 0;
    m_best = m_winters = 0;
}

const GameShell::HelpPage* LifelineApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Laying the gun",
         "Set the elevation and the charge of powder, and fire. The shot carries a line; it must fall within "
         "ten yards of the wreck to lie across her.\n"
         "In still air, with good powder, each ounce throws the shot 30 yards at 45 degrees, and a little "
         "less lower down: 29\xC2\xBD at 40, 28 at 35, 26 at 30 and 23 at 25."},
        {"Wind and powder",
         "Nothing on a beach in a gale is as the table says. The wind holds the shot back, more for a heavy "
         "charge fired high, and it gusts. The powder may be damp, or better than it looks, and that holds "
         "for every shot at the same wreck.\n"
         "So watch where each shot falls, short or over, and correct in proportion."},
        {"The wreck",
         "You have six shots at each wreck. The first two misses cost only time. After the third, and each "
         "miss after it, the sea takes a quarter of those still aboard.\n"
         "Once the line is across, everyone left is hauled ashore. Five wrecks make a winter; the lives saved "
         "are your score."},
    };
    count = 3;
    return pages;
}

void LifelineApp::onAction(int action) {
    Mortar& g = m_g;
    if (action == A_NEW) {
        g.start(m_rng);
        m_ship = m_rng.below(kShips);
        m_active = true;
        m_newBest = false;
        show(BEACH);
    } else if (action == A_FIRE) {
        g.fire(m_rng);
        render();
    } else if (action == A_NEXT) {
        g.next(m_rng);
        if (g.phase != Mortar::OVER) {
            m_ship = (m_ship + 1 + m_rng.below(kShips - 1)) % kShips;
            render();
            return;
        }
        m_winters++;
        m_newBest = g.saved > m_best;
        if (m_newBest) m_best = g.saved;
        m_active = false;
        show(END);
    } else if (action >= A_ELEV && action < A_ELEV + 2) {
        g.adjustElevation(action == A_ELEV ? -5 : 5);
        render();
    } else if (action >= A_CHARGE && action < A_CHARGE + 2) {
        g.adjustCharge(action == A_CHARGE ? -1 : 1);
        render();
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void LifelineApp::drawScreen() {
    if (m_screen >= PLAY) {
        if (m_g.phase == Mortar::OVER) drawEnd();
        else drawBeach();
        return;
    }
    TitleInfo t;
    t.icon = ICON_MORTAR;
    t.intro = "The Norfolk coast, 1808. Captain Manby once watched a brig go to pieces sixty yards from Yarmouth beach "
              "with all hands, and nothing to be done. Now he has a mortar that throws a rope. You are its gunner.";
    if (m_winters) t.record = "Most saved in a winter: " + std::to_string(m_best) + "  \xC2\xB7  " + GameKit::plural(m_winters, "winter", "winters");
    t.continueDetail = "Wreck " + std::to_string(m_g.wreck + 1) + " of 5  \xC2\xB7  " + std::to_string(m_g.saved) + " saved so far";
    t.optionsLabel = m_active ? "New winter (abandons this one)" : "The gun is on the beach";
    TitleOption o = {"Stand to the mortar", "Five wrecks, six shots at each", A_NEW};
    t.options.push_back(o);
    drawTitle(t);
}

// The beach on the left, the wreck out in the surf, and where each shot fell.
void LifelineApp::drawSea(int y, int h) {
    const Mortar& g = m_g;
    const int x0 = MARGIN + 30, x1 = W - MARGIN;
    const int water = y + h - 34;
    struct Scale {
        static int x(int yards, int x0, int x1) { return x0 + yards * (x1 - x0) / kSeaYards; }
    };
    // Sea and beach.
    fillRect(x0, water, x1 - x0, 20, LIGHT);
    fillRect(x0, water, x1 - x0, 2, DARK);
    GameKit::fillTriangle(MARGIN, water + 20, x0 + 6, water + 20, MARGIN, water - 12, DARK);
    fillRect(MARGIN, water + 20, x1 - MARGIN, 2, BLACK);
    // The mortar.
    line(MARGIN + 6, water - 8, MARGIN + 22, water - 26, 9, BLACK);
    // Hundreds of yards.
    for (int yd = 100; yd <= 400; yd += 100) {
        int x = Scale::x(yd, x0, x1);
        fillRect(x, water + 20, 2, 8, BLACK);
        textCentered(std::to_string(yd), x, water + 30, FONT_SMALL - 4, DARK);
    }
    // The wreck: a hull heeled over, with a stump of mast.
    int sx = Scale::x(g.distance, x0, x1);
    bool gone = g.phase == Mortar::BROKEN;
    if (!gone) {
        GameKit::fillTriangle(sx - 26, water - 2, sx + 26, water - 12, sx + 18, water + 4, BLACK);
        line(sx - 2, water - 6, sx + 8, water - 44, 4, BLACK);
        line(sx + 2, water - 28, sx + 20, water - 30, 3, BLACK);
    } else {
        line(sx - 20, water + 2, sx - 6, water - 6, 4, DARK);
        line(sx + 4, water - 2, sx + 22, water + 4, 4, DARK);
    }
    // The mark to hit.
    int lo = Scale::x(g.distance - Mortar::REACH, x0, x1), hi = Scale::x(g.distance + Mortar::REACH, x0, x1);
    fillRect(lo, water + 22, hi - lo, 4, BLACK);
    // Each shot so far: a splash and its number; the last one's path as well.
    for (int i = 0; i < g.shots; i++) {
        int fx = Scale::x(g.fell[i] > kSeaYards ? kSeaYards : g.fell[i], x0, x1);
        bool last = i == g.shots - 1;
        if (last) {
            // A flattened arc from the gun to where it came down.
            int px = MARGIN + 22, py = water - 26, top = y + 10;
            for (int s = 1; s <= 24; s++) {
                int nx = MARGIN + 22 + (fx - MARGIN - 22) * s / 24;
                float t = s / 24.0f;
                int ny = (int)(water - 26 - (water - 26 - top) * 4 * t * (1 - t) + (26.0f * t));
                line(px, py, nx, ny, last && g.phase == Mortar::RESCUED ? 3 : 2, last && g.phase == Mortar::RESCUED ? BLACK : DARK);
                px = nx;
                py = ny;
            }
        }
        line(fx - 7, water - 10, fx, water, 3, BLACK);
        line(fx + 7, water - 10, fx, water, 3, BLACK);
        textCentered(std::to_string(i + 1), fx, water - 38, FONT_SMALL - 2, BLACK, last);
    }
}

void LifelineApp::drawBeach() {
    const Mortar& g = m_g;
    head("Wreck " + std::to_string(g.wreck + 1) + " of 5", "Rules");
    int y = HEADER_H + 12;
    std::string ship = kShip[m_ship];
    ship[0] = 'T';
    y = card(y, ship,
             "Aground " + std::to_string(g.distance) + " yards out, with " + GameKit::plural(g.aboard, "soul", "souls") +
                 " in her rigging. " + kWind[g.wind] + ".",
             2) + 6;
    drawSea(y, 210);
    y += 222;

    std::string msg;
    if (g.shots == 0) {
        msg = "The gun is loaded and the line is flaked down on the sand.";
    } else {
        int miss = g.fell[g.shots - 1] - g.distance;
        if (g.phase == Mortar::RESCUED) {
            msg = "The line falls across her. They make it fast, and one by one " + GameKit::plural(g.aboard, "soul is", "souls are") +
                  " hauled through the surf.";
        } else {
            msg = "Shot " + std::to_string(g.shots) + " fell " + std::to_string(miss < 0 ? -miss : miss) + " yards " +
                  (miss < 0 ? "short." : "beyond her.");
            if (g.phase == Mortar::BROKEN) msg += " She goes to pieces in the surf, and no one comes ashore alive.";
            else if (g.washed) msg += " A sea sweeps " + std::to_string(g.washed) + " out of the rigging.";
            else if (g.shots == 2) msg += " She is beginning to work loose.";
        }
    }
    y = textWrapped(msg, MARGIN, y, W - 2 * MARGIN, SMALL, g.phase == Mortar::AIMING ? INK : BLACK, 3, 5) + 6;
    text("Saved " + std::to_string(g.saved) + "  \xC2\xB7  lost " + std::to_string(g.lost), MARGIN, y, SMALL, DARK, true);

    int by = H - 16 - 68;
    if (g.phase != Mortar::AIMING) {
        button(Rect(MARGIN, by, W - 2 * MARGIN, 68), g.wreck + 1 >= Mortar::WRECKS ? "The winter's reckoning" : "The next wreck", A_NEXT, true);
        return;
    }
    int sy = by - 14 - 2 * 92;
    hRule(sy - 4);
    stepper(sy, "Elevation " + std::to_string(g.elevation) + "\xC2\xB0", "25 to 45 degrees", A_ELEV, false);
    stepper(sy + 92, "Charge " + std::to_string(g.charge) + " oz", "Still air, good powder: " +
                                                                  std::to_string(Mortar::stillAirRange(g.elevation, g.charge)) + " yards",
            A_CHARGE, false);
    button(Rect(MARGIN, by, W - 2 * MARGIN, 68), "Fire!  Shot " + std::to_string(g.shots + 1) + " of 6", A_FIRE, true);
}

void LifelineApp::drawEnd() {
    const Mortar& g = m_g;
    int all = g.saved + g.lost;
    head("The winter's reckoning");
    int y = HEADER_H + 20;
    icon(ICON_MORTAR, MARGIN, y, 90);
    int pct = all ? g.saved * 100 / all : 0;
    const char* headline = pct >= 95 ? "Hardly a life lost" : (pct >= 75 ? "A good winter's work" : (pct >= 50 ? "As many saved as lost"
                                                                                                         : "A hard winter"));
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    const char* story = pct >= 95 ? "Five ships lost on the sands, and their people walking about Yarmouth. Captain Manby "
                                    "is writing to the Admiralty about you."
                      : pct >= 75 ? "Most of those who went into the rigging this winter came ashore along your line. In "
                                    "time Manby's mortar will save a thousand lives on this coast."
                      : pct >= 50 ? "The gun did what it could. The sea had the rest. You will lay her quicker next winter."
                                  : "Too many shots fell wide while the ships broke up. The beachmen say nothing, and look "
                                    "at the sea.";
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;
    row(y, "Wrecks", std::to_string((int)Mortar::WRECKS));
    row(y, "Lost to the sea", std::to_string(g.lost));
    y += 8;
    row(y, "Lives saved", std::to_string(g.saved) + " of " + std::to_string(all), true);
    text(m_newBest ? "A new best!" : "Best " + std::to_string(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Another winter", A_NEW);
}
