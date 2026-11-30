#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Reversi 1883 - the London drawing-room game, against the reader.
//
// You play the dark discs and move first. A disc must be placed so as to
// trap one or more of the other side's discs in a straight line between it
// and another of your own; those are turned over. Whoever has more discs
// when neither side can move has won.
class ReversiApp : public GameShell {
protected:
    enum { BOARD = PLAY, END };

    const char* name() const override { return "Reversi 1883"; }
    const char* saveName() const override { return "reversi"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    Refresh refreshFor(int screen) const override { return screen == BOARD ? FULL : QUICK; }

private:
    Games::Reversi m_g;
    int m_level = 0;
    bool m_active = false;
    std::string m_note;
    int m_won[Games::Reversi::LEVELS] = {0, 0, 0};
    int m_lost[Games::Reversi::LEVELS] = {0, 0, 0};
    int m_drawn[Games::Reversi::LEVELS] = {0, 0, 0};

    void begin(int level);
    void finish();
    void drawBoard(bool hints);
    void drawCounts(int y);
};
