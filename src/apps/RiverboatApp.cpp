#include "RiverboatApp.h"

using namespace UI;
using GameKit::SMALL;
using Games::Vingt;

namespace {
enum Action { A_NEW = 1, A_HIT, A_STAND, A_DOUBLE, A_ASHORE, A_BET };  // A_BET + stake index

const int kStakes[4] = {5, 10, 25, 50};
const char* const kRank[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};

constexpr int kCardW = 96, kCardH = 134;

std::string dollars(int v) { return (v < 0 ? "-$" : "$") + GameKit::grouped(v < 0 ? -v : v); }

void playingCard(int x, int y, int c, bool faceUp) {
    fillRoundRect(x, y, kCardW, kCardH, 10, BLACK);
    fillRoundRect(x + 2, y + 2, kCardW - 4, kCardH - 4, 8, WHITE);
    if (!faceUp) {
        fillRoundRect(x + 8, y + 8, kCardW - 16, kCardH - 16, 5, DARK);
        for (int i = 0; i < 5; i++) fillRect(x + 16, y + 22 + i * 20, kCardW - 32, 4, LIGHT);
        return;
    }
    int s = Vingt::suit((uint8_t)c);
    text(kRank[Vingt::rank((uint8_t)c)], x + 10, y + 6, 34, BLACK, true);
    GameKit::suit(s, x + 26, y + 62, 24);
    GameKit::suit(s, x + kCardW - 34, y + kCardH - 40, 48);
}
} // namespace

void RiverboatApp::io(GameArchive& a) {
    a(m_best);
    a(m_trips);
    a(m_active);
    a(m_newBest);
    m_g.io(a);
}

void RiverboatApp::forget() {
    m_g = Vingt();
    m_active = false;
    m_best = m_trips = 0;
}

const GameShell::HelpPage* RiverboatApp::helpPages(int& count) const {
    static const HelpPage pages[] = {
        {"Vingt-et-un",
         "Place a stake and you are dealt two cards; the dealer shows one of his. Court cards count ten, an "
         "ace one or eleven as suits you.\n"
         "Hit to take another card, Stand to stop. Go over twenty-one and you lose at once. Then the dealer "
         "turns his card and must draw until he has seventeen or more. The nearer to twenty-one wins the "
         "stake; equal hands are a stand-off."},
        {"Naturals and doubling",
         "An ace with a ten or a court card, dealt at once, is a natural and pays three to two, unless the "
         "dealer has one as well.\n"
         "Double, on your first two cards, doubles the stake for exactly one more card.\n"
         "The trip is fifteen hands. It ends early if you cannot cover the smallest stake of five dollars."},
    };
    count = 2;
    return pages;
}

void RiverboatApp::finish() {
    m_trips++;
    m_newBest = m_g.purse > m_best;
    if (m_newBest) m_best = m_g.purse;
    m_active = false;
    show(END);
}

void RiverboatApp::onAction(int action) {
    if (action == A_NEW) {
        m_g.start(m_rng);
        m_active = true;
        m_newBest = false;
        show(TABLE);
    } else if (action == A_HIT) {
        m_g.hit(m_rng);
        render();
    } else if (action == A_STAND) {
        m_g.stand(m_rng);
        render();
    } else if (action == A_DOUBLE) {
        m_g.doubleDown(m_rng);
        render();
    } else if (action == A_ASHORE) {
        m_g.next();
        finish();
    } else if (action >= A_BET && action < A_BET + 4) {
        if (m_g.phase == Vingt::SETTLED) m_g.next();
        if (m_g.phase == Vingt::OVER) {
            finish();
            return;
        }
        m_g.deal(kStakes[action - A_BET], m_rng);
        render();
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

void RiverboatApp::drawScreen() {
    if (m_screen == TABLE) {
        drawTable();
    } else if (m_screen == END) {
        drawEnd();
    } else {
        TitleInfo t;
        t.icon = ICON_CARDS;
        t.intro = "The Mississippi, 1857. The steamboat Natchez Belle is three days from New Orleans, and in the saloon "
                  "a gentleman in a brocade waistcoat is dealing vingt-et-un. You have a hundred dollars.";
        if (m_trips) t.record = "Best purse " + dollars(m_best) + "  \xC2\xB7  " + GameKit::plural(m_trips, "trip", "trips");
        t.continueDetail = "Hand " + std::to_string(m_g.hand ? m_g.hand : 1) + " of 15  \xC2\xB7  purse " + dollars(m_g.purse);
        t.optionsLabel = m_active ? "New trip (abandons this one)" : "The saloon";
        TitleOption o = {"Take a seat", "Fifteen hands, $100 in your pocket", A_NEW};
        t.options.push_back(o);
        drawTitle(t);
    }
}

void RiverboatApp::drawHand(int y, const char* who, const uint8_t* cards, int n, bool hideSecond) {
    std::string label = who;
    if (n > 0 && !hideSecond) {
        bool soft = false;
        int t = Vingt::total(cards, n, &soft);
        label += "  \xC2\xB7  " + std::to_string(t) + (t > 21 ? ", bust" : (soft && t < 21 ? ", soft" : ""));
    }
    GameKit::sectionLabel(y, label);
    int step = n > 1 ? (W - 2 * MARGIN - kCardW) / (n - 1) : 0;
    if (step > kCardW + 10) step = kCardW + 10;
    for (int i = 0; i < n; i++) playingCard(MARGIN + i * step, y + 36, cards[i], !(hideSecond && i == 1));
}

void RiverboatApp::drawTable() {
    const Vingt& g = m_g;
    bool between = g.phase == Vingt::BET || g.phase == Vingt::SETTLED;
    bool last = g.phase == Vingt::SETTLED && (g.hand >= Vingt::HANDS || g.purse < Vingt::MIN_BET);
    int showHand = g.hand ? g.hand : 1;
    head("Hand " + std::to_string(showHand) + " of 15", "Rules");
    int y = HEADER_H + 12;
    text("Purse " + dollars(g.purse), MARGIN, y, FONT_BODY, BLACK, true);
    if (g.phase != Vingt::BET) textRight("Stake " + dollars(g.bet) + (g.doubled ? ", doubled" : ""), W - MARGIN, y, FONT_BODY, DARK);

    if (g.phase == Vingt::BET && g.hand == 0) {
        textWrapped("The dealer squares the pack and looks up. \"Your stake, sir?\"", MARGIN, HEADER_H + 130, W - 2 * MARGIN,
                    FONT_BODY, INK, 0, 8);
    } else {
        drawHand(HEADER_H + 62, "The dealer", g.dealer, g.dn, g.phase == Vingt::PLAYER);
        drawHand(HEADER_H + 252, "You", g.player, g.pn, false);
    }

    std::string msg;
    switch (g.phase == Vingt::SETTLED ? g.result : Vingt::NO_RESULT) {
        case Vingt::WON: msg = "Your hand is the better. You win " + dollars(g.delta) + "."; break;
        case Vingt::LOST: msg = (g.dn == 2 && Vingt::total(g.dealer, 2) == 21 ? "The dealer turns up a natural. You lose "
                                                                               : "The dealer has the better hand. You lose ") +
                                dollars(-g.delta) + "."; break;
        case Vingt::PUSH: msg = "A stand-off. Your stake comes back to you."; break;
        case Vingt::NATURAL: msg = "Vingt-et-un! A natural pays three to two: " + dollars(g.delta) + "."; break;
        case Vingt::BUST: msg = "Over twenty-one. You lose " + dollars(-g.delta) + "."; break;
        case Vingt::DEALER_BUST: msg = "The dealer goes over twenty-one. You win " + dollars(g.delta) + "."; break;
        default: break;
    }
    if (g.phase == Vingt::PLAYER) msg = "Another card, or stand on what you have?";
    if (last) msg += g.purse < Vingt::MIN_BET ? " You cannot cover another stake." : " The levee at New Orleans is in sight.";
    int my = HEADER_H + 252 + 36 + kCardH + 18;
    if (!msg.empty()) textWrapped(msg, MARGIN, my, W - 2 * MARGIN, FONT_BODY, BLACK, 3, 6);

    int by = H - 16 - 76;
    if (g.phase == Vingt::PLAYER) {
        int bw = (W - 2 * MARGIN - 24) / 3;
        button(Rect(MARGIN, by, bw, 76), "Hit", A_HIT, true);
        button(Rect(MARGIN + bw + 12, by, bw, 76), "Stand", A_STAND);
        button(Rect(MARGIN + 2 * (bw + 12), by, bw, 76), "Double", A_DOUBLE, false, g.canDouble());
    } else if (last) {
        button(Rect(MARGIN, by, W - 2 * MARGIN, 76), "Step ashore", A_ASHORE, true);
    } else if (between) {
        GameKit::sectionLabel(by - 36, g.hand == 0 ? "Your stake" : "Your stake for the next hand");
        int bw = (W - 2 * MARGIN - 36) / 4;
        for (int i = 0; i < 4; i++) {
            Rect r(MARGIN + i * (bw + 12), by, bw, 76);
            button(r, dollars(kStakes[i]), A_BET + i, i == 1, kStakes[i] <= g.purse);
        }
    }
}

void RiverboatApp::drawEnd() {
    const Vingt& g = m_g;
    bool broke = g.purse < Vingt::MIN_BET;
    head(broke ? "Cleaned out" : "New Orleans");
    int y = HEADER_H + 20;
    icon(ICON_CARDS, MARGIN, y, 90);
    int p = g.purse;
    const char* headline = broke ? "Put ashore at Baton Rouge" : (p < 100 ? "A little lighter" : (p < 150 ? "A little ahead"
                         : (p < 250 ? "A profitable passage" : "The terror of the river")));
    textWrapped(headline, MARGIN + 108, y + 8, W - 2 * MARGIN - 108, FONT_TITLE, BLACK, 2, 4);
    y += 108;
    const char* story = broke ? "Your last dollar goes across the baize. The gentleman in the brocade waistcoat tips his hat as the "
                                "mate shows you to the gangway."
                      : p < 100 ? "The river has taken its toll, as it does of most. You step on to the levee with what is left."
                      : p < 150 ? "You go down the gangway a few dollars to the good, which is more than most can say."
                      : p < 250 ? "The dealer watches you go with a thoughtful eye. Dinner at Antoine's is on the Natchez Belle."
                                : "By the time the boat ties up, the saloon is talking of nothing else. The dealer will remember your face.";
    y = textWrapped(story, MARGIN, y, W - 2 * MARGIN, SMALL + 2, INK, 0, 6) + 22;
    row(y, "Hands played", std::to_string(g.hand));
    row(y, "You sat down with", dollars(Vingt::PURSE));
    y += 8;
    row(y, "Purse", dollars(g.purse), true);
    text(m_newBest ? "A new best!" : "Best " + dollars(m_best), MARGIN, y, SMALL, DARK, true);
    endButtons("Another trip", A_NEW);
}
