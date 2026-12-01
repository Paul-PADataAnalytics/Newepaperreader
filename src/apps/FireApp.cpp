#include "FireApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Fire;

namespace {
enum Action { A_NEW = 1, A_PULL, A_SOAK, A_PASS };

const char* const kLandmark[Fire::LANDMARKS] = {"St Paul's", "the Guildhall", "the Royal Exchange", "the Tower"};
const char* const kLetter[Fire::LANDMARKS] = {"P", "G", "E", "T"};
const char* const kWind[5] = {"The wind drives it west", "The wind drives it north", "The wind drives it east",
                              "The wind drives it south", "The wind has dropped"};

constexpr int kCell = 56;
constexpr int kGridX = (W - kCell * Fire::W) / 2;
constexpr int kGridY = HEADER_H + 78;
constexpr int kRiverY = kGridY + kCell * Fire::H;
constexpr int kBelow = kRiverY + 34;

// Sunday the second of September, in thirds of a day.
std::string when(int turn) {
    static const char* const kDay[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* const kPart[3] = {"morning", "afternoon", "night"};
    return std::string(kDay[(turn / 3) % 7]) + " " + kPart[turn % 3];
}

void flame(int cx, int cy, int size, uint8_t color) {
    GameKit::fillTriangle(cx - size / 2, cy + size / 2, cx + size / 2, cy + size / 2, cx, cy - size / 2, color);
    fillCircle(cx, cy + size / 6, size / 3, color);
}
} // namespace

void FireApp::io(GameArchive& a) {
    a(m_best);
    a(m_fires);
    a(m_active);
    a(m_soak);
    a(m_newBest);
    m_g.io(a);
    a(m_note);
}

void FireApp::forget() {
    m_g = Fire();
    m_active = m_soak = false;
    m_note.clear();
    m_best = m_fires = 0;
}

const GameShell::HelpPage* FireApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Fire and wind",
         "Each turn the fire may leap from a burning block to the blocks beside it: most likely downwind, less "
         "across the wind, seldom against it. A block burns for two turns and is then ash. The river is at the "
         "bottom and will not burn.\n"
         "The east wind may veer after the first day, and after the second it may drop, which slows the fire "
         "everywhere."},
        {"What can be done",
         "Before the fire moves you may do three things, four once the King sends the Navy's men. Choose Pull "
         "down or Soak, then tap a block that still stands.\n"
         "A block pulled down is lost, but fire cannot cross the gap: a line of gaps stops it. A soaked block is "
         "harder to light for one turn only. When you have done all you can the fire moves; or tap Let it burn."},
        {"The score",
         "The fire ends when nothing is left alight. Every block still standing scores one, and each of the "
         "four great buildings standing scores four more: St Paul's (P), the Guildhall (G), the Royal Exchange "
         "(E) and the Tower (T).\n"
         "Left alone, the fire takes two blocks in three, as it did."},
    };
    count = 3;
    return pages;
}

void FireApp::pass() {
    Fire& g = m_g;
    int wind = g.wind;
    g.pass(m_rng);
    m_note = g.caught == 0 ? "The fire took no new ground." : "The fire took " + GameKit::plural(g.caught, "more block", "more blocks") + ".";
    if (g.wind != wind) m_note += g.wind == Fire::CALM ? " The wind has dropped at last." : " The wind has veered.";
    if (!g.over()) {
        render();
        return;
    }
    m_fires++;
    m_newBest = g.score() > m_best;
    if (m_newBest) m_best = g.score();
    m_active = false;
    show(END);
}

bool FireApp::onTap(int x, int y) {
    if (m_screen < PLAY || m_g.over()) return false;
    Rect grid(kGridX, kGridY, kCell * Fire::W, kCell * Fire::H);
    if (!grid.contains(x, y)) return false;
    int c = ((y - kGridY) / kCell) * Fire::W + (x - kGridX) / kCell;
    bool done = m_soak ? m_g.soak(c) : m_g.pull(c);
    if (!done) return false;
    int mark = Fire::isLandmark(c);
    m_note = m_soak ? "The bucket chains soak the roofs." : (mark >= 0 ? std::string("You have pulled down ") + kLandmark[mark] + "!"
                                                                       : "The houses come down with hooks and powder.");
    if (m_g.actions <= 0) pass();
    else render();
    return true;
}

void FireApp::onAction(int action) {
    if (action == A_NEW) {
        m_g.start(m_rng);
        m_active = true;
        m_soak = false;
        m_newBest = false;
        m_note = "The Lord Mayor has gone back to bed. It is for you to act.";
        show(CITY);
    } else if (action == A_PULL || action == A_SOAK) {
        bool soak = action == A_SOAK;
        if (soak != m_soak) {
            m_soak = soak;
            render();
        }
    } else if (action == A_PASS) {
        pass();
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void FireApp::drawScreen() {
    if (m_screen >= PLAY) {
        if (m_g.over()) drawEnd();
        else drawPlay();
        return;
    }
    TitleInfo t;
    t.icon = ICON_FIRE;
    t.intro = "London, Sunday 2 September 1666. A fire that began in a baker's shop in Pudding Lane has reached the "
              "warehouses of Thames Street, and a dry east wind is carrying it into the City.";
    if (m_fires) t.record = "Most saved: " + std::to_string(m_best) + "  \xC2\xB7  " + GameKit::plural(m_fires, "fire", "fires");
    t.continueDetail = when(m_g.turn) + "  \xC2\xB7  " + std::to_string(m_g.standing()) + " blocks standing";
    t.optionsLabel = m_active ? "Begin again (abandons this fire)" : "The bells are ringing backwards";
    TitleOption o = {"Fight the fire", "Pull down, soak, and save what you can", A_NEW};
    t.options.push_back(o);
    drawTitle(t);
}

void FireApp::drawCity(bool finished) {
    const Fire& g = m_g;
    for (int c = 0; c < Fire::CELLS; c++) {
        Rect r(kGridX + (c % Fire::W) * kCell, kGridY + (c / Fire::W) * kCell, kCell, kCell);
        int cx = r.x + kCell / 2, cy = r.y + kCell / 2;
        int mark = Fire::isLandmark(c);
        switch (g.cell[c]) {
            case Fire::STANDING:
                fillRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, PALE);
                if (g.wet[c]) {
                    // Soaked: a few drops.
                    for (int d = 0; d < 3; d++) fillCircle(r.x + 14 + d * 14, r.y + r.h - 12, 4, DARK);
                }
                if (mark >= 0) {
                    strokeRoundRect(r.x + 4, r.y + 4, r.w - 8, r.h - 8, 6, 3, BLACK);
                    textCentered(kLetter[mark], cx, cy - lineHeight(28) / 2, 28, BLACK, true);
                } else if (!g.wet[c]) {
                    // A gable, to say that people live here.
                    line(cx - 9, cy + 2, cx, cy - 7, 2, MID);
                    line(cx, cy - 7, cx + 9, cy + 2, 2, MID);
                }
                break;
            case Fire::ALIGHT:
                fillRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, DARK);
                flame(cx, cy, 22, WHITE);
                break;
            case Fire::BLAZING:
                fillRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, BLACK);
                flame(cx, cy, 34, WHITE);
                break;
            case Fire::ASH:
                fillRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, MID);
                if (mark >= 0) textCentered(kLetter[mark], cx, cy - lineHeight(24) / 2, 24, WHITE, true);
                break;
            default:  // pulled down
                fillRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, WHITE);
                line(r.x + 14, r.y + 14, r.x + r.w - 14, r.y + r.h - 14, 3, DARK);
                line(r.x + r.w - 14, r.y + 14, r.x + 14, r.y + r.h - 14, 3, DARK);
                break;
        }
    }
    for (int i = 1; i < Fire::W; i++) fillRect(kGridX + i * kCell, kGridY, 1, kCell * Fire::H, WHITE);
    for (int i = 1; i < Fire::H; i++) fillRect(kGridX, kGridY + i * kCell, kCell * Fire::W, 1, WHITE);
    strokeRoundRect(kGridX - 3, kGridY - 3, kCell * Fire::W + 6, kCell * Fire::H + 6, 4, 3, BLACK);
    // The Thames along the south side.
    fillRect(kGridX - 3, kRiverY + 3, kCell * Fire::W + 6, 22, LIGHT);
    textCentered("T H E   T H A M E S", W / 2, kRiverY + 3, 18, DARK, true);
    (void)finished;
}

void FireApp::drawPlay() {
    const Fire& g = m_g;
    head(when(g.turn), "Rules");
    int y = HEADER_H + 10;
    text(kWind[g.wind], MARGIN, y, FONT_BODY, BLACK, true);
    textRight(std::to_string(g.standing()) + " standing", W - MARGIN, y, FONT_BODY, DARK);
    y += lineHeight(FONT_BODY) + 2;
    text(GameKit::plural(g.actions, "thing", "things") + " can be done before it moves", MARGIN, y, SMALL, DARK);
    drawCity(false);
    textWrapped(m_note, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 2, 4);

    int by = H - 16 - 60;
    Rect seg(MARGIN, by, 320, 60);
    segmented(seg, {"Pull down", "Soak"}, m_soak ? 1 : 0, SMALL);
    addButton(Rect(seg.x, seg.y - 8, seg.w / 2, seg.h + 16), A_PULL);
    addButton(Rect(seg.x + seg.w / 2, seg.y - 8, seg.w / 2, seg.h + 16), A_SOAK);
    button(Rect(seg.x + seg.w + 12, by, W - MARGIN - seg.x - seg.w - 12, 60), "Let it burn", A_PASS, false, true, SMALL);
}

void FireApp::drawEnd() {
    const Fire& g = m_g;
    head("The fire is out");
    int y = HEADER_H + 10;
    text(std::to_string(g.standing()) + " of 72 blocks standing", MARGIN, y, FONT_BODY, BLACK, true);
    textRight("Score " + std::to_string(g.score()), W - MARGIN, y, FONT_BODY, BLACK, true);
    y += lineHeight(FONT_BODY) + 2;
    std::string saved, lost;
    for (int i = 0; i < Fire::LANDMARKS; i++) {
        std::string& into = g.cell[Fire::landmark(i)] == Fire::STANDING ? saved : lost;
        into += (into.empty() ? "" : ", ") + std::string(kLandmark[i]);
    }
    text(ellipsize(saved.empty() ? "None of the great buildings stands" : "Standing: " + saved, W - 2 * MARGIN, SMALL), MARGIN, y, SMALL, DARK);
    drawCity(true);
    int s = g.standing();
    const char* story = s >= 50 ? "The King himself passed buckets beside you. London will remember who stopped the fire."
                      : s >= 36 ? "Half the City is ash, and half is not. Wren is already drawing a new St Paul's."
                      : s >= 22 ? "Four-fifths of the City burned in the true fire. You have done a little better than that."
                                : "\"It made me weep to see it,\" wrote Mr Pepys. There is little left to weep over.";
    textWrapped(story, MARGIN, kBelow, W - 2 * MARGIN, SMALL, INK, 2, 4);
    text(m_newBest ? "A new best!" : "Best " + std::to_string(m_best), MARGIN, kBelow + 2 * (lineHeight(SMALL) + 4) + 2, SMALL, DARK, true);
    endButtons("Fight it again", A_NEW);
}
