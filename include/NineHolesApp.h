#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Nine Holes - golf patience, a round of nine deals.
//
// Seven columns of five cards, all face up. Move the bottom card of any
// column to the pile if it is one higher or one lower than the card
// showing there. When nothing fits, turn a card from the stock. Each card
// left on the table when the stock runs out is a stroke.
class NineHolesApp : public GameShell {
protected:
    enum { TABLE = PLAY, END };

    const char* name() const override { return "Nine Holes"; }
    const char* saveName() const override { return "nineholes"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return TABLE; }
    Refresh refreshFor(int screen) const override { return screen == TABLE ? FULL : QUICK; }

private:
    Games::Golf m_g;
    bool m_active = false;
    int m_best = 0;  // fewest strokes, plus one
    int m_rounds = 0;
    bool m_newBest = false;

    void begin();
    void drawTable();
};
