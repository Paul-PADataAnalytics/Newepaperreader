#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Shut the Box - the old pub game of dice and nine tiles.
//
// Throw the dice and shut tiles that add up to what you threw. Go on until
// no tiles will make the throw: the tiles still standing count against
// you. Five rounds; the lowest total is best, and to shut every tile is to
// shut the box.
class ShutBoxApp : public GameShell {
protected:
    enum { BOX = PLAY, END };

    const char* name() const override { return "Shut the Box"; }
    const char* saveName() const override { return "shutbox"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return BOX; }

private:
    Games::ShutBox m_g;
    bool m_active = false;
    bool m_thrown = false;  // the dice have been thrown this round
    int m_best = 0;         // lowest total, plus one
    int m_games = 0, m_shut = 0;
    bool m_newBest = false;

    void begin();
    void drawBox();
};
