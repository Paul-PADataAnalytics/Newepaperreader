#pragma once

#include "GameModels.h"
#include "GameShell.h"

// The Labyrinth - Hunt the Wumpus (1973) under the palace of Knossos.
//
// Twenty chambers joined three ways each. The Minotaur sleeps in one;
// others hold pits, or bats that carry you off. From each chamber you can
// only smell, feel and hear what lies next door. Work out where the beast
// is and hurl a spear into its chamber before you walk into it.
class LabyrinthApp : public GameShell {
protected:
    enum { MAZE = PLAY, END };

    const char* name() const override { return "The Labyrinth"; }
    const char* saveName() const override { return "labyrinth"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    Refresh refreshFor(int screen) const override { return screen == MAZE ? FULL : QUICK; }

private:
    Games::Labyrinth m_g;
    bool m_active = false;
    bool m_hurl = false;
    uint8_t m_noted[Games::Labyrinth::ROOMS] = {0};  // what was sensed in each chamber when last there
    int m_played[Games::Labyrinth::LEVELS] = {0, 0, 0};
    int m_won[Games::Labyrinth::LEVELS] = {0, 0, 0};
    int m_best[Games::Labyrinth::LEVELS] = {0, 0, 0};  // fewest moves to a kill
    bool m_newBest = false;

    void begin(int level);
    void after();
    void drawMaze(bool reveal);
    void drawPlay();
    void drawEnd();
};
