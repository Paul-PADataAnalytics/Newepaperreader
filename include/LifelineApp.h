#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Lifeline 1808 - Captain Manby's mortar on the Norfolk coast.
//
// A ship is aground in the surf, too far for a boat and breaking up. A
// mortar on the beach can throw a line across her, if the elevation and
// the powder charge are right for the distance, the gale and a cask of
// powder that never burns twice alike. Watch where each shot falls and
// correct: after the third miss the sea begins to take the crew.
class LifelineApp : public GameShell {
protected:
    enum { BEACH = PLAY, END };

    const char* name() const override { return "Lifeline 1808"; }
    const char* saveName() const override { return "lifeline"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Mortar m_g;
    bool m_active = false;
    int m_ship = 0;
    int m_best = 0, m_winters = 0;
    bool m_newBest = false;

    void drawBeach();
    void drawSea(int y, int h);
    void drawEnd();
};
