#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Mosaic 79 - nonograms, laid as a Roman floor.
//
// Beside every row and above every column are the lengths of its runs of
// dark tiles, in order. Lay the tiles so that every row and column agrees
// with its numbers. Every floor can be finished by reasoning alone.
class MosaicApp : public GameShell {
protected:
    enum { FLOOR = PLAY, END };

    const char* name() const override { return "Mosaic 79"; }
    const char* saveName() const override { return "mosaic"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return FLOOR; }
    Refresh refreshFor(int screen) const override { return screen == FLOOR ? FULL : QUICK; }
    bool timed(int screen) const override { return screen == FLOOR; }

private:
    Games::Nonogram m_g;
    int m_level = 0;
    bool m_active = false;
    bool m_bare = false;  // marking bare ground rather than laying tiles
    int m_solved[Games::Nonogram::LEVELS] = {0, 0, 0};
    int m_best[Games::Nonogram::LEVELS] = {0, 0, 0};  // seconds
    bool m_newBest = false;

    void begin(int level);
    void geometry(int& cell, int& clue, int& x0, int& y0) const;
    void drawFloor(bool finished);
};
