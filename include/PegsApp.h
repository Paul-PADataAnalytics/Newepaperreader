#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Peg Solitaire 1697 - the board game of the court of Louis XIV.
//
// A peg jumps over its neighbour into the hole beyond, and the peg jumped
// over is taken off. Seven classic patterns on the English board, each of
// which can be played down to a single peg in the centre hole.
class PegsApp : public GameShell {
protected:
    enum { PICK = PLAY, BOARD, END };

    const char* name() const override { return "Peg Solitaire 1697"; }
    const char* saveName() const override { return "pegs"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    Refresh refreshFor(int screen) const override { return screen == BOARD ? FULL : QUICK; }
    int continueScreen(int) const override { return BOARD; }
    void onLeave() override;

private:
    Games::Pegs m_g;
    bool m_active = false;
    int m_sel = -1;
    int m_best[Games::Pegs::PUZZLES] = {0};      // fewest pegs left (0 = not yet played)
    bool m_solved[Games::Pegs::PUZZLES] = {false};

    void begin(int puzzle);
    void afterJump();
    int nextPuzzle() const;
    void drawBoard(int y);
    void drawPick();
    void drawPlay();
    void drawEnd();
};
