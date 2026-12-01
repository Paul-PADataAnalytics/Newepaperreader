#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Rutherford 1911 - the board game Black Box (1977) in Rutherford's
// laboratory.
//
// A few atoms are hidden in a square of gold foil. Fire a particle in from
// any point on the edge: it is absorbed, comes straight back, or comes out
// somewhere else, turned aside by atoms it passed. From where the
// particles went, mark where the atoms must be.
class RutherfordApp : public GameShell {
protected:
    enum { FOIL = PLAY, END };

    const char* name() const override { return "Rutherford 1911"; }
    const char* saveName() const override { return "rutherford"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawHelpExtra(int page, int y) override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return FOIL; }
    Refresh refreshFor(int screen) const override { return screen == FOIL ? FULL : QUICK; }

private:
    Games::BlackBox m_g;
    bool m_active = false;
    int m_last = -1;  // the port last fired from
    int m_played[Games::BlackBox::LEVELS] = {0, 0};
    int m_perfect[Games::BlackBox::LEVELS] = {0, 0};
    int m_best[Games::BlackBox::LEVELS] = {0, 0};  // fewest points, plus one
    bool m_newBest = false;

    void begin(int level);
    void drawFoil(bool reveal);
};
