#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Ten Harvests - the 1968 game "Hamurabi", set in the Sumerian city of Ur.
//
// For ten years you are steward of the city's granary and fields. Each year
// you decide how much land to buy or sell, how many people to feed and how
// many acres to sow; then the harvest, the rats, the plague and the people
// arriving at the gates have their say. Starve too many and you are driven
// out; at the end the city judges your stewardship.
class HarvestApp : public GameShell {
protected:
    enum { PLAN = PLAY, END };

    const char* name() const override { return "Ten Harvests"; }
    const char* saveName() const override { return "harvests"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Sumer m_g;
    bool m_active = false;
    int m_best = 0, m_reigns = 0, m_golden = 0;
    bool m_newBest = false;

    void drawPlan();
    void drawEnd();
    void stepper(int y, const std::string& title, const std::string& detail, int firstAction);
};
