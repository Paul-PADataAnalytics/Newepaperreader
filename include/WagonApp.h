#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Wagon West 1848 - the Oregon Trail, a week at a time.
//
// Five people, six oxen and a wagon, two thousand miles from Independence,
// Missouri to Oregon City. Each week: drive on, drive hard, stop to hunt
// or rest; choose how much to eat; cross the rivers by ford, raft or
// ferry; buy what you can afford at the forts; and be over the mountains
// before the snow.
class WagonApp : public GameShell {
protected:
    enum { ROAD = PLAY, END };

    const char* name() const override { return "Wagon West 1848"; }
    const char* saveName() const override { return "wagon"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Trail m_g;
    bool m_active = false;
    std::string m_headline;
    std::vector<std::string> m_log;
    int m_best = 0, m_journeys = 0, m_arrived = 0;
    bool m_newBest = false;

    void begin(int level);
    void after();
    void report(const std::string& lead);
    void drawStores(int y);
    void drawRoad();
    void drawRiver();
    void drawFort();
    void drawEnd();
};
