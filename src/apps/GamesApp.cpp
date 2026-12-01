#include "GamesApp.h"
#include "GameKit.h"
#include "Launcher.h"
#include "ui/UIFramework.h"
#include "ui/UIKit.h"

extern uint8_t* framebuffer;

namespace {
using namespace UI;

// Games without a system icon get a small drawn emblem.
enum Emblem { EMBLEM_ICON, EMBLEM_WORDS, EMBLEM_GRID, EMBLEM_FLAG, EMBLEM_CARDS };

struct GameEntry {
    int app;
    const char* title;
    const char* blurb;
    UIIconId icon;
    Emblem emblem;
};

const GameEntry kGames[] = {
    // Story and strategy
    {APP_TEARACE, "Tea Race 1866", "Race a clipper from China to London", ICON_SHIP, EMBLEM_ICON},
    {APP_KEEPER, "The Keeper", "Keep a lighthouse through winter", ICON_LIGHTHOUSE, EMBLEM_ICON},
    {APP_CODEBREAKER, "Codebreaker 1917", "Break the enemy cipher", ICON_KEY, EMBLEM_ICON},
    {APP_BALLOON, "Channel Balloon 1785", "Dover to France on a leaking balloon", ICON_BALLOON, EMBLEM_ICON},
    {APP_SUMMIT, "Summit 1924", "Climb Everest before the monsoon", ICON_MOUNTAIN, EMBLEM_ICON},
    {APP_HARVESTS, "Ten Harvests", "Steward a city of ancient Sumer", ICON_ZIGGURAT, EMBLEM_ICON},
    {APP_EAGLE, "Eagle 1969", "Land on the Moon before the fuel is gone", ICON_LANDER, EMBLEM_ICON},
    {APP_HANSA, "Hansa 1392", "Trade the northern seas in a cog", ICON_COG, EMBLEM_ICON},
    {APP_WAGON, "Wagon West 1848", "Two thousand miles to Oregon", ICON_WAGON, EMBLEM_ICON},
    {APP_ODYSSEY, "Odyssey 1970", "Bring Apollo 13 home", ICON_CAPSULE, EMBLEM_ICON},
    {APP_SOUTHSEA, "South Sea 1720", "Ride the Bubble, and get out in time", ICON_BUBBLE, EMBLEM_ICON},
    {APP_GINGER, "Ginger Beer 1851", "A stall at the Great Exhibition", ICON_BOTTLE, EMBLEM_ICON},
    {APP_LIFELINE, "Lifeline 1808", "Fire a rope to a ship in the surf", ICON_MORTAR, EMBLEM_ICON},
    {APP_FIRE, "Great Fire 1666", "Save what you can of London", ICON_FIRE, EMBLEM_ICON},
    {APP_WIRELESS, "Wireless 1912", "Read Morse off the key", ICON_WIRELESS, EMBLEM_ICON},
    // Deduction and puzzles
    {APP_LABYRINTH, "The Labyrinth", "Hunt the Minotaur in the dark", ICON_LABYRINTH, EMBLEM_ICON},
    {APP_DIG, "Dig 1922", "Find the lost tomb in the Valley", ICON_DIG, EMBLEM_ICON},
    {APP_RUTHERFORD, "Rutherford 1911", "Find the atoms by what bounces off", ICON_ATOM, EMBLEM_ICON},
    {APP_CIPHER, "Cipher 1586", "Unpick a line of secret writing", ICON_QUILL, EMBLEM_ICON},
    {APP_CREVASSE, "Crevasse 1911", "Flag the crevasses, cross the ice", ICON_GAMES, EMBLEM_FLAG},
    {APP_MOSAIC, "Mosaic 79", "Lay a floor from the mason's tally", ICON_MOSAIC, EMBLEM_ICON},
    {APP_NUMBERPLACE, "Number Place", "Sudoku, as it first appeared in 1979", ICON_GAMES, EMBLEM_GRID},
    {APP_WORDSEARCH, "Word Search", "Ring the words hidden in the grid", ICON_GAMES, EMBLEM_WORDS},
    {APP_LAMPS, "Lamplighter 1807", "Light every lamp in Pall Mall", ICON_LAMP, EMBLEM_ICON},
    // Boards, cards and dice
    {APP_REVERSI, "Reversi 1883", "Outflank the reader, disc by disc", ICON_REVERSI, EMBLEM_ICON},
    {APP_MISTRESS, "The Captain's Mistress", "Four in a row, against the reader", ICON_FOUR, EMBLEM_ICON},
    {APP_MENACE, "MENACE 1961", "Teach matchboxes noughts and crosses", ICON_MATCHBOX, EMBLEM_ICON},
    {APP_PEGS, "Peg Solitaire 1697", "Jump the pegs down to one", ICON_PEGS, EMBLEM_ICON},
    {APP_FIFTEEN, "Fifteen 1880", "Slide the tiles into order", ICON_FIFTEEN, EMBLEM_ICON},
    {APP_KLONDIKE, "Klondike 1897", "Patience in a gold-rush cabin", ICON_GAMES, EMBLEM_CARDS},
    {APP_NINEHOLES, "Nine Holes", "Golf patience: a round of nine deals", ICON_GOLF, EMBLEM_ICON},
    {APP_RIVERBOAT, "Riverboat 1857", "Vingt-et-un down the Mississippi", ICON_CARDS, EMBLEM_ICON},
    {APP_YACHT, "Yacht 1938", "Five dice and twelve boxes", ICON_DICE, EMBLEM_ICON},
    {APP_SHUTBOX, "Shut the Box", "Dice, nine tiles and an old pub game", ICON_SHUTBOX, EMBLEM_ICON},
};
constexpr int kGameCount = sizeof(kGames) / sizeof(kGames[0]);
constexpr int kRowY = HEADER_H + 4;
constexpr int kRowH = 92;
constexpr int kEmblem = 54;
constexpr int kPerPage = 8;
constexpr int kPages = (kGameCount + kPerPage - 1) / kPerPage;

// The list is rebuilt each time a game is closed, so the page lives here.
int s_page = 0;

void drawEmblem(const GameEntry& g, int x, int y) {
    const int s = kEmblem;
    switch (g.emblem) {
        case EMBLEM_ICON:
            icon(g.icon, x, y, s);
            break;
        case EMBLEM_WORDS: {
            strokeRoundRect(x + 2, y + 2, s - 4, s - 4, 8, 3, BLACK);
            line(x + 15, y + s - 15, x + s - 15, y + 15, 16, BLACK);
            line(x + 15, y + s - 15, x + s - 15, y + 15, 10, LIGHT);
            fillCircle(x + 15, y + s - 15, 6, BLACK);
            break;
        }
        case EMBLEM_GRID: {
            int c = (s - 6) / 3;
            fillRect(x + 3 + c, y + 3, c, c, BLACK);
            fillRect(x + 3 + 2 * c, y + 3 + 2 * c, c, c, BLACK);
            fillRect(x + 3, y + 3 + c, c, c, DARK);
            for (int i = 1; i < 3; i++) {
                fillRect(x + 3 + i * c, y + 3, 2, 3 * c, BLACK);
                fillRect(x + 3, y + 3 + i * c, 3 * c, 2, BLACK);
            }
            strokeRoundRect(x + 2, y + 2, s - 4, s - 4, 4, 3, BLACK);
            break;
        }
        case EMBLEM_FLAG: {
            GameKit::fillTriangle(x, y + s - 4, x + s, y + s - 4, x + s / 2, y + s - 20, LIGHT);
            line(x + s / 2 - 6, y + s - 6, x + s / 2 + 2, y + s - 14, 3, BLACK);
            GameKit::pennant(x + s / 2 - 4, y + s - 14, 40);
            break;
        }
        case EMBLEM_CARDS: {
            fillRoundRect(x + 2, y + 2, 34, 46, 5, WHITE);
            strokeRoundRect(x + 2, y + 2, 34, 46, 5, 2, BLACK);
            fillRoundRect(x + 18, y + 8, 34, 46, 5, WHITE);
            strokeRoundRect(x + 18, y + 8, 34, 46, 5, 2, BLACK);
            GameKit::suit(0, x + 35, y + 31, 22);
            break;
        }
    }
}

} // namespace

void GamesApp::draw() {
    if (s_page >= kPages) s_page = 0;
    UIFramework::performQuickFullScreenDraw(framebuffer, []() {
        header("Games", true);
        for (int row = 0; row < kPerPage; ++row) {
            int i = s_page * kPerPage + row;
            if (i >= kGameCount) break;
            int y = kRowY + row * kRowH;
            drawEmblem(kGames[i], MARGIN, y + 18);
            text(ellipsize(kGames[i].title, W - 146, FONT_BODY, true), MARGIN + 74, y + 10, FONT_BODY, BLACK, true);
            text(ellipsize(kGames[i].blurb, W - 146, FONT_BODY - 2), MARGIN + 74, y + 48, FONT_BODY - 2, DARK);
            chevronRight(W - MARGIN - 10, y + 44, 20, DARK);
            hRule(y + kRowH - 1);
        }
        GameKit::pageFooter(s_page, kPages);
    });
}

void GamesApp::handleTouch(int x, int y) {
    int step = GameKit::hitPageFooter(x, y, s_page, kPages);
    if (step) {
        s_page += step;
        draw();
        return;
    }
    if (y < kRowY || y >= kRowY + kPerPage * kRowH) return;
    int i = s_page * kPerPage + (y - kRowY) / kRowH;
    if (i < 0 || i >= kGameCount) return;
    Launcher::getInstance().requestLaunch(kGames[i].app, APP_GAMES);
}
