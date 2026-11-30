#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Summit 1924 - the third Everest expedition, as a game of strength, height
// and weather.
//
// Work up the camps of the north side, sleeping higher to get used to the
// thin air and coming down to recover; then choose a day for the summit
// ridge before the monsoon breaks. On the ridge every stretch asks the same
// question the real climbers faced: go on, or turn back while you can still
// get down.
class SummitApp : public GameShell {
protected:
    enum { CAMP = PLAY, RIDGE, END };

    const char* name() const override { return "Summit 1924"; }
    const char* saveName() const override { return "summit"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Everest m_g;
    bool m_active = false;
    std::vector<std::string> m_log;
    int m_bestFeet = 0, m_bestScore = 0, m_expeditions = 0, m_summits = 0;
    bool m_newBest = false;

    void begin(bool oxygen);
    void act(int action);
    void report(int action, int fromPos, int stageBefore);
    void drawCamp();
    void drawRidge();
    void drawEnd();
    int drawLadder(int y, bool ridge);
};
