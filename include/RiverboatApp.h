#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Riverboat 1857 - vingt-et-un in the saloon of a Mississippi steamboat.
//
// Fifteen hands between Natchez and New Orleans with a hundred dollars in
// your pocket. Get nearer to twenty-one than the dealer without going
// over; a natural pays three to two. Step ashore with all you can.
class RiverboatApp : public GameShell {
protected:
    enum { TABLE = PLAY, END };

    const char* name() const override { return "Riverboat 1857"; }
    const char* saveName() const override { return "riverboat"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == TABLE ? FULL : QUICK; }

private:
    Games::Vingt m_g;
    bool m_active = false;
    int m_best = 0, m_trips = 0;
    bool m_newBest = false;

    void finish();
    void drawTable();
    void drawHand(int y, const char* who, const uint8_t* cards, int n, bool hideSecond);
    void drawEnd();
};
