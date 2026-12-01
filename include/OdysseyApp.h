#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Odyssey 1970 - Apollo 13, from the explosion to the Pacific.
//
// Ten watches of eight hours in the lunar module Aquarius, on batteries and
// water meant for two men for two days. Each watch: how much power to
// run, and what the crew should do with it: sleep, build the adaptor
// that keeps the air breathable, or burn to stay in the entry corridor.
class OdysseyApp : public GameShell {
protected:
    enum { WATCH = PLAY, END };

    const char* name() const override { return "Odyssey 1970"; }
    const char* saveName() const override { return "odyssey"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Odyssey m_g;
    bool m_active = false;
    int m_mode = Games::Odyssey::REDUCED;
    std::vector<std::string> m_log;
    int m_best = 0, m_flights = 0, m_home = 0;
    bool m_newBest = false;

    void stand(int task);
    void drawWatch();
    void drawEnd();
};
