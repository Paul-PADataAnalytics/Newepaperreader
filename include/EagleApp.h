#pragma once

#include "GameModels.h"
#include "GameShell.h"

// Eagle 1969 - the lunar landing, after the 1969 teletype game "Lunar".
//
// The last minutes of the descent to the Sea of Tranquility. Each turn you
// choose how hard to burn the descent engine; the buttons show where each
// choice would leave the lander. Touch down gently before the fuel is gone.
class EagleApp : public GameShell {
protected:
    enum { DESCENT = PLAY, END };

    const char* name() const override { return "Eagle 1969"; }
    const char* saveName() const override { return "eagle"; }
    int lastScreen() const override { return END; }
    void io(GameArchive& a) override;
    void forget() override;
    bool inProgress() const override { return m_active; }
    const HelpPage* helpPages(int& count) const override;
    void drawScreen() override;
    void onAction(int action) override;
    Refresh refreshFor(int screen) const override { return screen == END || screen <= HELP ? QUICK : FAST; }

private:
    Games::Lander m_g;
    bool m_active = false;
    std::string m_radio;
    int m_best[Games::Lander::LEVELS] = {0, 0, 0};
    int m_flown[Games::Lander::LEVELS] = {0, 0, 0};
    int m_landed[Games::Lander::LEVELS] = {0, 0, 0};
    bool m_newBest = false;

    void begin(int level);
    void burn(int throttle);
    void drawDescent();
    void drawEnd();
};
