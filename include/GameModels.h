#pragma once

// Rules and models for the second batch of games (the ones built on
// GameShell). Like GameLogic.h this is plain C++ with no drawing and no
// Arduino dependencies, so tools/test_game_models.cpp can check the rules
// and balance the story games with a Monte Carlo model on the host.
//
// Every model lists its saved fields in io(), see GameArchive.h.

#include "GameLogic.h"
#include <cstdint>

namespace Games {

inline int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline bool chance(Random& r, int pct) { return r.below(100) < pct; }
inline int between(Random& r, int lo, int hi) { return lo + r.below(hi - lo + 1); }

// ---------------------------------------------------------------------------
// Channel Balloon 1785
// ---------------------------------------------------------------------------
// Dover to the French coast in a hydrogen balloon that leaks from the moment
// it leaves the ground. The wind differs with height and keeps shifting;
// sand, and then everything else in the car, buys height.

struct Balloon {
    enum { BANDS = 6, COAST = 42, ITEMS = 7, SAND = 6 };  // distances in half-miles
    enum Outcome { FLYING = 0, LANDED, DITCHED };
    enum Action { HOLD = 0, DROP_ONE, DROP_TWO, VALVE };
    enum { NOTHING = -1, SANDBAG = 100 };

    int alt = 3;       // 0 = the sea, 5 = as high as she will go
    int dist = 0;
    int turn = 0;      // ten-minute steps
    int sand = SAND;
    int items = ITEMS; // belongings still aboard; they go overboard in a fixed order
    int wind[BANDS] = {0, 1, 2, 2, 2, 2};  // half-miles a turn towards France
    int outcome = FLYING;
    // What the last turn did, for the log.
    int thrown[2] = {NOTHING, NOTHING};  // NOTHING, SANDBAG or an item index
    int drift = 0;     // bands gained (+) or lost (-) to the air itself
    int made = 0;      // half-miles made good

    void start(Random& rng);
    int lift() const { return sand + items; }
    bool can(int action) const;
    int sinkChance() const;  // percent chance of losing height this turn
    void step(int action, Random& rng);
    int score() const;

    template <class A>
    void io(A& a) {
        a.ranged(alt, 0, BANDS - 1);
        a.ranged(dist, 0, 200);
        a.ranged(turn, 0, 1000);
        a.ranged(sand, 0, SAND);
        a.ranged(items, 0, ITEMS);
        for (int i = 0; i < BANDS; i++) a.ranged(wind[i], -3, 8);
        a.ranged(outcome, FLYING, DITCHED);
        a(thrown);
        a(drift);
        a(made);
    }
};

// ---------------------------------------------------------------------------
// Summit 1924
// ---------------------------------------------------------------------------
// The third Everest expedition: work up the camps on the north side, get
// used to the height, and choose a day for the top before the monsoon.

struct Everest {
    enum { BASE = 0, CAMP3, CAMP4, CAMP5, CAMP6, CAMPS, STAGES = 4, SUMMIT_FT = 29002 };
    enum Weather { CLEAR = 0, WIND, STORM };
    enum Phase { CAMP = 0, RIDGE, OVER };
    enum End { NONE = 0, SUMMIT, WITHDREW, CARRIED, LOST };
    enum Action { CLIMB = 0, REST, DOWN, TO_BASE, ASSAULT, GO_ON, TURN_BACK };

    bool oxygen = false;
    int day = 0;          // 0-based
    int pos = BASE;
    int strength = 100;
    int accl = BASE;      // highest camp slept at
    int weather = CLEAR;
    int next = CLEAR;     // tomorrow's weather, already decided
    int forecast = CLEAR; // what the sky suggests for tomorrow (usually right)
    int monsoon = 22;     // the day the monsoon breaks
    int highest = 16500;  // feet
    int phase = CAMP;
    int end = NONE;
    int stage = 0;        // points passed above Camp VI on a summit day
    int hour = 6;
    bool topped = false;  // stood on the summit (whatever happened after)
    // What the last action did, for the log.
    int spent = 0;        // strength spent by day
    int night = 0;        // strength gained (+) or lost (-) overnight
    bool newHeight = false;
    bool benighted = false;
    bool stormTurned = false;
    bool cameDown = false;  // a summit day ended back at Camp VI

    static int campFeet(int camp);
    static int stageFeet(int stage);  // 0..STAGES-1

    void start(bool withOxygen, Random& rng);
    bool can(int action) const;
    int climbCost() const;               // to the next camp, today
    int nightGain(int camp) const;       // sleeping there tonight
    static int restGain(int camp);
    void legCost(int& lo, int& hi) const;  // the next leg of the ridge
    void act(int action, Random& rng);
    int score() const;

    template <class A>
    void io(A& a) {
        a(oxygen);
        a.ranged(day, 0, 60);
        a.ranged(pos, BASE, CAMP6);
        a.ranged(strength, -200, 100);
        a.ranged(accl, BASE, CAMP6);
        a.ranged(weather, CLEAR, STORM);
        a.ranged(next, CLEAR, STORM);
        a.ranged(forecast, CLEAR, STORM);
        a.ranged(monsoon, 1, 60);
        a.ranged(highest, 0, SUMMIT_FT);
        a.ranged(phase, CAMP, OVER);
        a.ranged(end, NONE, LOST);
        a.ranged(stage, 0, STAGES);
        a.ranged(hour, 0, 48);
        a(topped);
        a(spent);
        a(night);
        a(newHeight);
        a(benighted);
        a(stormTurned);
        a(cameDown);
        if (!a.writing() && phase == RIDGE && stage >= STAGES) a.fail();
    }

private:
    void endDay(Random& rng);
    void descend(Random& rng);
    void rollTomorrow(Random& rng);
};

// ---------------------------------------------------------------------------
// Ten Harvests (Hamurabi)
// ---------------------------------------------------------------------------
// Steward of a Sumerian city for ten years: trade land, feed the people,
// sow the fields, and see what the harvest, the rats and the plague leave.

struct Sumer {
    enum { YEARS = 10, RATION = 20, TILL = 10 };

    int year = 1;
    int people = 100;
    int grain = 2800;
    int land = 1000;
    int price = 20;  // bushels an acre, this year
    // Last year's report.
    int starved = 0, arrived = 5, yield = 3, harvest = 3000, rats = 200, plague = 0;
    // This year's plan.
    int planLand = 0;   // acres bought (+) or sold (-)
    int planFeed = 0;   // bushels
    int planPlant = 0;  // acres
    // Tally.
    int totalStarved = 0;
    int starvedPctSum = 0;
    bool deposed = false;
    bool over = false;

    void start(Random& rng);
    void defaultPlan();
    int grainLeft() const { return grain - planLand * price - planFeed - seed(planPlant); }
    static int seed(int acres) { return (acres + 1) / 2; }
    int landAfter() const { return land + planLand; }
    int fed() const { return planFeed / RATION; }
    // Each moves the plan by `d`, as far as the grain, land and hands allow.
    void adjustLand(int d);
    void adjustFeed(int d);
    void adjustPlant(int d);
    void commit(Random& rng);
    int acresPerHead() const { return people > 0 ? land / people : 0; }
    int avgStarvedPct() const;
    int rating() const;  // 0 disgrace ... 3 golden age
    int score() const;

    template <class A>
    void io(A& a) {
        // Bounds far beyond any reign, but small enough that the sums in
        // commit() and the plan cannot overflow.
        const int kPeople = 1000000, kLand = 1000000, kGrain = 100000000;
        a.ranged(year, 1, YEARS + 1);
        a.ranged(people, 0, kPeople);
        a.ranged(grain, 0, kGrain);
        a.ranged(land, 0, kLand);
        a.ranged(price, 1, 100);
        a.ranged(starved, 0, kPeople);
        a.ranged(arrived, 0, kPeople);
        a.ranged(yield, 0, 10);
        a.ranged(harvest, 0, kGrain);
        a.ranged(rats, 0, kGrain);
        a.ranged(plague, 0, kPeople);
        a.ranged(planLand, -kLand, kLand);
        a.ranged(planFeed, 0, kGrain);
        a.ranged(planPlant, 0, kLand);
        a.ranged(totalStarved, 0, 10 * kPeople);
        a.ranged(starvedPctSum, 0, 100 * (YEARS + 1));
        a(deposed);
        a(over);
    }

private:
    void clampPlan();
};

// ---------------------------------------------------------------------------
// Eagle 1969 (Lunar Lander)
// ---------------------------------------------------------------------------
// The last minutes of a powered descent: each turn choose how hard to burn.

struct Lander {
    enum { LEVELS = 3, THROTTLES = 6 };
    enum State { FLYING = 0, LANDED, HARD, CRASHED };

    int level = 0;
    float alt = 0;    // feet
    float vel = 0;    // feet per second, positive downwards
    float fuel = 0;   // throttle-seconds
    float time = 0;   // seconds since the start of the descent
    int state = FLYING;
    float impact = 0; // touchdown speed
    int burns = 0;

    static float startFuel(int level);
    void start(int level);
    float stepSeconds() const;  // turns get shorter near the ground
    // Where a turn at this throttle (0..5) would leave her.
    Lander after(int throttle) const;
    void burn(int throttle);
    bool perfect() const { return state == LANDED && impact <= 5.0f; }
    int score() const;

    template <class A>
    void io(A& a) {
        a.ranged(level, 0, LEVELS - 1);
        a(alt); a(vel); a(fuel); a(time);
        a.ranged(state, FLYING, CRASHED);
        a(impact);
        a(burns);
    }
};

// ---------------------------------------------------------------------------
// Hansa 1392
// ---------------------------------------------------------------------------
// One sailing season with a Hanseatic cog: buy where a thing is made, sell
// where it is wanted, and keep clear of the Victual Brothers.

struct Hansa {
    enum { PORTS = 5, GOODS = 5, WEEKS = 30, HOLD = 60, LOT = 10 };
    enum Port { LUBECK = 0, BERGEN, LONDON, BRUGES, NOVGOROD };
    enum Phase { IN_PORT = 0, PIRATES, OVER };
    enum Sea { QUIET = 0, STORM, FAIR_WIND, PAID, ESCAPED, CAUGHT, WON_FIGHT, LOST_FIGHT };
    enum Choice { PAY = 0, RUN, FIGHT };

    int port = LUBECK;
    int week = 0;  // weeks of the season gone
    int marks = 300;
    int hold[GOODS] = {0, 0, 0, 0, 0};
    int price[GOODS] = {0, 0, 0, 0, 0};  // here, today
    int shock[PORTS][GOODS];             // percent applied on the next call (100 = none)
    int glut[PORTS][GOODS];              // percent: what your own trading has done to each market
    int traded[GOODS] = {0, 0, 0, 0, 0}; // lasts sold (+) or bought (-) on this call
    int phase = IN_PORT;
    int dest = LUBECK;  // where she is bound while pirates are dealt with
    int rumourPort = -1, rumourGood = -1;  // "they say cloth is dear in Bergen"
    int newsGood = -1, newsPct = 100;      // a glut or dearth found on arrival
    int sea = QUIET, seaLoss = 0;          // the last passage
    int voyages = 0;

    Hansa();
    static int weeksBetween(int a, int b);
    static int basePrice(int good);
    static int usual(int port, int good);  // usual price there
    static int toll(int marks);

    void start(Random& rng);
    int cargo() const;
    int room() const { return HOLD - cargo(); }
    int buy(int good, int n);
    int sell(int good, int n);
    void sellAll();
    bool canSail(int to) const;
    bool canSailAnywhere() const;
    void sail(int to, Random& rng);
    void pirates(int choice, Random& rng);
    void layUp();
    int worth() const;

    template <class A>
    void io(A& a) {
        a.ranged(port, 0, PORTS - 1);
        a.ranged(week, 0, WEEKS + 10);
        a.ranged(marks, 0, 100000000);
        for (int g = 0; g < GOODS; g++) a.ranged(hold[g], 0, HOLD);
        for (int g = 0; g < GOODS; g++) a.ranged(price[g], 0, 100000);
        for (int p = 0; p < PORTS; p++)
            for (int g = 0; g < GOODS; g++) a.ranged(shock[p][g], 10, 400);
        for (int p = 0; p < PORTS; p++)
            for (int g = 0; g < GOODS; g++) a.ranged(glut[p][g], 10, 400);
        for (int g = 0; g < GOODS; g++) a.ranged(traded[g], -HOLD * 10, HOLD * 10);
        a.ranged(phase, IN_PORT, OVER);
        a.ranged(dest, 0, PORTS - 1);
        a.ranged(rumourPort, -1, PORTS - 1);
        a.ranged(rumourGood, -1, GOODS - 1);
        a.ranged(newsGood, -1, GOODS - 1);
        a.ranged(newsPct, 10, 400);
        a.ranged(sea, QUIET, LOST_FIGHT);
        a.ranged(seaLoss, 0, 100000000);
        a.ranged(voyages, 0, 1000);
    }

private:
    void leave(int weeks);
    void arrive(int to, int weeks, Random& rng);
};

// ---------------------------------------------------------------------------
// The Labyrinth (Hunt the Wumpus)
// ---------------------------------------------------------------------------
// Twenty chambers, three passages from each. Somewhere the Minotaur sleeps;
// there are pits, and bats that carry you off. You know only what you can
// smell, feel and hear from the chamber you stand in.

struct Labyrinth {
    enum { ROOMS = 20, LEVELS = 3, MAX_PITS = 3, MAX_BATS = 2 };
    enum State { PLAYING = 0, WON, GORED, FELL, DISARMED };
    enum Warning { SMELL = 1, DRAUGHT = 2, WINGS = 4 };
    enum Event { NO_EVENT = 0, CARRIED, MISSED, MISSED_STIRRED, PROWLED };

    int level = 0;
    int room = 0;
    int beast = 0;
    int pit[MAX_PITS] = {-1, -1, -1};
    int bats[MAX_BATS] = {-1, -1};
    int spears = 0;
    int moves = 0;
    int state = PLAYING;
    int event = NO_EVENT;
    bool seen[ROOMS] = {false};

    static int exitOf(int room, int k);  // the three neighbours, k = 0..2
    static bool adjacent(int a, int b);

    void start(int level, Random& rng);
    bool hasPit(int r) const;
    bool hasBats(int r) const;
    int warnings(int r) const;
    void move(int to, Random& rng);
    void hurl(int to, Random& rng);

    template <class A>
    void io(A& a) {
        a.ranged(level, 0, LEVELS - 1);
        a.ranged(room, 0, ROOMS - 1);
        a.ranged(beast, 0, ROOMS - 1);
        for (int i = 0; i < MAX_PITS; i++) a.ranged(pit[i], -1, ROOMS - 1);
        for (int i = 0; i < MAX_BATS; i++) a.ranged(bats[i], -1, ROOMS - 1);
        a.ranged(spears, 0, 9);
        a.ranged(moves, 0, 100000);
        a.ranged(state, PLAYING, DISARMED);
        a.ranged(event, NO_EVENT, PROWLED);
        a(seen);
    }

private:
    void enter(int r, Random& rng);
};

// ---------------------------------------------------------------------------
// Dig 1922
// ---------------------------------------------------------------------------
// A square of the Valley of the Kings, four things buried under the rubble.
// Every trench costs a day. A trench that finds nothing still tells how
// many of the eight squares around it hide something.

struct Dig {
    enum { W = 8, H = 9, CELLS = W * H, FINDS = 4, BURIED = 10, LEVELS = 3 };
    enum State { PLAYING = 0, WON, OUT_OF_DAYS };
    enum : uint8_t { EMPTY = 0xFF };

    int level = 0;
    int days = 0;
    int budget = 0;
    int state = PLAYING;
    uint8_t find[CELLS];  // which buried thing lies here, or EMPTY
    bool dug[CELLS];

    Dig();
    static int findSize(int f);  // 4, 3, 2, 1
    static int budgetFor(int level);

    void start(int level, Random& rng);
    int clue(int cell) const;
    bool dig(int cell);          // true if the trench struck something
    int uncovered(int f) const;
    bool complete(int f) const { return uncovered(f) == findSize(f); }
    int found() const;           // buried squares uncovered so far
    int daysLeft() const { return budget - days; }

    template <class A>
    void io(A& a) {
        a.ranged(level, 0, LEVELS - 1);
        a.ranged(days, 0, CELLS);
        a.ranged(budget, 0, CELLS);
        a.ranged(state, PLAYING, OUT_OF_DAYS);
        a(find);
        a(dug);
        if (!a.writing()) {
            for (int i = 0; i < CELLS; i++)
                if (find[i] != EMPTY && find[i] >= FINDS) a.fail();
        }
    }
};

// ---------------------------------------------------------------------------
// Reversi 1883
// ---------------------------------------------------------------------------

struct Reversi {
    enum { EMPTY = 0, BLACK = 1, WHITE = 2, LEVELS = 3 };

    uint8_t cell[64];
    int turn = BLACK;
    int last = -1;       // the square last played
    bool passed = false; // the side before `turn` had to pass

    Reversi();
    void start();
    static int other(int who) { return who == BLACK ? WHITE : BLACK; }
    // Discs `who` would turn by playing at pos (0 = not a legal move).
    int flips(int pos, int who, int* out = nullptr) const;
    bool canMove(int who) const;
    bool over() const { return !canMove(BLACK) && !canMove(WHITE); }
    bool play(int pos);
    int count(int who) const;
    // The engine's choice for `turn`, or -1 if it has no move.
    int bestMove(int level, Random& rng) const;

    template <class A>
    void io(A& a) {
        for (int i = 0; i < 64; i++) {
            int v = cell[i];
            a.ranged(v, EMPTY, WHITE);
            cell[i] = (uint8_t)v;
        }
        a.ranged(turn, BLACK, WHITE);
        a.ranged(last, -1, 63);
        a(passed);
    }

private:
    int evaluate(int who) const;
    int search(int who, int depth, int alpha, int beta, bool passedBefore, bool exact) const;
};

// ---------------------------------------------------------------------------
// Peg Solitaire 1697
// ---------------------------------------------------------------------------

struct Pegs {
    enum { SIDE = 7, CELLS = 49, CENTRE = 24, PUZZLES = 7, MAX_MOVES = 32 };
    enum : uint8_t { OFF = 0, HOLE = 1, PEG = 2 };

    int puzzle = 0;
    uint8_t cell[CELLS];
    int moves = 0;
    uint8_t from[MAX_MOVES];
    uint8_t to[MAX_MOVES];

    Pegs();
    static bool onBoard(int c);
    static const char* pattern(int puzzle);  // 49 characters: ' ' off, '.' hole, 'o' peg
    void start(int puzzle);
    bool canJump(int a, int b) const;
    int jumpsFrom(int a, int* dests) const;
    bool jump(int a, int b);
    bool undo();
    int pegs() const;
    bool stuck() const;
    bool solved() const { return pegs() == 1 && cell[CENTRE] == PEG; }

    template <class A>
    void io(A& a) {
        a.ranged(puzzle, 0, PUZZLES - 1);
        for (int i = 0; i < CELLS; i++) {
            int v = cell[i];
            a.ranged(v, onBoard(i) ? HOLE : OFF, onBoard(i) ? PEG : OFF);
            cell[i] = (uint8_t)v;
        }
        a.ranged(moves, 0, MAX_MOVES);
        for (int i = 0; i < MAX_MOVES; i++) {
            int f = from[i], t = to[i];
            a.ranged(f, 0, CELLS - 1);
            a.ranged(t, 0, CELLS - 1);
            from[i] = (uint8_t)f;
            to[i] = (uint8_t)t;
        }
    }
};

// ---------------------------------------------------------------------------
// Fifteen 1880
// ---------------------------------------------------------------------------

struct Fifteen {
    enum { MAX_SIDE = 5, MAX_CELLS = MAX_SIDE * MAX_SIDE };

    int side = 4;
    uint8_t tile[MAX_CELLS];  // 0 = the gap
    int moves = 0;

    Fifteen();
    void start(int side, Random& rng);
    int gap() const;
    // Slides the tapped tile, and any between it and the gap. Returns the
    // number of tiles moved (0 if it is not in line with the gap).
    int tap(int cell);
    bool solved() const;

    template <class A>
    void io(A& a) {
        a.ranged(side, 3, MAX_SIDE);
        bool have[MAX_CELLS] = {false};
        for (int i = 0; i < MAX_CELLS; i++) {
            int v = tile[i];
            a.ranged(v, 0, MAX_CELLS - 1);
            tile[i] = (uint8_t)v;
            if (i < side * side && a.ok()) {
                if (v >= side * side || have[v]) a.fail();
                else have[v] = true;
            }
        }
        a.ranged(moves, 0, 1000000);
    }
};

// ---------------------------------------------------------------------------
// Riverboat 1857 (vingt-et-un)
// ---------------------------------------------------------------------------

struct Vingt {
    enum { HANDS = 15, MAX_CARDS = 12, PURSE = 100, MIN_BET = 5 };
    enum Phase { BET = 0, PLAYER, SETTLED, OVER };
    enum Result { NO_RESULT = 0, WON, LOST, PUSH, NATURAL, BUST, DEALER_BUST };

    uint8_t deck[52];
    int deckN = 0;
    uint8_t player[MAX_CARDS], dealer[MAX_CARDS];
    int pn = 0, dn = 0;
    int purse = PURSE;
    int bet = 0;
    int hand = 0;  // hands played or in play
    int phase = BET;
    int result = NO_RESULT;
    int delta = 0;  // what the last hand did to the purse
    bool doubled = false;

    Vingt();
    static int rank(uint8_t c) { return c % 13; }  // 0 = ace ... 12 = king
    static int suit(uint8_t c) { return c / 13; }
    static int total(const uint8_t* cards, int n, bool* soft = nullptr);

    void start(Random& rng);
    bool canBet(int stake) const { return phase == BET && stake >= MIN_BET && stake <= purse; }
    bool canDouble() const { return phase == PLAYER && pn == 2 && purse >= 2 * bet; }
    void deal(int stake, Random& rng);
    void hit(Random& rng);
    void stand(Random& rng);
    void doubleDown(Random& rng);
    void next();  // after a settled hand

    template <class A>
    void io(A& a) {
        a(deck);
        a.ranged(deckN, 0, 52);
        a(player);
        a(dealer);
        a.ranged(pn, 0, MAX_CARDS);
        a.ranged(dn, 0, MAX_CARDS);
        a.ranged(purse, 0, 100000000);
        a.ranged(bet, 0, 100000000);
        a.ranged(hand, 0, HANDS);
        a.ranged(phase, BET, OVER);
        a.ranged(result, NO_RESULT, DEALER_BUST);
        a(delta);
        a(doubled);
        if (!a.writing()) {
            for (int i = 0; i < 52; i++)
                if (deck[i] >= 52) a.fail();
            for (int i = 0; i < MAX_CARDS; i++)
                if (player[i] >= 52 || dealer[i] >= 52) a.fail();
        }
    }

private:
    uint8_t draw(Random& rng);
    void shuffle(Random& rng);
    void settle(Random& rng, bool playDealer);
};

// ---------------------------------------------------------------------------
// Yacht 1938
// ---------------------------------------------------------------------------

struct Yacht {
    enum { DICE = 5, CATEGORIES = 12, ROLLS = 3 };
    enum Category {
        ONES = 0, TWOS, THREES, FOURS, FIVES, SIXES,
        FULL_HOUSE, FOUR_OF_A_KIND, LITTLE_STRAIGHT, BIG_STRAIGHT, CHOICE, YACHT
    };

    int dice[DICE] = {1, 2, 3, 4, 5};
    bool held[DICE] = {false, false, false, false, false};
    int rollsLeft = ROLLS;
    int score[CATEGORIES];  // -1 while open

    Yacht();
    static int scoreFor(int category, const int* dice);
    void start();
    bool rolled() const { return rollsLeft < ROLLS; }
    void roll(Random& rng);
    void toggle(int die);
    bool take(int category);
    int filled() const;
    bool over() const { return filled() == CATEGORIES; }
    int total() const;

    template <class A>
    void io(A& a) {
        for (int i = 0; i < DICE; i++) a.ranged(dice[i], 1, 6);
        a(held);
        a.ranged(rollsLeft, 0, ROLLS);
        for (int i = 0; i < CATEGORIES; i++) a.ranged(score[i], -1, 50);
    }
};

} // namespace Games
