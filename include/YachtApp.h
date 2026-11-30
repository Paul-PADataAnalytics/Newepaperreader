#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Yacht 1938 - the dice game that Yahtzee was made from.
//
// Twelve turns, each of up to three rolls of five dice, keeping what you
// like between rolls. After each turn the dice must be entered in one of
// twelve boxes, each used once. The highest total wins: 297 is perfect.
class YachtApp : public GameShell {
protected:
    enum { SHEET = PLAY, END };

    const char* name() const override { return "Yacht 1938"; }
    const char* saveName() const override { return "yacht"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == SHEET ? FULL : QUICK; }

private:
    Games::Yacht m_g;
    bool m_active = false;
    int m_best = 0, m_games = 0;
    bool m_newBest = false;

    void drawSheet(bool play);
};
