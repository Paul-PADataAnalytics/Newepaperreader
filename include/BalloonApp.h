#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Channel Balloon 1785 - a short game of ballast and wind.
//
// 7 January 1785: Blanchard and Dr Jeffries set out from Dover to be the
// first across the Channel by air. The balloon leaks all the way; each ten
// minutes you choose to throw something out (and rise), open the valve (and
// sink) or hold on, looking for the band of air with the best wind. When
// the sand is gone the belongings follow, down to the aeronauts' trousers.
class BalloonApp : public GameShell {
protected:
    enum { FLIGHT = PLAY, END };
    enum { TRAIL = 64 };

    const char* name() const override { return "Channel Balloon 1785"; }
    const char* saveName() const override { return "balloon"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Balloon m_g;
    bool m_active = false;
    std::vector<std::string> m_log;
    int m_trail[TRAIL] = {0};  // dist * 8 + alt at the end of each turn
    int m_trailN = 0;
    int m_best = 0, m_flights = 0, m_crossings = 0;
    bool m_newBest = false;

    void newFlight();
    void step(int action);
    void drawFlight();
    void drawChart(int top, int bottom);
    void drawEnd();
};
