#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Lamplighter 1807 - the puzzle Lights Out, on the first gas-lit street.
//
// Touch a lamp and it changes, lit to dark or dark to lit, and so do the
// lamps beside it. Get every lamp in the square alight.
class LampsApp : public GameShell {
protected:
    enum { STREET = PLAY, END };

    const char* name() const override { return "Lamplighter 1807"; }
    const char* saveName() const override { return "lamps"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return STREET; }
    Refresh refreshFor(int screen) const override { return screen == STREET ? FULL : QUICK; }

private:
    Games::Lamps m_g;
    bool m_active = false;
    int m_solved[Games::Lamps::LEVELS] = {0, 0, 0};
    int m_best[Games::Lamps::LEVELS] = {0, 0, 0};  // fewest touches
    bool m_newBest = false;

    void begin(int level);
    void drawLamps();
};
