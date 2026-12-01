#pragma once

#include "GameRules.h"
#include "GameShell.h"

// South Sea 1720 - the year of the Bubble.
//
// A thousand pounds and a rising market. Each fortnight the price moves
// and the coffee-houses talk; buy, sell, borrow on your shares, or wait.
// Somewhere between spring and autumn the stock breaks, and the year ends
// with whatever you then have.
class SouthSeaApp : public GameShell {
protected:
    enum { MARKET = PLAY, END };

    const char* name() const override { return "South Sea 1720"; }
    const char* saveName() const override { return "southsea"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Bubble m_g;
    bool m_active = false;
    int m_history[Games::Bubble::TURNS + 1] = {0};  // the price each fortnight
    int m_best = 0, m_years = 0;
    bool m_newBest = false;

    void drawMarket();
    void drawChart(int y, int h);
    void drawEnd();
};
