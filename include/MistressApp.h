#pragma once

#include "GameRules.h"
#include "GameShell.h"

// The Captain's Mistress - four in a row, against the reader.
//
// Drop a disc into any column that is not full; it falls to the lowest
// empty place. The first to get four in a line, upright, level or
// slanting, has won.
class MistressApp : public GameShell {
protected:
    enum { BOARD = PLAY, END };

    const char* name() const override { return "Captain's Mistress"; }
    const char* saveName() const override { return "mistress"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return BOARD; }
    Refresh refreshFor(int screen) const override { return screen == BOARD ? FULL : QUICK; }

private:
    Games::FourRow m_g;
    int m_level = 0;
    bool m_active = false;
    std::string m_note;
    int m_won[Games::FourRow::LEVELS] = {0, 0, 0};
    int m_lost[Games::FourRow::LEVELS] = {0, 0, 0};
    int m_drawn[Games::FourRow::LEVELS] = {0, 0, 0};

    void begin(int level);
    void finish();
    void drawBoard();
};
