#pragma once

// Rules and models for the third batch of games. As with GameModels.h this
// is plain C++ with no drawing, checked and balanced on the host by
// tools/test_game_rules.cpp. Every model lists its saved fields in io().

#include "GameModels.h"
#include <cstdint>
#include <cstdlib>
#include <string>

namespace Games {

// ---------------------------------------------------------------------------
// Wagon West 1848 (The Oregon Trail)
// ---------------------------------------------------------------------------
// Two thousand miles from Independence, Missouri to Oregon City, a week at a
// time: how hard to drive, how much to eat, when to hunt and rest, how to
// cross the rivers and what to buy at the forts, before the snow comes.

struct Trail {
    enum { GOAL = 2000, PEOPLE = 5, LEVELS = 3, STOPS = 11, LAST_WEEK = 28, FERRY_FARE = 12 };
    enum Phase { ROAD = 0, RIVER, FORT, OVER };
    enum End { NONE = 0, ARRIVED, PERISHED, STRANDED, SNOWED };
    enum Action { STEADY = 0, HARD, HUNT, REST };
    enum Rations { FILLING = 0, MEAGRE, BARE };
    enum Crossing { FORD = 0, FLOAT, FERRY, WAIT };
    enum Goods { FOOD = 0, OX, PART, AMMO };
    enum Event { QUIET = 0, SICKNESS, WHEEL_MENDED, WHEEL_LOST, OX_LOST, THIEF, GOOD_GRASS, SNOW };
    enum Mishap { SAFE = 0, SWAMPED };
    enum StopKind { STOP_RIVER = 0, STOP_FORT, STOP_MARK };

    int level = 0;
    int week = 0;
    int miles = 0;
    int people = PEOPLE;
    int health = 90;
    int food = 1000;   // pounds
    int oxen = 6;
    int parts = 2;     // spare wheels, axles and tongues
    int ammo = 6;      // boxes: one hunt each
    int cash = 200;    // dollars
    int rations = FILLING;
    int phase = ROAD;
    int end = NONE;
    int stop = 0;      // the next river, fort or landmark ahead
    int depth = 3;     // feet of water at the river now being crossed
    int carry = 0;     // miles of a week cut short at a stop, made up afterwards
    // The last week, for the log.
    int made = 0, shot = 0, event = QUIET, eventN = 0, died = 0;
    bool starved = false;
    int mishap = SAFE, lostFood = 0, lostOx = 0, drowned = 0;
    bool reached = false;  // came up to a river, fort or landmark this week

    static int stopMile(int stop);
    static int stopKind(int stop);
    static int startCash(int level);
    static int price(int goods, int fort);  // dollars: 100 lb of food, one ox, one part, one box

    void start(int level, Random& rng);
    int fort() const;                 // forts passed so far count westward: 0..5
    int eats() const;                 // pounds a week on the present rations
    int milesFor(int action) const;   // roughly, in ordinary weather
    bool can(int action) const;
    void travel(int action, Random& rng);
    int fordRisk() const;             // percent
    int floatRisk() const;
    bool canCross(int how) const;
    void cross(int how, Random& rng);
    bool canBuy(int goods) const;
    void buy(int goods);
    void restAtFort(Random& rng);
    void leaveFort();
    void setRations(int r) { rations = clampInt(r, FILLING, BARE); }
    int score() const;

    template <class A>
    void io(A& a) {
        a.ranged(level, 0, LEVELS - 1);
        a.ranged(week, 0, 200);
        a.ranged(miles, 0, GOAL);
        a.ranged(people, 0, PEOPLE);
        a.ranged(health, -100, 100);
        a.ranged(food, 0, 100000);
        a.ranged(oxen, 0, 100);
        a.ranged(parts, 0, 100);
        a.ranged(ammo, 0, 1000);
        a.ranged(cash, 0, 100000);
        a.ranged(rations, FILLING, BARE);
        a.ranged(phase, ROAD, OVER);
        a.ranged(end, NONE, SNOWED);
        a.ranged(stop, 0, STOPS);
        a.ranged(depth, 0, 20);
        a.ranged(carry, 0, 80);
        a.ranged(made, 0, 1000);
        a.ranged(shot, 0, 10000);
        a.ranged(event, QUIET, SNOW);
        a.ranged(eventN, 0, 10000);
        a.ranged(died, 0, PEOPLE);
        a(starved);
        a.ranged(mishap, SAFE, SWAMPED);
        a.ranged(lostFood, 0, 100000);
        a.ranged(lostOx, 0, 100);
        a.ranged(drowned, 0, PEOPLE);
        a(reached);
        // Past the last fort there is no stop ahead, only the goal; a river or a fort needs one.
        if (!a.writing() && (phase == RIVER || phase == FORT) && stop >= STOPS) a.fail();
    }

private:
    void endWeek(int healthChange, Random& rng);
    void lose(int n);
    void arrive(Random& rng);
    void checkEnd();
};

// ---------------------------------------------------------------------------
// Odyssey 1970 (Apollo 13)
// ---------------------------------------------------------------------------
// The oxygen tank has gone and the command module is dead. Bring three men
// home in the lunar module on what is left of its batteries and water.

struct Odyssey {
    enum { WATCHES = 10, RESERVE = 250 };
    enum Power { MINIMUM = 0, REDUCED, FULL };  // not LOW: Arduino defines that
    enum Task { SLEEP = 0, MAILBOX, CORRECT, FAST_RETURN };
    enum End { NONE = 0, SPLASHDOWN, DEAD_SHIP, DRY, SUFFOCATED, EXHAUSTED, MISSED, CHECKLIST };

    int watch = 0;        // eight-hour watches since the accident
    int watches = WATCHES;  // watches to the edge of the atmosphere
    int power = 1900;     // ampere-hours left in the lunar module
    int water = 190;      // pounds of cooling and drinking water
    int co2 = 0;
    int crew = 85;        // how fit the three of them are to work
    int error = 2;        // how far off the entry corridor (0 is dead centre)
    bool mailbox = false;
    bool burned = false;  // the fast-return burn has been made
    int end = NONE;
    // The last watch, for the log.
    int lastPower = REDUCED, lastTask = SLEEP;
    bool taskWorked = false;
    int drift = 0;

    static int amps(int mode);         // ampere-hours a watch
    static int waterFor(int mode);
    static int crewFor(int mode);
    static int sleepFor(int mode);

    void start(Random& rng);
    bool can(int task) const;
    int correctChance(int mode) const;  // percent
    int checklistRisk() const;          // percent, at the present fitness
    void stand(int mode, int task, Random& rng);
    int score() const;

    template <class A>
    void io(A& a) {
        a.ranged(watch, 0, WATCHES);
        a.ranged(watches, WATCHES - 1, WATCHES);
        a.ranged(power, -1000, 5000);
        a.ranged(water, -1000, 1000);
        a.ranged(co2, 0, 100);
        a.ranged(crew, -200, 100);
        a.ranged(error, -9, 9);
        a(mailbox);
        a(burned);
        a.ranged(end, NONE, CHECKLIST);
        a.ranged(lastPower, MINIMUM, FULL);
        a.ranged(lastTask, SLEEP, FAST_RETURN);
        a(taskWorked);
        a.ranged(drift, -1, 1);
    }
};

// ---------------------------------------------------------------------------
// South Sea 1720
// ---------------------------------------------------------------------------
// A year of the South Sea Bubble, a fortnight at a time. The stock climbs
// and climbs; some time in the summer or autumn it will not.

struct Bubble {
    enum { TURNS = 24, LOT = 5, LOAN = 500, START = 1000 };
    // Far beyond anything play can reach; they keep every sum inside an int.
    enum { MAX_PRICE = 20000, MAX_SHARES = 20000, MAX_CASH = 100000000 };
    enum Rumour { CALM = 0, BULL_1, BULL_2, BULL_3, BULL_4, WARN_1, WARN_2, WARN_3, WARN_4, CRASH_1, CRASH_2, RUMOURS };

    int turn = 0;
    int price = 130;
    int before = 130;  // the price a fortnight ago
    int cash = START;
    int shares = 0;
    int debt = 0;
    int crashTurn = 16;  // the fortnight it breaks (never shown)
    int rumour = CALM;
    bool soldUp = false;  // the bank sold your shares to cover the loan
    bool over = false;

    void start(Random& rng);
    int worth() const { return cash + shares * price - debt; }
    bool crashed() const { return turn >= crashTurn; }
    int canBuy() const { return price > 0 ? cash / price : 0; }
    int buy(int n);
    int sell(int n);
    bool canBorrow() const;
    void borrow();
    void repay();
    void next(Random& rng);

    template <class A>
    void io(A& a) {
        a.ranged(turn, 0, TURNS);
        a.ranged(price, 1, MAX_PRICE);
        a.ranged(before, 1, MAX_PRICE);
        a.ranged(cash, -MAX_CASH, MAX_CASH);
        a.ranged(shares, 0, MAX_SHARES);
        a.ranged(debt, 0, 10000000);
        a.ranged(crashTurn, 1, TURNS);
        a.ranged(rumour, CALM, RUMOURS - 1);
        a(soldUp);
        a(over);
        // The year is over once its last fortnight has been played.
        if (!a.writing() && turn >= TURNS && !over) a.fail();
    }
};

// ---------------------------------------------------------------------------
// Ginger Beer 1851
// ---------------------------------------------------------------------------
// A refreshment stall outside the Great Exhibition for a fortnight: how
// much to brew, what to charge and how many sandwich-board men to hire,
// with one eye on the sky and one on who can afford to come today.

struct Stall {
    enum { DAYS = 12, MAX_PRICE = 6, MAX_BOARDS = 3, BOARD_COST = 6 };
    enum Weather { HOT = 0, FAIR, DULL, RAIN };
    enum Crowd { SHILLING = 0, HALF_CROWN, FIVE_SHILLING };
    enum Event { ORDINARY = 0, QUEEN, THUNDER };

    int day = 0;
    int cash = 120;  // pence
    int kept = 0;    // bottles left over from yesterday
    int forecast = FAIR;
    int event = ORDINARY;  // known in the morning if it is the Queen
    // The day's plan.
    int dozens = 5, price = 2, boards = 0;
    // Yesterday.
    int weather = FAIR, wanted = 0, sold = 0, takings = 0, spent = 0, spoiled = 0, lastEvent = ORDINARY;
    bool over = false;

    static int crowdOn(int day);
    void start(Random& rng);
    int crowd() const { return crowdOn(day); }
    int dozenCost() const;
    int cost() const { return dozens * dozenCost() + boards * BOARD_COST; }
    int stock() const { return kept + dozens * 12; }
    void adjustDozens(int d);
    void adjustPrice(int d);
    void adjustBoards(int d);
    void open(Random& rng);

    template <class A>
    void io(A& a) {
        a.ranged(day, 0, DAYS);
        a.ranged(cash, 0, 100000000);
        a.ranged(kept, 0, 1000000);
        a.ranged(forecast, HOT, RAIN);
        a.ranged(event, ORDINARY, THUNDER);
        a.ranged(dozens, 0, 100000);
        a.ranged(price, 1, MAX_PRICE);
        a.ranged(boards, 0, MAX_BOARDS);
        a.ranged(weather, HOT, RAIN);
        a.ranged(wanted, 0, 10000000);
        a.ranged(sold, 0, 10000000);
        a.ranged(takings, 0, 100000000);
        a.ranged(spent, 0, 100000000);
        a.ranged(spoiled, 0, 1000000);
        a.ranged(lastEvent, ORDINARY, THUNDER);
        a(over);
    }

private:
    void clampPlan();
    void morning(Random& rng);
};

// ---------------------------------------------------------------------------
// Lifeline 1808
// ---------------------------------------------------------------------------
// Captain Manby's mortar throws a line from the beach to a ship aground in
// the surf. Choose the elevation and the charge, watch where the shot
// falls, and correct, before she breaks up.

struct Mortar {
    enum { WRECKS = 5, SHOTS = 6, MIN_ELEV = 25, MAX_ELEV = 45, MIN_CHARGE = 4, MAX_CHARGE = 16, REACH = 10 };
    enum Phase { AIMING = 0, RESCUED, BROKEN, OVER };

    int wreck = 0;
    int distance = 250;  // yards to the wreck
    int wind = 2;        // the gale in the gunner's face
    int powder = 100;    // percent: how well this cask burns (never shown)
    int aboard = 12;     // souls still on the wreck
    int shots = 0;
    int elevation = 35, charge = 9;
    int fell[SHOTS] = {0, 0, 0, 0, 0, 0};  // where each shot came down, in yards from the gun
    int washed = 0;      // lost overboard after the last miss
    int saved = 0, lost = 0;
    int phase = AIMING;

    void start(Random& rng);
    void adjustElevation(int d) { elevation = clampInt(elevation + d, MIN_ELEV, MAX_ELEV); }
    void adjustCharge(int d) { charge = clampInt(charge + d, MIN_CHARGE, MAX_CHARGE); }
    static int stillAirRange(int elevation, int charge);  // dry powder, no wind
    void fire(Random& rng);
    void next(Random& rng);

    template <class A>
    void io(A& a) {
        a.ranged(wreck, 0, WRECKS - 1);
        a.ranged(distance, 0, 1000);
        a.ranged(wind, 0, 5);
        a.ranged(powder, 50, 150);
        a.ranged(aboard, 0, 1000);
        a.ranged(shots, 0, SHOTS);
        a.ranged(elevation, MIN_ELEV, MAX_ELEV);
        a.ranged(charge, MIN_CHARGE, MAX_CHARGE);
        for (int i = 0; i < SHOTS; i++) a.ranged(fell[i], 0, 2000);
        a.ranged(washed, 0, 1000);
        a.ranged(saved, 0, 100000);
        a.ranged(lost, 0, 100000);
        a.ranged(phase, AIMING, OVER);
        // Still aiming means there is a shot left to fire.
        if (!a.writing() && phase == AIMING && shots >= SHOTS) a.fail();
    }

private:
    void newWreck(Random& rng);
};

// ---------------------------------------------------------------------------
// Great Fire 1666
// ---------------------------------------------------------------------------
// London, a block at a time. The fire spreads with the wind; pull houses
// down ahead of it, or soak them, and save what can be saved.

struct Fire {
    enum { W = 8, H = 9, CELLS = W * H, LANDMARKS = 4, LANDMARK_WORTH = 4 };
    enum : uint8_t { STANDING = 0, ALIGHT, BLAZING, ASH, GAP };
    enum Wind { WEST = 0, NORTH, EAST, SOUTH, CALM };  // the way the fire is blown

    uint8_t cell[CELLS];
    uint8_t wet[CELLS];  // turns of soaking left
    int turn = 0;
    int wind = WEST;
    int actions = 3;
    bool veered = false;  // the wind changed at the end of the last turn
    int caught = 0;       // blocks that took fire in the last turn

    Fire();
    static int landmark(int i);  // the cell of each: St Paul's, Guildhall, the Exchange, the Tower
    static int isLandmark(int cell);  // index, or -1
    static int actionsOn(int turn);

    void start(Random& rng);
    bool canPull(int c) const { return actions > 0 && c >= 0 && c < CELLS && cell[c] == STANDING; }
    bool canSoak(int c) const { return canPull(c) && wet[c] == 0; }
    bool pull(int c);
    bool soak(int c);
    int spreadChance(int from, int to) const;  // percent
    void pass(Random& rng);
    int burning() const;
    int standing() const;
    bool over() const { return burning() == 0; }
    int score() const;

    template <class A>
    void io(A& a) {
        for (int i = 0; i < CELLS; i++) {
            int v = cell[i], w = wet[i];
            a.ranged(v, STANDING, GAP);
            a.ranged(w, 0, 9);
            cell[i] = (uint8_t)v;
            wet[i] = (uint8_t)w;
        }
        a.ranged(turn, 0, 1000);
        a.ranged(wind, WEST, CALM);
        a.ranged(actions, 0, 9);
        a(veered);
        a.ranged(caught, 0, CELLS);
    }
};

// ---------------------------------------------------------------------------
// Wireless 1912
// ---------------------------------------------------------------------------
// A Marconi operator's watch: read five messages off the key, a letter at
// a time.

struct Morse {
    enum { LEVELS = 3, MESSAGES = 5, MAX_LEN = 30, STRIKES = 3 };
    enum Phase { RECEIVING = 0, MESSAGE_DONE, OVER };

    int level = 0;
    int message = 0;
    int pos = 0;
    int strikes = 0;   // mistakes in this message
    int right = 0, wrong = 0, garbled = 0;
    int phase = RECEIVING;
    bool slip = false;  // the last key pressed was wrong
    char text[MAX_LEN + 1];
    uint8_t used[MESSAGES];  // which messages of the level have been sent

    Morse();
    static const char* code(char c);  // ".-" for 'A', and so on; "" if it has none
    static int messageCount(int level);
    static const char* messageText(int level, int index);
    static const char* alphabet(int level);  // the characters a level can send

    void start(int level, Random& rng);
    char wanted() const { return pos >= 0 && pos < MAX_LEN ? text[pos] : 0; }
    bool key(char c);       // true if it was the right one
    void next(Random& rng);  // after a message
    int accuracy() const { return right + wrong > 0 ? right * 100 / (right + wrong) : 0; }

    template <class A>
    void io(A& a) {
        a.ranged(level, 0, LEVELS - 1);
        a.ranged(message, 0, MESSAGES - 1);
        a.ranged(pos, 0, MAX_LEN);
        a.ranged(strikes, 0, STRIKES);
        a.ranged(right, 0, 100000);
        a.ranged(wrong, 0, 100000);
        a.ranged(garbled, 0, MESSAGES);
        a.ranged(phase, RECEIVING, OVER);
        a(slip);
        std::string s(text);
        a(s);
        if (!a.writing()) {
            if (s.size() > MAX_LEN) {
                a.fail();
            } else {
                for (size_t i = 0; i < s.size(); i++)
                    if (s[i] != ' ' && !*code(s[i])) a.fail();
                if (a.ok()) {
                    for (int i = 0; i <= MAX_LEN; i++) text[i] = i < (int)s.size() ? s[(size_t)i] : 0;
                    if (phase == RECEIVING && (pos >= (int)s.size() || text[pos] == ' ')) a.fail();
                }
            }
        }
        for (int i = 0; i < MESSAGES; i++) {
            int v = used[i];
            a.ranged(v, 0, 255);
            used[i] = (uint8_t)v;
        }
    }

private:
    void load(Random& rng);
    void skipSpaces();
};

// ---------------------------------------------------------------------------
// Rutherford 1911 (Black Box)
// ---------------------------------------------------------------------------
// Atoms hidden in a square of foil. Fire particles in from the edge and
// see where each comes out, if it does; from that, say where the atoms are.

struct BlackBox {
    enum { N = 8, CELLS = N * N, PORTS = 4 * N, LEVELS = 2, MAX_ATOMS = 5 };
    enum : int8_t { UNUSED = -1, HIT = -2, REFLECT = -3 };  // otherwise the port it left by

    int level = 0;
    int atoms = 4;
    bool atom[CELLS];
    bool mark[CELLS];
    int8_t result[PORTS];
    int8_t label[PORTS];  // the number shared by the two ends of a deflected path
    int rays = 0, paths = 0;
    bool declared = false;

    BlackBox();
    void start(int level, Random& rng);
    // A port's square just outside the foil, and the way a particle enters from it.
    static void port(int p, int& x, int& y, int& dx, int& dy);
    static int portAt(int x, int y);  // the port at an outside square, or -1
    int trace(int p) const;
    bool fire(int p);
    void toggle(int cell);
    int marks() const;
    bool declare();
    int wrong() const;  // marks that are not atoms
    int points() const;  // rays, plus five for each wrong mark once declared

    template <class A>
    void io(A& a) {
        a.ranged(level, 0, LEVELS - 1);
        a.ranged(atoms, 1, MAX_ATOMS);
        a(atom);
        a(mark);
        for (int i = 0; i < PORTS; i++) {
            int r = result[i], l = label[i];
            a.ranged(r, REFLECT, PORTS - 1);
            a.ranged(l, 0, PORTS);
            result[i] = (int8_t)r;
            label[i] = (int8_t)l;
        }
        a.ranged(rays, 0, PORTS);
        a.ranged(paths, 0, PORTS);
        a(declared);
    }
};

// ---------------------------------------------------------------------------
// Cipher 1586 (cryptograms)
// ---------------------------------------------------------------------------
// A line of English with every letter swapped for another. Find the key.

struct Cryptogram {
    enum { NONE = 0xFF };

    int quote = 0;
    uint8_t key[26];    // plain letter -> cipher letter
    uint8_t guess[26];  // cipher letter -> the plain letter guessed, or NONE
    bool given[26];     // cipher letters filled in as hints
    int hints = 0;
    bool solved = false;

    Cryptogram();
    static int quoteCount();
    static const char* text(int quote);    // capitals, spaces and punctuation
    static const char* author(int quote);

    void start(int quote, Random& rng);
    char cipher(char plain) const;  // letters only; other characters come back unchanged
    int plainFor(int cipherLetter) const;  // what that cipher letter really stands for
    bool used(int cipherLetter) const;     // does it occur in this line
    void assign(int cipherLetter, int plainLetter);  // NONE clears
    bool hint(Random& rng);
    int left() const;  // letters of the line not yet right

    template <class A>
    void io(A& a) {
        a.ranged(quote, 0, quoteCount() - 1);
        bool seen[26] = {false};
        for (int i = 0; i < 26; i++) {
            int v = key[i];
            a.ranged(v, 0, 25);
            key[i] = (uint8_t)v;
            if (a.ok()) {
                if (seen[v]) a.fail();
                seen[v] = true;
            }
        }
        for (int i = 0; i < 26; i++) {
            int v = guess[i] == NONE ? -1 : guess[i];
            a.ranged(v, -1, 25);
            guess[i] = v < 0 ? (uint8_t)NONE : (uint8_t)v;
        }
        a(given);
        a.ranged(hints, 0, 26);
        a(solved);
    }
};

// ---------------------------------------------------------------------------
// Mosaic 79 (nonograms)
// ---------------------------------------------------------------------------
// A square of floor, and for every row and column the lengths of its runs
// of dark tiles. Every puzzle can be finished by reasoning line by line.

struct Nonogram {
    enum { MAX = 10, CELLS = MAX * MAX, LEVELS = 3, MAX_RUNS = (MAX + 1) / 2 };
    enum : uint8_t { OPEN = 0, TILE = 1, BARE = 2 };

    int side = 6;
    bool picture[CELLS];
    uint8_t cell[CELLS];

    Nonogram();
    static int sideFor(int level);
    // Deterministic for a seed. Returns false if it had to settle for a
    // picture the line-by-line solver could not finish.
    bool generate(int level, Random& rng);
    int at(int row, int col) const { return row * MAX + col; }
    // The clue for a row (or column): the runs of tiles in the picture.
    int clue(bool isRow, int index, int* runs) const;
    // The runs as the player has laid them.
    int laid(bool isRow, int index, int* runs) const;
    bool lineDone(bool isRow, int index) const;
    void set(int row, int col, int v);
    bool solved() const;
    // Can the clues alone be solved a line at a time?
    bool logical() const;

    template <class A>
    void io(A& a) {
        a.ranged(side, 4, MAX);
        a(picture);
        for (int i = 0; i < CELLS; i++) {
            int v = cell[i];
            a.ranged(v, OPEN, BARE);
            cell[i] = (uint8_t)v;
        }
    }
};

// ---------------------------------------------------------------------------
// Lamplighter 1807 (Lights Out)
// ---------------------------------------------------------------------------

struct Lamps {
    enum { MAX = 5, CELLS = MAX * MAX, LEVELS = 3 };

    int level = 0;
    int side = 4;
    bool lit[CELLS];
    int presses = 0;
    int par = 4;  // the number of taps it was set with

    Lamps();
    void start(int level, Random& rng);
    void press(int row, int col);
    int dark() const;
    bool solved() const { return dark() == 0; }

    template <class A>
    void io(A& a) {
        a.ranged(level, 0, LEVELS - 1);
        a.ranged(side, 3, MAX);
        a(lit);
        a.ranged(presses, 0, 1000000);
        a.ranged(par, 1, CELLS);
    }
};

// ---------------------------------------------------------------------------
// The Captain's Mistress (four in a row)
// ---------------------------------------------------------------------------

struct FourRow {
    enum { W = 7, H = 6, CELLS = W * H, LEVELS = 3 };
    enum { EMPTY = 0, YOU = 1, READER = 2, DRAWN = 3 };

    uint8_t cell[CELLS];  // row 0 at the top
    int turn = YOU;
    int last = -1;
    int winner = EMPTY;
    int line[4] = {-1, -1, -1, -1};  // the winning four

    FourRow();
    void start();
    int height(int col) const;  // discs in the column
    bool canDrop(int col) const { return winner == EMPTY && col >= 0 && col < W && height(col) < H; }
    bool drop(int col);
    int bestMove(int level, Random& rng) const;

    template <class A>
    void io(A& a) {
        for (int i = 0; i < CELLS; i++) {
            int v = cell[i];
            a.ranged(v, EMPTY, READER);
            cell[i] = (uint8_t)v;
        }
        a.ranged(turn, YOU, READER);
        a.ranged(last, -1, CELLS - 1);
        a.ranged(winner, EMPTY, DRAWN);
        for (int i = 0; i < 4; i++) a.ranged(line[i], -1, CELLS - 1);
        // Discs rest on the bottom or on other discs.
        if (!a.writing()) {
            for (int c = 0; c < W && a.ok(); c++) {
                bool gap = false;
                for (int r = H - 1; r >= 0; r--) {
                    if (cell[r * W + c] == EMPTY) gap = true;
                    else if (gap) a.fail();
                }
            }
            // A game still going is waiting for the player, and has room for a disc.
            if (winner == EMPTY) {
                int discs = 0;
                for (int i = 0; i < CELLS; i++) discs += cell[i] != EMPTY ? 1 : 0;
                if (turn != YOU || discs >= CELLS) a.fail();
            }
        }
    }

private:
    int fourAt(int who, int* out) const;
    int evaluate(int who) const;
    int search(int who, int depth, int alpha, int beta);
};

// ---------------------------------------------------------------------------
// MENACE 1961
// ---------------------------------------------------------------------------
// Donald Michie's Matchbox Educable Noughts And Crosses Engine: a box of
// coloured beads for every position it can meet. It plays the move whose
// bead it draws; beads are added to the boxes it used when it wins or
// draws and taken away when it loses. So it learns.

struct Menace {
    enum { MAX_BOXES = 320, HISTORY = 48 };
    enum { EMPTY = 0, MACHINE = 1, YOU = 2 };
    enum Result { PLAYING = 0, MACHINE_WON, YOU_WON, DRAWN };

    struct Box {
        uint16_t code;      // the position, in its standard orientation
        uint8_t beads[9];
    };

    Box box[MAX_BOXES];
    int boxes = 0;
    uint8_t board[9];
    int result = PLAYING;
    int line[3] = {-1, -1, -1};
    // The boxes opened in this game and the bead drawn from each.
    int usedBox[5], usedBead[5], used = 0;
    int shown[9];        // the beads in the box last opened, as they lay on the board (-1: not a move)
    int games = 0, machineWins = 0, yourWins = 0, draws = 0;
    uint8_t history[HISTORY];  // the last results, oldest first
    int historyN = 0;
    int change = 0;      // beads added or removed after the last game

    Menace();
    void forgetAll();              // empty every matchbox
    void newGame(Random& rng);     // the machine moves first
    bool play(int cell, Random& rng);
    int beadsLeft() const;         // beads in all the boxes
    bool begun() const;            // a game has been started (the board is not bare)

    template <class A>
    void io(A& a) {
        a.ranged(boxes, 0, MAX_BOXES);
        for (int i = 0; i < boxes && a.ok(); i++) {
            // One line a box: the position, then its nine bead counts.
            std::string s;
            if (a.writing()) {
                s = std::to_string(box[i].code);
                for (int b = 0; b < 9; b++) s += " " + std::to_string(box[i].beads[b]);
                a(s);
            } else {
                a(s);
                int v[10], n = 0;
                const char* p = s.c_str();
                while (*p && n < 10) {
                    char* end = nullptr;
                    long x = strtol(p, &end, 10);
                    if (end == p) break;
                    v[n++] = (int)x;
                    p = end;
                }
                if (n != 10 || v[0] < 0 || v[0] >= 19683) {
                    a.fail();
                } else {
                    box[i].code = (uint16_t)v[0];
                    for (int b = 0; b < 9; b++) {
                        if (v[b + 1] < 0 || v[b + 1] > 255) a.fail();
                        else box[i].beads[b] = (uint8_t)v[b + 1];
                    }
                }
            }
        }
        for (int i = 0; i < 9; i++) {
            int v = board[i];
            a.ranged(v, EMPTY, YOU);
            board[i] = (uint8_t)v;
        }
        a.ranged(result, PLAYING, DRAWN);
        for (int i = 0; i < 3; i++) a.ranged(line[i], -1, 8);
        a.ranged(used, 0, 5);
        for (int i = 0; i < 5; i++) {
            a.ranged(usedBox[i], 0, MAX_BOXES - 1);
            a.ranged(usedBead[i], 0, 8);
        }
        for (int i = 0; i < 9; i++) a.ranged(shown[i], -1, 255);
        a.ranged(games, 0, 100000000);
        a.ranged(machineWins, 0, 100000000);
        a.ranged(yourWins, 0, 100000000);
        a.ranged(draws, 0, 100000000);
        a.ranged(historyN, 0, HISTORY);
        for (int i = 0; i < HISTORY; i++) {
            int v = history[i];
            a.ranged(v, PLAYING, DRAWN);
            history[i] = (uint8_t)v;
        }
        a.ranged(change, -100, 100);
        if (!a.writing()) {
            for (int i = 0; i < used; i++)
                if (usedBox[i] >= boxes) a.fail();
            // A game still going is waiting for the player: the machine is
            // one move ahead, nobody has a line, and a square is free.
            // (An empty board is the state before the first game.)
            if (result == PLAYING) {
                int mine = 0, yours = 0;
                for (int i = 0; i < 9; i++) {
                    mine += board[i] == MACHINE ? 1 : 0;
                    yours += board[i] == YOU ? 1 : 0;
                }
                if (mine + yours > 0 && (mine != yours + 1 || mine + yours >= 9 || winnerOf(nullptr) != EMPTY)) a.fail();
            }
        }
    }

private:
    int findBox(const uint8_t* b, int& symmetry);
    void machineMove(Random& rng);
    void finish(int r);
    int winnerOf(int* out) const;
};

// ---------------------------------------------------------------------------
// Shut the Box
// ---------------------------------------------------------------------------

struct ShutBox {
    enum { TILES = 9, ROUNDS = 5 };
    enum Phase { ROLL = 0, CHOOSE, ROUND_OVER, OVER };

    bool shut[TILES];
    bool picked[TILES];
    int die[2] = {1, 1};
    int dice = 2;       // how many were thrown
    int round = 0;
    int total = 0;      // points against you so far
    int boxesShut = 0;
    int phase = ROLL;

    ShutBox();
    void start();
    int thrown() const { return dice == 2 ? die[0] + die[1] : die[0]; }
    bool mayThrowOne() const;  // 7, 8 and 9 are down
    void roll(bool one, Random& rng);
    bool possible(int sum) const;  // can the open tiles make it
    void pick(int tile);
    int pickedSum() const;
    bool confirm();
    int openSum() const;
    void nextRound();

    template <class A>
    void io(A& a) {
        a(shut);
        a(picked);
        a.ranged(die[0], 1, 6);
        a.ranged(die[1], 1, 6);
        a.ranged(dice, 1, 2);
        a.ranged(round, 0, ROUNDS - 1);
        a.ranged(total, 0, 100000);
        a.ranged(boxesShut, 0, ROUNDS);
        a.ranged(phase, ROLL, OVER);
        if (!a.writing()) {
            // Choosing means the throw can be made; throwing means a tile is still up.
            if (phase == CHOOSE && !possible(thrown())) a.fail();
            if (phase == ROLL && openSum() == 0) a.fail();
        }
    }
};

// ---------------------------------------------------------------------------
// Nine Holes (golf patience)
// ---------------------------------------------------------------------------

struct Golf {
    enum { COLS = 7, ROWS = 5, STOCK = 16, HOLES = 9, PAR = 4 };
    enum : uint8_t { NO_CARD = 0xFF };
    enum Phase { PLAYING = 0, HOLED, OVER };

    uint8_t col[COLS][ROWS];
    int height[COLS];
    uint8_t stock[STOCK];
    int stockN = 0;
    uint8_t waste = NO_CARD;
    int hole = 0;
    int strokes = 0;  // cards left on the holes already played
    int phase = PLAYING;

    Golf();
    static int rank(uint8_t c) { return c % 13; }  // 0 = ace ... 12 = king
    static int suit(uint8_t c) { return c / 13; }

    void start(Random& rng);
    bool fits(uint8_t card) const;  // one above or below the card showing, round the corner included
    bool canPlay(int column) const;
    bool play(int column);
    bool turn();       // a card from the stock
    int left() const;  // cards still on the table
    bool dealt() const { return waste != NO_CARD || stockN > 0 || left() > 0; }
    bool stuck() const;
    void finishHole();  // count the cards left
    void nextHole(Random& rng);

    template <class A>
    void io(A& a) {
        for (int c = 0; c < COLS; c++) {
            a.ranged(height[c], 0, ROWS);
            for (int r = 0; r < ROWS; r++) {
                int v = col[c][r] == NO_CARD ? 52 : col[c][r];
                a.ranged(v, 0, 52);
                col[c][r] = v == 52 ? (uint8_t)NO_CARD : (uint8_t)v;
                if (!a.writing() && r < height[c] && v == 52) a.fail();
            }
        }
        a.ranged(stockN, 0, STOCK);
        for (int i = 0; i < STOCK; i++) {
            int v = stock[i];
            a.ranged(v, 0, 51);
            stock[i] = (uint8_t)v;
        }
        int w = waste == NO_CARD ? 52 : waste;
        a.ranged(w, 0, 52);
        waste = w == 52 ? (uint8_t)NO_CARD : (uint8_t)w;
        a.ranged(hole, 0, HOLES - 1);
        a.ranged(strokes, 0, 1000);
        a.ranged(phase, PLAYING, OVER);
        // A hole still being played has a card on the pile and a move left.
        // (Nothing dealt at all is the state before the first round.)
        if (!a.writing() && phase == PLAYING && dealt() && (waste == NO_CARD || left() == 0 || stuck())) a.fail();
    }

private:
    void deal(Random& rng);
};

} // namespace Games
