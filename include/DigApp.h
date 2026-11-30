#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Dig 1922 - a deduction game in the Valley of the Kings.
//
// A tomb, a shrine, a workmen's hut and a cache lie under the rubble.
// Every trench costs a day of the season. A trench that finds nothing
// still shows how many of the eight squares around it hide something, so
// each one narrows the search. Clear all four before the money runs out.
class DigApp : public GameShell {
protected:
    enum { SITE = PLAY, END };

    const char* name() const override { return "Dig 1922"; }
    const char* saveName() const override { return "dig"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawHelpExtra(int page, int y) override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    Refresh refreshFor(int screen) const override { return screen == SITE ? FULL : QUICK; }

private:
    Games::Dig m_g;
    bool m_active = false;
    int m_last = -1;  // the square dug last
    int m_played[Games::Dig::LEVELS] = {0, 0, 0};
    int m_won[Games::Dig::LEVELS] = {0, 0, 0};
    int m_best[Games::Dig::LEVELS] = {0, 0, 0};  // most days in hand, plus one
    bool m_newBest = false;

    void begin(int level);
    void drawSite(bool reveal);
    void drawLegend(int y);
    void drawPlay();
    void drawEnd();
};
