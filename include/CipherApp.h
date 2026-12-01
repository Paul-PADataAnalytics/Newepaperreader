#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Cipher 1586 - cryptograms, at Sir Francis Walsingham's desk.
//
// A line of English in which every letter has been swapped for another,
// the same throughout. Tap a letter of the cipher, then the letter you
// think it stands for. Short words, doubled letters and the commonest
// letters give it away.
class CipherApp : public GameShell {
protected:
    enum { PAGE = PLAY, END };

    const char* name() const override { return "Cipher 1586"; }
    const char* saveName() const override { return "cipher"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    bool onTap(int x, int y) override;
    // A game in progress is always taken up on the playing screen.
    int continueScreen(int) const override { return PAGE; }
    Refresh refreshFor(int screen) const override { return screen == PAGE ? FULL : QUICK; }
    bool timed(int screen) const override { return screen == PAGE; }

private:
    Games::Cryptogram m_g;
    bool m_active = false;
    int m_sel = -1;  // the cipher letter chosen
    int m_solved = 0, m_unaided = 0;
    int m_next = 0;  // lines are taken in a shuffled order
    uint8_t m_order[64];

    void begin();
    int drawText(int y, bool plain);
    void drawKeys(int y);
};
