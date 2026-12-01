#pragma once

#include "GameRules.h"
#include "GameShell.h"

// Wireless 1912 - a Marconi operator's watch.
//
// Messages come in Morse, a letter at a time: read the dots and dashes and
// press the letter. Three slips and the message is lost. Three grades:
// eight letters with the code in front of you, the whole alphabet, and
// letters with figures.
class WirelessApp : public GameShell {
protected:
    enum { KEY = PLAY, END };

    const char* name() const override { return "Wireless 1912"; }
    const char* saveName() const override { return "wireless"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawHelpExtra(int page, int y) override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == KEY ? FULL : QUICK; }
    bool timed(int screen) const override { return screen == KEY && m_g.phase == Games::Morse::RECEIVING; }
    // A watch in progress is always taken up at the key.
    int continueScreen(int) const override { return KEY; }

private:
    Games::Morse m_g;
    bool m_active = false;
    int m_watches[Games::Morse::LEVELS] = {0, 0, 0};
    int m_bestAccuracy[Games::Morse::LEVELS] = {0, 0, 0};
    int m_bestRate[Games::Morse::LEVELS] = {0, 0, 0};  // letters a minute
    bool m_newBest = false;

    void begin(int level);
    int rate() const;
    void drawKey();
    void drawTape(int y, char c);
    void drawEnd();
};
