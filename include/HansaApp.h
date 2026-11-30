#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Hansa 1392 - a season of trade in a Hanseatic cog.
//
// Thirty weeks between the ice and the autumn gales. Five ports, each cheap
// in what it makes and hungry for what it lacks; buy, choose where to sail,
// and sell. Rumours on the quay tell of gluts and dearths elsewhere, your
// own cargoes spoil a market for a while, and the Victual Brothers are out
// in the narrow seas.
class HansaApp : public GameShell {
protected:
    enum { PORT = PLAY, CHART, PIRATES, END };

    const char* name() const override { return "Hansa 1392"; }
    const char* saveName() const override { return "hansa"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Hansa m_g;
    bool m_active = false;
    int m_best = 0, m_seasons = 0;
    bool m_newBest = false;

    void finish();
    void afterVoyage();
    void drawPort();
    void drawChart();
    void drawPirates();
    void drawEnd();
};
