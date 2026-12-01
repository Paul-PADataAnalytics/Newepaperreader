#pragma once

#include "GameRules.h"
#include "GameShell.h"

// MENACE 1961 - Donald Michie's matchbox machine that learns noughts and
// crosses.
//
// There is a matchbox of coloured beads for every position the machine can
// meet. It plays the move whose bead it draws. Win, and three more beads
// of that colour go into each box it used; draw, one; lose, and the bead
// is confiscated. It starts out hopeless and you are its teacher.
class MenaceApp : public GameShell {
protected:
    enum { BOARD = PLAY };

    const char* name() const override { return "MENACE 1961"; }
    const char* saveName() const override { return "menace"; }
    int lastScreen() const override { return BOARD; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_started && m_g.result == Games::Menace::PLAYING && m_g.begun(); }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    Refresh refreshFor(int screen) const override { return screen == BOARD ? FULL : QUICK; }

private:
    Games::Menace m_g;
    bool m_started = false;  // a game has been begun since the boxes were last emptied
    bool m_confirm = false;  // "Empty the matchboxes" has been tapped once

    void begin();
    void drawBoard();
    void drawTally(int y);
};
