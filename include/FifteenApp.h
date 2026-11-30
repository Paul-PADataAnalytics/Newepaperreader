#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Fifteen 1880 - the sliding-block puzzle that swept America and Europe
// in the spring of 1880. Slide the numbered tiles into order, with the
// empty space last. Three sizes: eight, fifteen and twenty-four tiles.
class FifteenApp : public GameShell {
protected:
    enum { BOARD = PLAY, END };
    enum { SIZES = 3 };

    const char* name() const override { return "Fifteen 1880"; }
    const char* saveName() const override { return "fifteen"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    Refresh refreshFor(int screen) const override { return screen == BOARD ? FULL : QUICK; }
    bool timed(int screen) const override { return screen == BOARD; }

private:
    Games::Fifteen m_g;
    bool m_active = false;
    int m_solved[SIZES] = {0, 0, 0};
    int m_bestMoves[SIZES] = {0, 0, 0};
    int m_bestTime[SIZES] = {0, 0, 0};
    bool m_newBest = false;

    void begin(int side);
    void drawBoard();
};
