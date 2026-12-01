#pragma once

#include "Application.h"
#include "GameArchive.h"
#include "GameKit.h"
#include "GameLogic.h"
#include <string>
#include <vector>

// Common frame for the games that follow The Keeper, Tea Race and
// Codebreaker: a title screen (emblem, introduction, record, Continue and
// one button per way to start), paged help, hit-tested buttons, and a saved
// game in /data that survives leaving the app and deep sleep.
//
// A game supplies its screens (drawScreen), reacts to button actions
// (onAction) or raw taps on a board (onTap), and lists what it saves (io).
class GameShell : public Application {
public:
    void onCreate() override;
    void onDestroy() override;
    void onBeforeSleep() override { persist(); }
    void draw() override;
    void handleTouch(int x, int y) override;
    bool onBack() override;

protected:
    // Screens: games number their own from PLAY upwards.
    enum { TITLE = 0, HELP = 1, PLAY = 2 };
    // Actions handled here; games number theirs from 1.
    enum { A_NONE = 0, A_TITLE = 9000, A_CONTINUE, A_HELP };
    enum Refresh { FULL, QUICK, FAST };

    struct HelpPage {
        const char* title;
        const char* body;  // paragraphs separated by '\n'
    };
    struct TitleOption {
        std::string title, detail;
        int action;
    };
    struct TitleInfo {
        UIIconId icon;
        const char* intro;
        std::string record;          // a bold line under the introduction (may be empty)
        std::string continueDetail;  // caption of the Continue button
        const char* optionsLabel;    // heading over the start buttons
        std::vector<TitleOption> options;
    };
    struct Cell {
        std::string label, value, hint;
    };

    int m_screen = TITLE;
    Games::Random m_rng{1};
    GameKit::PlayClock m_clock;

    // ---- Supplied by each game -------------------------------------------
    virtual const char* name() const = 0;        // header of the title screen
    virtual const char* saveName() const = 0;    // /data/<saveName>.txt
    virtual int saveVersion() const { return 1; }
    virtual int lastScreen() const = 0;          // highest screen number in use
    virtual void io(GameArchive& a) = 0;         // records and the game in progress
    virtual void forget() = 0;                   // back to defaults (unreadable save)
    virtual bool inProgress() const = 0;         // offers Continue on the title
    virtual const HelpPage* helpPages(int& count) const = 0;
    virtual void drawHelpExtra(int page, int y) { (void)page; (void)y; }
    virtual void drawScreen() = 0;               // any screen but HELP
    virtual void onAction(int action) = 0;
    // Taps that are not on a button (boards). Return true if handled.
    virtual bool onTap(int x, int y) { (void)x; (void)y; return false; }
    // How a screen is put up when arriving from another one.
    virtual Refresh refreshFor(int screen) const { return screen <= HELP ? QUICK : FAST; }
    // Whether the play clock runs on a screen.
    virtual bool timed(int screen) const { (void)screen; return false; }
    // Leaving a game screen for the title (back chevron or a Title button).
    virtual void onLeave() {}
    // Where Continue goes, given the game screen last shown.
    virtual int continueScreen(int last) const { return last; }

    // ---- Flow -------------------------------------------------------------
    void show(int screen);
    void render();
    void persist();
    int randInt(int lo, int hi) { return lo + m_rng.below(hi - lo + 1); }

    // ---- Drawing helpers (inside drawScreen) -------------------------------
    // Header with the back chevron; `help` (e.g. "Rules") adds the help button.
    void head(const std::string& title, const char* help = nullptr);
    void drawTitle(const TitleInfo& info);
    void addButton(const UI::Rect& r, int action);
    void button(const UI::Rect& r, const std::string& label, int action, bool primary = false,
                bool enabled = true, float size = UI::FONT_BODY);
    void option(const UI::Rect& r, const std::string& title, const std::string& detail, int action,
                bool primary = false, bool enabled = true);
    // Two buttons along the bottom: play again, and back to the title
    // (one wide button when `other` is empty).
    void endButtons(const std::string& again, int againAction, const std::string& other = "Title",
                    int otherAction = A_TITLE);
    // One line of a plan: what is ordered on the left, arrow buttons on the
    // right (four: big step down, down, up, big step up; or two). Their
    // actions are firstAction, firstAction + 1, ... 92 px tall.
    void stepper(int y, const std::string& title, const std::string& detail, int firstAction, bool four = true);
    // A pale panel with a headline and a few lines of text; returns its bottom.
    static int card(int y, const std::string& headline, const std::string& body, int bodyLines = 2);
    // Label, bar and percentage on one line.
    static void meter(int y, const std::string& label, int pct, const std::string& value = "");
    // A row of labelled figures: caption, bold value, optional hint. 90 px tall.
    static void cells(int y, const Cell* c, int n);
    // "Label ........ value" with a rule beneath; advances y.
    static void row(int& y, const std::string& label, const std::string& value, bool strong = false);
    // Paragraphs in order from y, stopping before maxY; returns the next y.
    static int lines(int y, const std::vector<std::string>& text, int maxY, float size = GameKit::SMALL);

private:
    struct Button {
        UI::Rect rect;
        int action;
    };
    std::vector<Button> m_buttons;
    std::string m_headerAction;
    int m_resume = PLAY;
    int m_helpReturn = TITLE;
    int m_helpPage = 0;
    int m_drawn = -1;

    void restore();
    void drawHelp();
    void openHelp();
    void syncClock();
};
