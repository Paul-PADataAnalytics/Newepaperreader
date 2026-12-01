#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Ginger Beer 1851 - a refreshment stall at the Great Exhibition.
//
// Twelve days in Hyde Park, a fortnight of Mondays to Saturdays. Each
// morning read the sky and the price of admission (shilling days bring the
// crowds, five-shilling days the carriages), then decide how many dozen to
// brew, what to charge a glass and whether to hire sandwich-board men.
class GingerApp : public GameShell {
protected:
    enum { MORNING = PLAY, END };

    const char* name() const override { return "Ginger Beer 1851"; }
    const char* saveName() const override { return "ginger"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Stall m_g;
    bool m_active = false;
    int m_best = 0, m_fortnights = 0;
    bool m_newBest = false;

    void drawMorning();
    void drawEnd();
};
