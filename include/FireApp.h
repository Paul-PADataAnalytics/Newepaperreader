#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Great Fire 1666 - London, September 1666, a block at a time.
//
// The fire has hold of Pudding Lane and an east wind is driving it into
// the City. Each turn you may pull down houses in its path, which is the
// only thing that truly stops it, or soak them, which slows it; then the
// fire moves. Save what you can: St Paul's, the Guildhall, the Royal
// Exchange and the Tower count for more.
class FireApp : public GameShell {
protected:
    enum { CITY = PLAY, END };

    const char* name() const override { return "Great Fire 1666"; }
    const char* saveName() const override { return "fire"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return CITY; }
    Refresh refreshFor(int screen) const override { return screen == CITY ? FULL : QUICK; }

private:
    Games::Fire m_g;
    bool m_active = false;
    bool m_soak = false;
    std::string m_note;
    int m_best = 0, m_fires = 0;
    bool m_newBest = false;

    void pass();
    void drawCity(bool finished);
    void drawPlay();
    void drawEnd();
};
