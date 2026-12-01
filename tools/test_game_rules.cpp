// Host-side checks and balance figures for the games in GameRules.
//
//   g++ -std=c++11 -O2 -Iinclude -o test_game_rules tools/test_game_rules.cpp
//       src/apps/GameRules.cpp src/apps/GameModels.cpp && ./test_game_rules
// (one command line; name sections to run only those, e.g. "trail fire")
// Add -fsanitize=address,undefined -g to make the "saves" section (damaged
// saved games) catch any bad index or overflow.
//
// Exits non-zero if a rule check fails. The Monte Carlo sections print how
// each story game plays out for a few simple strategies; the numbers quoted
// in GameRules.cpp and manual/10_games.md come from here.

#include "GameArchive.h"
#include "GameRules.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

using namespace Games;

static int failures = 0;
#define CHECK(cond, ...)                                     \
    do {                                                     \
        if (!(cond)) {                                       \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__); \
            std::printf(__VA_ARGS__);                        \
            std::printf("\n");                               \
            failures++;                                      \
        }                                                    \
    } while (0)

static double msSince(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

// Saves a model, loads it into a fresh one and saves that again: the two
// files must match, and the load must succeed.
template <class M>
static bool roundTrip(M& m) {
    std::string text[2];
    M* copy = new M();
    bool ok = true;
    for (int pass = 0; pass < 2 && ok; pass++) {
        FILE* f = tmpfile();
        if (!f) {
            ok = false;
            break;
        }
        GameArchive w(f, true);
        (pass == 0 ? m : *copy).io(w);
        ok = w.ok();
        long size = ftell(f);
        rewind(f);
        text[pass].resize((size_t)size);
        if (size > 0 && fread(&text[pass][0], 1, (size_t)size, f) != (size_t)size) ok = false;
        if (pass == 0 && ok) {
            rewind(f);
            GameArchive r(f, false);
            copy->io(r);
            ok = r.ok();
        }
        fclose(f);
    }
    delete copy;
    return ok && text[0] == text[1];
}

// ---------------------------------------------------------------------------
// Wagon West
// ---------------------------------------------------------------------------

// 0: prudent - steady pace, full rations while they last, hunts, rests when
//    sick, pays the ferry, buys at the forts.
// 1: reckless - drives hard on bare rations, fords everything, buys nothing.
// 2: idle - prudent, but rests far too readily.
static void trailTurn(Trail& t, int style, Random& r) {
    if (t.phase == Trail::RIVER) {
        if (style == 1) t.cross(Trail::FORD, r);
        else if (t.canCross(Trail::FERRY)) t.cross(Trail::FERRY, r);
        else if (t.depth <= 3) t.cross(Trail::FORD, r);
        else if (t.depth >= 6 && t.week < 20) t.cross(Trail::WAIT, r);
        else t.cross(Trail::FLOAT, r);
        return;
    }
    if (t.phase == Trail::FORT) {
        if (style != 1) {
            while (t.oxen < 4 && t.canBuy(Trail::OX)) t.buy(Trail::OX);
            while (t.food < 600 && t.cash > 24 && t.canBuy(Trail::FOOD)) t.buy(Trail::FOOD);
            while (t.parts < 1 && t.cash > 30 && t.canBuy(Trail::PART)) t.buy(Trail::PART);
            while (t.ammo < 2 && t.cash > 30 && t.canBuy(Trail::AMMO)) t.buy(Trail::AMMO);
            if (t.health < (style == 2 ? 85 : 55) && t.food > t.eats() * 2 && t.week < 22) {
                t.restAtFort(r);
                return;
            }
        }
        t.leaveFort();
        return;
    }
    if (style == 1) {
        t.setRations(Trail::BARE);
        t.travel(Trail::HARD, r);
        return;
    }
    t.setRations(t.food > t.eats() * 4 || t.health < 50 ? Trail::FILLING : Trail::MEAGRE);
    int act = Trail::STEADY;
    if (t.health < (style == 2 ? 80 : 45)) act = Trail::REST;
    else if (t.food < 350 && t.can(Trail::HUNT)) act = Trail::HUNT;
    else if (t.week >= 19 && t.health > 60) act = Trail::HARD;
    t.travel(act, r);
}

static void testTrail() {
    Random rng(21);
    Trail t;
    t.start(1, rng);
    CHECK(t.people == 5 && t.cash == 200 && t.phase == Trail::ROAD && t.stop == 0, "trail start");
    int prev = 0;
    for (int s = 0; s < Trail::STOPS; s++) {
        CHECK(Trail::stopMile(s) > prev && Trail::stopMile(s) < Trail::GOAL, "stops out of order at %d", s);
        prev = Trail::stopMile(s);
    }
    CHECK(Trail::price(Trail::FOOD, 5) > Trail::price(Trail::FOOD, 0), "prices rise westward");
    t.travel(Trail::STEADY, rng);
    CHECK(t.week == 1 && t.miles > 0 && t.food < 1000, "a week on the road");
    CHECK(roundTrip(t), "trail round trip");
    // Driving at the first river stops there.
    Trail u;
    u.start(0, rng);
    int guard = 0;
    while (u.phase == Trail::ROAD && guard++ < 10) u.travel(Trail::STEADY, rng);
    CHECK(u.phase == Trail::RIVER && u.miles == Trail::stopMile(0), "should stop at the Kansas River (mile %d)", u.miles);
    CHECK(!u.can(Trail::STEADY) && u.canCross(Trail::FERRY), "at a river only crossing is possible");
    // A party that sits in camp until the food is gone does not live on rest alone.
    Trail idle;
    idle.start(1, rng);
    guard = 0;
    while (idle.phase != Trail::OVER && guard++ < 60) idle.travel(Trail::REST, rng);
    CHECK(idle.end == Trail::PERISHED && idle.food == 0, "resting without food should starve the party (end %d, %d alive)", idle.end,
          idle.people);

    const char* names[3] = {"prudent", "reckless", "idle"};
    std::printf("Wagon West 1848 (20000 parties each, carpenter)\n");
    for (int style = 0; style < 3; style++) {
        int n = 20000, ends[5] = {0, 0, 0, 0, 0};
        long people = 0, weeks = 0, score = 0;
        Random r(9000 + style);
        for (int i = 0; i < n; i++) {
            Trail g;
            g.start(1, r);
            int steps = 0;
            while (g.phase != Trail::OVER && steps++ < 500) trailTurn(g, style, r);
            CHECK(g.phase == Trail::OVER, "trail never ended (week %d mile %d)", g.week, g.miles);
            CHECK(g.food >= 0 && g.cash >= 0 && g.oxen >= 0 && g.people >= 0, "negative stores");
            ends[g.end]++;
            if (g.end == Trail::ARRIVED) {
                people += g.people;
                weeks += g.week;
            }
            score += g.score();
        }
        int a = ends[Trail::ARRIVED];
        std::printf("  %-8s arrives %4.1f%% (%.1f of 5 alive, week %.1f), all dead %4.1f%%, stranded %4.1f%%, "
                    "snowed in %4.1f%%, mean score %ld\n",
                    names[style], 100.0 * a / n, a ? (double)people / a : 0.0, a ? (double)weeks / a : 0.0,
                    100.0 * ends[Trail::PERISHED] / n, 100.0 * ends[Trail::STRANDED] / n, 100.0 * ends[Trail::SNOWED] / n,
                    score / n);
        if (style == 0) CHECK(a > n * 55 / 100 && a < n * 95 / 100, "prudent party out of band");
        if (style == 1) CHECK(a < n * 30 / 100, "recklessness should not pay");
    }
}

// ---------------------------------------------------------------------------
// Odyssey
// ---------------------------------------------------------------------------

// 0: careful - as much power as the batteries and water can spare, more of
//    it for sleeping and for burns; mailbox in time; keeps to the corridor.
// 1: lights on - full power throughout.
// 2: cold and dark - the least power throughout.
static void odysseyTurn(Odyssey& o, int style, Random& r) {
    int left = o.watches - o.watch;
    int task = Odyssey::SLEEP;
    int err = o.error < 0 ? -o.error : o.error;
    if (o.can(Odyssey::FAST_RETURN) && style == 0) task = Odyssey::FAST_RETURN;
    else if (!o.mailbox && o.co2 >= 4) task = Odyssey::MAILBOX;
    else if (err >= 2 || (err >= 1 && left <= 3)) task = Odyssey::CORRECT;
    int mode = style == 1 ? Odyssey::FULL : Odyssey::MINIMUM;
    if (style == 0) {
        // What is left once every remaining watch is paid for at the least power.
        int spare = o.power - Odyssey::RESERVE - left * Odyssey::amps(Odyssey::MINIMUM) - 100;
        int waterSpare = o.water - left * Odyssey::waterFor(Odyssey::MINIMUM) - 5;
        int extra = Odyssey::amps(Odyssey::REDUCED) - Odyssey::amps(Odyssey::MINIMUM);
        if (spare >= extra && waterSpare >= 7 && (task == Odyssey::SLEEP || task == Odyssey::CORRECT)) mode = Odyssey::REDUCED;
    }
    if (!o.can(task)) task = Odyssey::SLEEP;
    o.stand(mode, task, r);
}

static void testOdyssey() {
    Random rng(23);
    Odyssey o;
    o.start(rng);
    CHECK(o.watch == 0 && o.end == Odyssey::NONE && (o.error == 2 || o.error == -2), "odyssey start");
    CHECK(o.can(Odyssey::FAST_RETURN) && o.can(Odyssey::MAILBOX) && o.can(Odyssey::CORRECT), "tasks at the start");
    int p = o.power;
    o.stand(Odyssey::MINIMUM, Odyssey::SLEEP, rng);
    CHECK(o.power == p - Odyssey::amps(Odyssey::MINIMUM) && o.watch == 1 && !o.can(Odyssey::FAST_RETURN), "one watch");
    CHECK(roundTrip(o), "odyssey round trip");
    CHECK(Odyssey::amps(Odyssey::FULL) * Odyssey::WATCHES > 1900, "full power all the way must be impossible");

    const char* names[3] = {"careful", "lights on", "cold and dark"};
    std::printf("Odyssey 1970 (20000 flights each)\n");
    for (int style = 0; style < 3; style++) {
        int n = 20000, ends[8] = {0};
        long score = 0, crew = 0;
        Random r(9100 + style);
        for (int i = 0; i < n; i++) {
            Odyssey g;
            g.start(r);
            int steps = 0;
            while (g.end == Odyssey::NONE && steps++ < 50) odysseyTurn(g, style, r);
            CHECK(g.end != Odyssey::NONE, "flight never ended");
            ends[g.end]++;
            score += g.score();
            if (g.end == Odyssey::SPLASHDOWN) crew += g.crew;
        }
        int a = ends[Odyssey::SPLASHDOWN];
        std::printf("  %-13s home %4.1f%% (crew %.0f); dead ship %4.1f%%, dry %4.1f%%, air %4.1f%%, exhausted %4.1f%%, "
                    "missed %4.1f%%, checklist %4.1f%%; score %ld\n",
                    names[style], 100.0 * a / n, a ? (double)crew / a : 0.0, 100.0 * ends[Odyssey::DEAD_SHIP] / n,
                    100.0 * ends[Odyssey::DRY] / n, 100.0 * ends[Odyssey::SUFFOCATED] / n,
                    100.0 * ends[Odyssey::EXHAUSTED] / n, 100.0 * ends[Odyssey::MISSED] / n,
                    100.0 * ends[Odyssey::CHECKLIST] / n, score / n);
        if (style == 0) CHECK(a > n * 60 / 100 && a < n * 95 / 100, "careful crew out of band");
        if (style == 1) CHECK(a < n * 5 / 100, "full power cannot last");
        if (style == 2) CHECK(a < n * 40 / 100, "a crew kept cold all the way should struggle");
    }
}

// ---------------------------------------------------------------------------
// South Sea
// ---------------------------------------------------------------------------

static void testBubble() {
    Random rng(25);
    Bubble b;
    b.start(rng);
    CHECK(b.cash == Bubble::START && b.shares == 0 && b.crashTurn >= 9 && b.crashTurn <= 20, "bubble start");
    int got = b.buy(1000);
    CHECK(got == Bubble::START / 130 && b.cash >= 0 && b.worth() == Bubble::START, "buying costs what it is worth");
    CHECK(b.canBorrow() == (((long long)(b.debt + Bubble::LOAN)) * 100 <= (long long)b.shares * b.price * 60), "borrowing limit");
    CHECK(roundTrip(b), "bubble round trip");

    // 0 holds to the end; 1 sells at the first warning; 2 sells at four
    // times its money; 3 borrows all it can and holds.
    const char* names[4] = {"hold to the end", "sell on a warning", "sell at fourfold", "borrow and hold"};
    std::printf("South Sea 1720 (20000 years each, from 1000 pounds)\n");
    for (int style = 0; style < 4; style++) {
        int n = 20000, ruined = 0;
        std::vector<int> worth;
        long peak = 0;
        Random r(9200 + style);
        for (int i = 0; i < n; i++) {
            Bubble g;
            g.start(r);
            g.buy(100000);
            bool out = false;
            int top = g.price;
            while (!g.over) {
                if (style == 3 && !out)
                    while (g.canBorrow()) {
                        g.borrow();
                        g.buy(100000);
                    }
                bool warn = g.rumour >= Bubble::WARN_1 && g.rumour <= Bubble::WARN_4;
                if (!out && ((style == 1 && warn) || (style == 2 && g.worth() >= 4 * Bubble::START))) {
                    g.sell(100000);
                    out = true;
                }
                g.next(r);
                if (g.price > top) top = g.price;
                CHECK(g.price >= 1 && g.shares >= 0 && g.debt >= 0, "bubble state");
            }
            CHECK(g.shares == 0 && g.debt == 0 && g.turn == Bubble::TURNS, "year should end in cash");
            worth.push_back(g.cash);
            ruined += g.cash < Bubble::START ? 1 : 0;
            peak += top;
        }
        std::sort(worth.begin(), worth.end());
        long sum = 0;
        for (size_t i = 0; i < worth.size(); i++) sum += worth[i];
        std::printf("  %-18s median %6d, mean %6ld, 10%% %6d, 90%% %6d; ends poorer %4.1f%%; peak price %ld\n", names[style],
                    worth[n / 2], sum / n, worth[n / 10], worth[n * 9 / 10], 100.0 * ruined / n, peak / n);
        if (style == 0) CHECK(worth[n / 2] < 2 * Bubble::START, "holding to the end should not pay");
        if (style == 1) CHECK(worth[n / 2] > Bubble::START * 13 / 10, "heeding warnings should pay");
    }
}

// ---------------------------------------------------------------------------
// Ginger Beer
// ---------------------------------------------------------------------------

static void stallPlan(Stall& s, int style) {
    if (style == 0) {  // always the same: ten dozen at tuppence, no boards
        s.adjustBoards(-9);
        s.adjustPrice(2 - s.price);
        s.adjustDozens(10 - s.dozens);
        return;
    }
    // Watches the sky and the gate: price by the crowd, stock by the weather.
    static const int kPrice[3] = {2, 3, 4};
    static const int kWant[3][4] = {{400, 270, 170, 60}, {180, 120, 80, 30}, {120, 80, 55, 20}};
    int c = s.crowd();
    s.adjustBoards(-9);
    s.adjustPrice(kPrice[c] - s.price);
    int want = kWant[c][s.forecast] * (s.event == Stall::QUEEN ? 17 : 10) / 10;
    if (style == 2 && s.forecast <= Stall::FAIR) {
        s.adjustBoards(1);
        want = want * 12 / 10;
    }
    int need = want - s.kept;
    s.adjustDozens((need > 0 ? (need + 11) / 12 : 0) - s.dozens);
}

static void testStall() {
    Random rng(27);
    Stall s;
    s.start(rng);
    CHECK(s.day == 0 && s.cash == 120 && s.cost() <= s.cash, "stall start");
    s.adjustDozens(100000);
    CHECK(s.cost() <= s.cash && s.dozens > 0, "cannot brew more than the purse allows");
    s.adjustPrice(99);
    CHECK(s.price == Stall::MAX_PRICE, "price ceiling");
    CHECK(Stall::crowdOn(0) == Stall::SHILLING && Stall::crowdOn(4) == Stall::HALF_CROWN &&
              Stall::crowdOn(5) == Stall::FIVE_SHILLING && Stall::crowdOn(6) == Stall::SHILLING,
          "the week at the gate");
    CHECK(roundTrip(s), "stall round trip");

    const char* names[3] = {"always tuppence", "by the day", "with a board man"};
    std::printf("Ginger Beer 1851 (20000 fortnights each, from 120 pence)\n");
    for (int style = 0; style < 3; style++) {
        int n = 20000;
        std::vector<int> cash;
        Random r(9300 + style);
        for (int i = 0; i < n; i++) {
            Stall g;
            g.start(r);
            while (!g.over) {
                stallPlan(g, style);
                CHECK(g.cost() <= g.cash, "plan costs more than the purse");
                g.open(r);
                CHECK(g.cash >= 0 && g.sold <= g.wanted && g.kept >= 0, "stall state");
            }
            CHECK(g.day == Stall::DAYS, "fortnight length");
            cash.push_back(g.cash);
        }
        std::sort(cash.begin(), cash.end());
        std::printf("  %-16s median %5d pence (10%% %5d, 90%% %5d)\n", names[style], cash[n / 2], cash[n / 10],
                    cash[n * 9 / 10]);
        if (style == 0) CHECK(cash[n / 2] > 240, "even a dull trader should double his money");
        if (style == 1) CHECK(cash[n / 2] > 600, "trading by the day should do well");
    }
}

// ---------------------------------------------------------------------------
// Lifeline
// ---------------------------------------------------------------------------

// Lays the gun for the range, then corrects by how far the last shot was out.
static void mortarAim(Mortar& m, int want) {
    int bestE = 35, bestC = 9, bestD = 1 << 30;
    for (int e = Mortar::MIN_ELEV; e <= Mortar::MAX_ELEV; e += 5)
        for (int c = Mortar::MIN_CHARGE; c <= Mortar::MAX_CHARGE; c++) {
            int d = Mortar::stillAirRange(e, c) - want;
            if (d < 0) d = -d;
            if (d < bestD) {
                bestD = d;
                bestE = e;
                bestC = c;
            }
        }
    m.adjustElevation(bestE - m.elevation);
    m.adjustCharge(bestC - m.charge);
}

static void testMortar() {
    Random rng(29);
    Mortar m;
    m.start(rng);
    CHECK(m.phase == Mortar::AIMING && m.distance >= 150 && m.distance <= 340 && m.shots == 0, "mortar start");
    CHECK(Mortar::stillAirRange(45, 16) == 480 && Mortar::stillAirRange(25, 4) < 100, "range table");
    CHECK(roundTrip(m), "mortar round trip");
    // Every wreck can be reached, even with the worst powder and wind.
    CHECK(Mortar::stillAirRange(45, 16) * 85 / 100 - 60 > 340, "the furthest wreck is out of range");

    std::printf("Lifeline 1808 (20000 winters each)\n");
    for (int style = 0; style < 2; style++) {
        int n = 20000;
        long saved = 0, lost = 0, shots = 0, wrecks = 0, reached = 0;
        Random r(9400 + style);
        for (int i = 0; i < n; i++) {
            Mortar g;
            g.start(r);
            int steps = 0;
            while (g.phase != Mortar::OVER && steps++ < 200) {
                if (g.phase != Mortar::AIMING) {
                    wrecks++;
                    reached += g.phase == Mortar::RESCUED ? 1 : 0;
                    shots += g.shots;
                    g.next(r);
                    continue;
                }
                int want = g.distance;
                if (style == 0 && g.shots > 0) {
                    // The gun's still-air figure for the last shot against where it fell.
                    int last = g.fell[g.shots - 1];
                    int laid = Mortar::stillAirRange(g.elevation, g.charge);
                    if (last > 0) want = g.distance * laid / last;
                }
                mortarAim(g, want);
                g.fire(r);
            }
            CHECK(g.phase == Mortar::OVER, "winter never ended");
            saved += g.saved;
            lost += g.lost;
        }
        std::printf("  %-22s reaches %4.1f%% of wrecks in %.1f shots; saves %.0f of %.0f souls a winter\n",
                    style == 0 ? "corrects each shot" : "trusts the range table", 100.0 * reached / wrecks,
                    (double)shots / wrecks, (double)saved / n, (double)(saved + lost) / n);
        if (style == 0) CHECK(reached * 100 > wrecks * 85, "a gunner who corrects should nearly always get a line aboard");
        if (style == 1) CHECK(reached * 100 < wrecks * 60, "the table alone should not be enough");
    }
}

// ---------------------------------------------------------------------------
// Great Fire
// ---------------------------------------------------------------------------

// 0: does nothing. 1: pulls down an L of houses, west of the fire and then
// north of it, nearest the flames first. 2: soaks whatever stands next to
// the fire.
static void fireTurn(Fire& f, int style, Random& r) {
    const int W = Fire::W, H = Fire::H;
    if (style == 1) {
        // Column 2 from the river up to row 3, then row 3 eastwards.
        int plan[16], n = 0;
        for (int y = H - 1; y >= 3; y--) plan[n++] = y * W + 2;
        for (int x = 3; x < W; x++) plan[n++] = 3 * W + x;
        for (int i = 0; i < n && f.actions > 0; i++)
            if (f.canPull(plan[i])) f.pull(plan[i]);
    } else if (style == 2) {
        for (int c = 0; c < Fire::CELLS && f.actions > 0; c++) {
            if (!f.canSoak(c)) continue;
            int x = c % W, y = c / W;
            bool near = (x > 0 && f.cell[c - 1] >= Fire::ALIGHT && f.cell[c - 1] <= Fire::BLAZING) ||
                        (x < W - 1 && f.cell[c + 1] >= Fire::ALIGHT && f.cell[c + 1] <= Fire::BLAZING) ||
                        (y > 0 && f.cell[c - W] >= Fire::ALIGHT && f.cell[c - W] <= Fire::BLAZING) ||
                        (y < H - 1 && f.cell[c + W] >= Fire::ALIGHT && f.cell[c + W] <= Fire::BLAZING);
            if (near) f.soak(c);
        }
    }
    f.pass(r);
}

static void testFire() {
    Random rng(31);
    Fire f;
    f.start(rng);
    CHECK(f.burning() == 3 && f.standing() == Fire::CELLS - 3 && f.actions == 3 && f.wind == Fire::WEST, "fire start");
    std::set<int> marks;
    for (int i = 0; i < Fire::LANDMARKS; i++) {
        marks.insert(Fire::landmark(i));
        CHECK(Fire::isLandmark(Fire::landmark(i)) == i, "landmark lookup");
        CHECK(f.cell[Fire::landmark(i)] == Fire::STANDING, "a landmark starts alight");
    }
    CHECK((int)marks.size() == Fire::LANDMARKS, "landmarks share a block");
    int start = 0;
    while (f.cell[start] != Fire::BLAZING) start++;
    CHECK(f.spreadChance(start, start - 1) > f.spreadChance(start, start - Fire::W) &&
              f.spreadChance(start, start - Fire::W) > f.spreadChance(start, start + 1),
          "fire runs before the wind");
    int dry = f.spreadChance(2, 1);
    CHECK(f.pull(0) && f.cell[0] == Fire::GAP && f.soak(1) && f.pull(8) && f.actions == 0 && !f.pull(2), "three things a turn at first");
    CHECK(f.spreadChance(2, 1) < dry, "soaked houses catch less easily");
    CHECK(roundTrip(f), "fire round trip");

    const char* names[3] = {"does nothing", "pulls down ahead", "soaks alongside"};
    std::printf("Great Fire 1666 (10000 fires each)\n");
    for (int style = 0; style < 3; style++) {
        int n = 10000;
        long standing = 0, score = 0, turns = 0, marksSaved = 0;
        Random r(9500 + style);
        for (int i = 0; i < n; i++) {
            Fire g;
            g.start(r);
            int steps = 0;
            while (!g.over() && steps++ < 200) fireTurn(g, style, r);
            CHECK(g.over(), "fire never burnt out");
            standing += g.standing();
            score += g.score();
            turns += g.turn;
            for (int k = 0; k < Fire::LANDMARKS; k++) marksSaved += g.cell[Fire::landmark(k)] == Fire::STANDING ? 1 : 0;
        }
        std::printf("  %-17s %4.1f of 72 blocks standing, %.1f of 4 landmarks, score %.1f, over in %.1f turns\n",
                    names[style], (double)standing / n, (double)marksSaved / n, (double)score / n, (double)turns / n);
        if (style == 0) CHECK(standing < n * 30L, "an unfought fire should take most of the City");
        if (style == 1) CHECK(standing > n * 30L, "firebreaks should save a good part of it");
    }
}

// ---------------------------------------------------------------------------
// Wireless
// ---------------------------------------------------------------------------

static void testMorse() {
    std::set<std::string> codes;
    for (char c = 'A'; c <= 'Z'; c++) codes.insert(Morse::code(c));
    for (char c = '0'; c <= '9'; c++) codes.insert(Morse::code(c));
    CHECK(codes.size() == 36, "two characters share a code");
    CHECK(std::string(Morse::code('S')) == "..." && std::string(Morse::code('O')) == "---" &&
              std::string(Morse::code('5')) == "....." && !*Morse::code(' ') && !*Morse::code('?'),
          "codes");
    for (int lvl = 0; lvl < Morse::LEVELS; lvl++) {
        CHECK(Morse::messageCount(lvl) >= 2 * Morse::MESSAGES, "level %d has too few messages", lvl);
        std::string alphabet = Morse::alphabet(lvl);
        for (int i = 0; i < Morse::messageCount(lvl); i++) {
            std::string s = Morse::messageText(lvl, i);
            CHECK(!s.empty() && s.size() <= (size_t)Morse::MAX_LEN, "level %d message %d is too long: %s", lvl, i, s.c_str());
            CHECK(s[0] != ' ' && s[s.size() - 1] != ' ' && s.find("  ") == std::string::npos, "stray spaces: %s", s.c_str());
            for (size_t k = 0; k < s.size(); k++)
                CHECK(s[k] == ' ' || alphabet.find(s[k]) != std::string::npos, "level %d: '%c' in \"%s\" is not in its alphabet",
                      lvl, s[k], s.c_str());
        }
    }
    Random rng(33);
    for (int lvl = 0; lvl < Morse::LEVELS; lvl++) {
        Morse m;
        m.start(lvl, rng);
        if (lvl == 0) CHECK(roundTrip(m), "morse round trip");
        std::set<int> sent;
        int guard = 0;
        while (m.phase != Morse::OVER && guard++ < 1000) {
            if (m.phase == Morse::MESSAGE_DONE) {
                sent.insert(m.used[m.message]);
                m.next(rng);
                continue;
            }
            CHECK(m.wanted() != ' ' && m.wanted() != 0, "waiting on a space");
            CHECK(m.key(m.wanted()), "the right key was refused");
        }
        CHECK(m.phase == Morse::OVER && m.wrong == 0 && m.garbled == 0 && m.accuracy() == 100, "a perfect watch");
        CHECK((int)sent.size() == Morse::MESSAGES, "a message was sent twice");
    }
    Morse m;
    m.start(1, rng);
    char bad = m.wanted() == 'A' ? 'B' : 'A';
    for (int i = 0; i < Morse::STRIKES; i++) CHECK(!m.key(bad), "the wrong key was accepted");
    CHECK(m.phase == Morse::MESSAGE_DONE && m.garbled == 1 && m.wrong == Morse::STRIKES, "three slips lose the message");
}

// ---------------------------------------------------------------------------
// Rutherford
// ---------------------------------------------------------------------------

static void testBlackBox() {
    const int N = BlackBox::N;
    BlackBox b;
    b.atoms = 1;
    b.atom[3 * N + 3] = true;
    // Straight at it: absorbed. One row to the side: turned through a right angle.
    CHECK(b.trace(3 * N + 3) == BlackBox::HIT && b.trace(3) == BlackBox::HIT, "a direct hit");
    CHECK(b.trace(3 * N + 2) == 2, "deflected up and out of the top, got %d", b.trace(3 * N + 2));
    CHECK(b.trace(3 * N + 4) == 2 * N + 2, "deflected down and out of the bottom, got %d", b.trace(3 * N + 4));
    CHECK(b.trace(3 * N + 0) == N + 0, "a clear row goes straight through, got %d", b.trace(3 * N + 0));
    // An atom at the edge beside the way in sends the particle straight back.
    BlackBox e;
    e.atom[0 * N + 1] = true;
    CHECK(e.trace(0) == BlackBox::REFLECT && e.trace(2) == BlackBox::REFLECT && e.trace(1) == BlackBox::HIT, "edge reflection");
    // Two atoms either side of the path: straight back.
    BlackBox d;
    d.atom[4 * N + 2] = true;
    d.atom[4 * N + 4] = true;
    CHECK(d.trace(3) == BlackBox::REFLECT, "double deflection reflects, got %d", d.trace(3));

    Random rng(35);
    for (int i = 0; i < 3000; i++) {
        BlackBox g;
        g.start(i % BlackBox::LEVELS, rng);
        int placed = 0;
        for (int c = 0; c < BlackBox::CELLS; c++) placed += g.atom[c] ? 1 : 0;
        CHECK(placed == g.atoms && g.atoms == 4 + i % BlackBox::LEVELS, "atom count");
        // Paths can be travelled both ways.
        for (int p = 0; p < BlackBox::PORTS; p++) {
            int out = g.trace(p);
            CHECK(out >= BlackBox::REFLECT && out < BlackBox::PORTS && out != p, "bad result %d from port %d", out, p);
            if (out >= 0) CHECK(g.trace(out) == p, "path %d -> %d does not run backwards", p, out);
        }
        if (i == 0) {
            CHECK(g.fire(0) && !g.fire(0) && g.rays == 1, "a port is used once");
            CHECK(roundTrip(g), "black box round trip");
            CHECK(!g.declare(), "cannot declare without all the marks");
            int marked = 0;
            for (int c = 0; c < BlackBox::CELLS && marked < g.atoms; c++)
                if (g.atom[c]) {
                    g.toggle(c);
                    marked++;
                }
            CHECK(g.declare() && g.wrong() == 0 && g.points() == g.rays + g.paths, "a perfect declaration");
        }
    }
}

// ---------------------------------------------------------------------------
// Cipher
// ---------------------------------------------------------------------------

static void testCryptogram() {
    CHECK(Cryptogram::quoteCount() >= 30, "too few lines");
    std::set<std::string> seen;
    for (int q = 0; q < Cryptogram::quoteCount(); q++) {
        std::string s = Cryptogram::text(q);
        CHECK(seen.insert(s).second, "line %d is repeated", q);
        CHECK(s.size() >= 20 && s.size() <= 70, "line %d has an awkward length (%d)", q, (int)s.size());
        CHECK(*Cryptogram::author(q), "line %d has no author", q);
        int letters = 0;
        for (size_t i = 0; i < s.size(); i++) {
            char c = s[i];
            CHECK((c >= 'A' && c <= 'Z') || c == ' ' || c == ',' || c == '!' || c == '?', "line %d has '%c'", q, c);
            letters += c >= 'A' && c <= 'Z' ? 1 : 0;
        }
        CHECK(letters >= 18, "line %d is too short to solve", q);
        // No word is so long that it cannot be set on one row of fourteen.
        size_t word = 0;
        for (size_t i = 0; i <= s.size(); i++) {
            if (i == s.size() || s[i] == ' ') {
                CHECK(word <= 13, "line %d has a word too long for a row", q);
                word = 0;
            } else {
                word++;
            }
        }
    }
    Random rng(37);
    for (int q = 0; q < Cryptogram::quoteCount(); q++) {
        Cryptogram c;
        c.start(q, rng);
        for (int i = 0; i < 26; i++) CHECK(c.key[i] != i, "a letter stands for itself");
        if (q == 0) CHECK(roundTrip(c), "cryptogram round trip");
        std::string plain = Cryptogram::text(q);
        for (size_t i = 0; i < plain.size(); i++) {
            char ch = plain[i];
            if (ch < 'A' || ch > 'Z') {
                CHECK(c.cipher(ch) == ch, "punctuation is enciphered");
                continue;
            }
            int cl = c.cipher(ch) - 'A';
            CHECK(c.plainFor(cl) == ch - 'A' && c.used(cl), "key does not invert");
            c.assign(cl, ch - 'A');
        }
        CHECK(c.solved && c.left() == 0, "filling in the truth does not solve line %d", q);
    }
    Cryptogram c;
    c.start(0, rng);
    int a = c.cipher('T') - 'A', b = c.cipher('H') - 'A';
    c.assign(a, 4);
    c.assign(b, 4);
    CHECK(c.guess[a] == Cryptogram::NONE && c.guess[b] == 4, "a plain letter moves rather than doubling");
    int hints = 0;
    while (!c.solved && hints < 30) {
        CHECK(c.hint(rng), "no hint available");
        hints++;
    }
    CHECK(c.solved && c.hints == hints && hints <= 26, "hints alone finish the line");
}

// ---------------------------------------------------------------------------
// Mosaic
// ---------------------------------------------------------------------------

static void testNonogram() {
    Random rng(39);
    std::printf("Mosaic 79\n");
    for (int lvl = 0; lvl < Nonogram::LEVELS; lvl++) {
        int n = 200, logical = 0;
        double worst = 0, total = 0;
        long tiles = 0;
        for (int i = 0; i < n; i++) {
            Nonogram g;
            std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
            bool ok = g.generate(lvl, rng);
            double ms = msSince(t0);
            total += ms;
            if (ms > worst) worst = ms;
            logical += ok ? 1 : 0;
            CHECK(g.side == Nonogram::sideFor(lvl), "side");
            CHECK(!g.solved(), "a blank floor counts as solved");
            for (int r = 0; r < g.side; r++)
                for (int c = 0; c < g.side; c++) {
                    tiles += g.picture[g.at(r, c)] ? 1 : 0;
                    g.set(r, c, g.picture[g.at(r, c)] ? Nonogram::TILE : Nonogram::BARE);
                }
            CHECK(g.solved(), "the picture does not satisfy its own clues");
            if (i == 0) CHECK(roundTrip(g), "nonogram round trip");
            if (i == 0) {
                g.set(0, 0, g.picture[0] ? Nonogram::OPEN : Nonogram::TILE);
                CHECK(!g.solved() && !g.lineDone(true, 0), "a wrong tile passes");
            }
        }
        std::printf("  %2d x %-2d: %d of %d solvable line by line, %.0f%% tiled, %.1f ms each (worst %.1f)\n",
                    Nonogram::sideFor(lvl), Nonogram::sideFor(lvl), logical, n, 100.0 * tiles / (n * Nonogram::sideFor(lvl) * Nonogram::sideFor(lvl)),
                    total / n, worst);
        CHECK(logical == n, "level %d: some floors need guessing", lvl);
    }
}

// ---------------------------------------------------------------------------
// Lamplighter
// ---------------------------------------------------------------------------

// The fewest taps that light every lamp. Choose the taps in the top row;
// each row below is then forced (tap under every lamp still dark).
static int lampsBest(const Lamps& l) {
    int best = -1;
    for (unsigned mask = 0; mask < (1u << l.side); mask++) {
        Lamps t = l;
        int taps = 0;
        for (int c = 0; c < l.side; c++)
            if (mask & (1u << c)) {
                t.press(0, c);
                taps++;
            }
        for (int r = 1; r < l.side; r++)
            for (int c = 0; c < l.side; c++)
                if (!t.lit[(r - 1) * Lamps::MAX + c]) {
                    t.press(r, c);
                    taps++;
                }
        if (t.solved() && (best < 0 || taps < best)) best = taps;
    }
    return best;
}

static void testLamps() {
    Random rng(41);
    Lamps a;
    a.side = 3;
    a.press(1, 1);
    CHECK(a.dark() == 5 && a.presses == 1, "a tap turns the lamp and its four neighbours");
    a.press(1, 1);
    CHECK(a.solved(), "tapping twice undoes it");
    std::printf("Lamplighter 1807\n");
    for (int lvl = 0; lvl < Lamps::LEVELS; lvl++) {
        int n = 300;
        long best = 0;
        for (int i = 0; i < n; i++) {
            Lamps l;
            l.start(lvl, rng);
            CHECK(!l.solved() && l.presses == 0, "set solved");
            if (i == 0 && lvl == 0) CHECK(roundTrip(l), "lamps round trip");
            int b = lampsBest(l);
            CHECK(b > 0 && b <= l.par, "level %d: best %d taps against a par of %d", lvl, b, l.par);
            best += b;
        }
        std::printf("  level %d: par %d, fewest taps needed %.1f on average\n", lvl, lvl == 0 ? 4 : (lvl == 1 ? 6 : 10),
                    (double)best / n);
    }
}

// ---------------------------------------------------------------------------
// The Captain's Mistress
// ---------------------------------------------------------------------------

static void testFourRow() {
    FourRow b;
    CHECK(b.turn == FourRow::YOU && b.winner == FourRow::EMPTY && b.height(3) == 0, "four in a row start");
    for (int i = 0; i < 3; i++) {
        CHECK(b.drop(0), "drop");
        CHECK(b.drop(1), "drop");
    }
    CHECK(b.drop(0) && b.winner == FourRow::YOU && b.line[0] >= 0 && !b.canDrop(2), "four up a column wins");
    CHECK(roundTrip(b), "four in a row round trip");
    FourRow full;
    for (int i = 0; i < FourRow::H; i++) CHECK(full.drop(4), "fill a column");
    CHECK(!full.canDrop(4) && full.height(4) == FourRow::H, "a full column takes no more");

    std::printf("The Captain's Mistress\n");
    Random r(9600);
    double worst[FourRow::LEVELS] = {0, 0, 0};
    const int pairs[3][2] = {{1, 0}, {2, 0}, {2, 1}};
    for (int p = 0; p < 3; p++) {
        int games = 40, wins = 0, draws = 0;
        for (int g = 0; g < games; g++) {
            FourRow f;
            int strong = g % 2 ? FourRow::YOU : FourRow::READER;
            int guard = 0;
            while (f.winner == FourRow::EMPTY && guard++ < 50) {
                int lvl = f.turn == strong ? pairs[p][0] : pairs[p][1];
                std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
                int m = f.bestMove(lvl, r);
                double ms = msSince(t0);
                if (ms > worst[lvl]) worst[lvl] = ms;
                CHECK(f.canDrop(m), "engine chose a full column");
                if (!f.drop(m)) break;
            }
            CHECK(f.winner != FourRow::EMPTY, "game never ended");
            wins += f.winner == strong ? 1 : 0;
            draws += f.winner == FourRow::DRAWN ? 1 : 0;
        }
        std::printf("  level %d beats level %d in %d of %d games (%d drawn)\n", pairs[p][0], pairs[p][1], wins, games, draws);
        CHECK(wins * 100 >= games * 65, "level %d is not clearly stronger than level %d", pairs[p][0], pairs[p][1]);
    }
    std::printf("  slowest move on this machine: %.2f, %.2f and %.1f ms for the three levels\n", worst[0], worst[1], worst[2]);
}

// ---------------------------------------------------------------------------
// MENACE
// ---------------------------------------------------------------------------

// The best reply for the human (noughts), by exhaustive search: +1 if the
// human can force a win, 0 a draw, -1 a loss.
static int menaceValue(uint8_t* b, bool humanToMove) {
    static const uint8_t L[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
    for (int l = 0; l < 8; l++)
        if (b[L[l][0]] && b[L[l][0]] == b[L[l][1]] && b[L[l][0]] == b[L[l][2]]) return b[L[l][0]] == Menace::YOU ? 1 : -1;
    int best = humanToMove ? -2 : 2;
    bool any = false;
    for (int i = 0; i < 9; i++) {
        if (b[i]) continue;
        any = true;
        b[i] = humanToMove ? Menace::YOU : Menace::MACHINE;
        int v = menaceValue(b, !humanToMove);
        b[i] = 0;
        if (humanToMove ? v > best : v < best) best = v;
    }
    return any ? best : 0;
}

static int menaceHumanMove(Menace& m, int style, Random& r) {
    int empty[9], n = 0;
    for (int i = 0; i < 9; i++)
        if (!m.board[i]) empty[n++] = i;
    if (style == 0) return empty[r.below(n)];
    int best = empty[0], bestV = -2;
    for (int i = 0; i < n; i++) {
        m.board[empty[i]] = Menace::YOU;
        int v = menaceValue(m.board, false);
        m.board[empty[i]] = 0;
        if (v > bestV) {
            bestV = v;
            best = empty[i];
        }
    }
    return best;
}

static void testMenace() {
    Random rng(43);
    Menace* m = new Menace();
    m->newGame(rng);
    int pieces = 0;
    for (int i = 0; i < 9; i++) pieces += m->board[i] == Menace::MACHINE ? 1 : 0;
    CHECK(pieces == 1 && m->boxes == 1 && m->used == 1 && m->result == Menace::PLAYING, "the machine opens");
    CHECK(m->beadsLeft() == 9 * 4, "the first box holds four beads for each square");
    CHECK(roundTrip(*m), "menace round trip");

    std::printf("MENACE 1961\n");
    for (int style = 0; style < 2; style++) {
        m->forgetAll();
        int blocks = 6, per = 100;
        std::printf("  against %s: lost by the machine in each hundred games:", style ? "perfect play" : "random play ");
        int firstLost = 0, lastLost = 0, lastDraws = 0;
        for (int blk = 0; blk < blocks; blk++) {
            int lost = 0, drawn = 0;
            for (int g = 0; g < per; g++) {
                m->newGame(rng);
                int guard = 0;
                while (m->result == Menace::PLAYING && guard++ < 10) CHECK(m->play(menaceHumanMove(*m, style, rng), rng), "move refused");
                CHECK(m->result != Menace::PLAYING, "game never ended");
                lost += m->result == Menace::YOU_WON ? 1 : 0;
                drawn += m->result == Menace::DRAWN ? 1 : 0;
            }
            std::printf(" %d", lost);
            if (blk == 0) firstLost = lost;
            lastLost = lost;
            lastDraws = drawn;
        }
        std::printf("  (%d boxes, %d beads)\n", m->boxes, m->beadsLeft());
        CHECK(m->boxes <= 304, "more matchboxes than Michie needed: %d", m->boxes);
        CHECK(m->games == blocks * per && m->historyN == Menace::HISTORY, "tally");
        CHECK(lastLost < firstLost, "the machine did not learn");
        if (style == 1) CHECK(lastLost <= 15 && lastDraws >= 85, "against perfect play it should learn to draw (%d lost)", lastLost);
        if (style == 1) CHECK(roundTrip(*m), "a trained machine round trips");
    }
    delete m;
}

// ---------------------------------------------------------------------------
// Shut the Box
// ---------------------------------------------------------------------------

static void testShutBox() {
    ShutBox s;
    CHECK(s.possible(12) && s.possible(1) && !s.possible(46) && s.openSum() == 45 && !s.mayThrowOne(), "open box");
    s.shut[6] = s.shut[7] = s.shut[8] = true;
    CHECK(s.mayThrowOne() && s.openSum() == 21, "seven, eight and nine down");
    Random rng(45);
    long total = 0, shutBoxes = 0;
    int n = 4000;
    for (int i = 0; i < n; i++) {
        ShutBox g;
        if (i == 0) CHECK(roundTrip(g), "shut the box round trip");
        int steps = 0;
        while (g.phase != ShutBox::OVER && steps++ < 500) {
            if (g.phase == ShutBox::ROLL) {
                g.roll(g.mayThrowOne() && g.openSum() <= 6, rng);
            } else if (g.phase == ShutBox::CHOOSE) {
                // Fewest tiles, highest first.
                int want = g.thrown(), bestMask = 0, bestCount = 99;
                for (int mask = 1; mask < (1 << ShutBox::TILES); mask++) {
                    int sum = 0, count = 0;
                    bool ok = true;
                    for (int t = 0; t < ShutBox::TILES && ok; t++)
                        if (mask & (1 << t)) {
                            ok = !g.shut[t];
                            sum += t + 1;
                            count++;
                        }
                    if (ok && sum == want && (count < bestCount || (count == bestCount && mask > bestMask))) {
                        bestMask = mask;
                        bestCount = count;
                    }
                }
                CHECK(bestMask != 0, "no way to make %d though the box said there was", want);
                for (int t = 0; t < ShutBox::TILES; t++)
                    if (bestMask & (1 << t)) g.pick(t);
                CHECK(g.confirm(), "a correct choice was refused");
            } else {
                g.nextRound();
            }
        }
        CHECK(g.phase == ShutBox::OVER, "game never ended");
        total += g.total;
        shutBoxes += g.boxesShut;
    }
    std::printf("Shut the Box: taking the fewest, highest tiles scores %.1f over five rounds; the box is shut in %.1f%% of rounds\n",
                (double)total / n, 100.0 * shutBoxes / (n * 5.0));
}

// ---------------------------------------------------------------------------
// Nine Holes
// ---------------------------------------------------------------------------

static void testGolf() {
    Random rng(47);
    long strokes = 0, cleared = 0;
    int n = 5000;
    for (int i = 0; i < n; i++) {
        Golf g;
        g.start(rng);
        if (i == 0) {
            std::set<int> pack;
            for (int c = 0; c < Golf::COLS; c++)
                for (int r = 0; r < Golf::ROWS; r++) pack.insert(g.col[c][r]);
            for (int k = 0; k < g.stockN; k++) pack.insert(g.stock[k]);
            pack.insert(g.waste);
            CHECK(pack.size() == 52 && g.left() == 35 && g.stockN == 16, "the deal uses the whole pack once");
            CHECK(roundTrip(g), "golf round trip");
        }
        int steps = 0;
        while (g.phase != Golf::OVER && steps++ < 2000) {
            if (g.phase == Golf::HOLED) {
                cleared += g.left() == 0 ? 1 : 0;
                g.nextHole(rng);
                continue;
            }
            // Plays whatever fits, from the tallest column; otherwise turns a card.
            int best = -1;
            for (int c = 0; c < Golf::COLS; c++)
                if (g.canPlay(c) && (best < 0 || g.height[c] > g.height[best])) best = c;
            if (best >= 0) CHECK(g.play(best), "play refused");
            else CHECK(g.turn(), "nothing to play and nothing to turn, yet the hole goes on");
        }
        CHECK(g.phase == Golf::OVER && g.hole == Golf::HOLES - 1, "round never ended");
        strokes += g.strokes;
    }
    std::printf("Nine Holes: playing whatever fits, tallest column first, leaves %.1f cards a round (par %d); a hole is cleared %.1f%% of the time\n",
                (double)strokes / n, Golf::HOLES * Golf::PAR, 100.0 * cleared / (n * 9.0));
    Golf g;
    g.start(rng);
    g.waste = 12;  // a king
    CHECK(g.fits(11) && g.fits(0) && !g.fits(12) && !g.fits(10), "a queen or an ace goes on a king; a king or a knave does not");
}

// ---------------------------------------------------------------------------
// Damaged saves
// ---------------------------------------------------------------------------
// A saved game with lines changed or missing must either be refused or load
// into something that can still be drawn and played. Each game is played a
// little, saved, damaged and loaded; whatever loads is then played on,
// calling what the screens call. Most useful when built with
// -fsanitize=address,undefined, which turns a bad index into a failure.

template <class M>
static std::vector<std::string> saveLines(M& m) {
    std::vector<std::string> lines;
    FILE* f = tmpfile();
    if (!f) return lines;
    GameArchive w(f, true);
    m.io(w);
    rewind(f);
    char buf[256];
    while (fgets(buf, sizeof(buf), f)) {
        std::string line(buf);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        lines.push_back(line);
    }
    fclose(f);
    return lines;
}

template <class M>
static bool loadLines(M& m, const std::vector<std::string>& lines) {
    FILE* f = tmpfile();
    if (!f) return false;
    for (size_t i = 0; i < lines.size(); i++) {
        fputs(lines[i].c_str(), f);
        fputc('\n', f);
    }
    rewind(f);
    GameArchive r(f, false);
    m.io(r);
    fclose(f);
    return r.ok();
}

static void pokeTrail(Trail& t, Random& r, int steps) {
    for (int i = 0; i < steps && t.phase != Trail::OVER; i++) {
        volatile int sink = Trail::stopMile(t.stop) + Trail::stopKind(t.stop) + t.fort() + t.eats() + t.fordRisk() + t.floatRisk() + t.score();
        for (int a = 0; a < 4; a++) sink = sink + t.milesFor(a) + Trail::price(a, t.fort()) + (t.can(a) ? 1 : 0) + (t.canCross(a) ? 1 : 0);
        (void)sink;
        trailTurn(t, r.below(3), r);
    }
}

static void pokeOdyssey(Odyssey& o, Random& r, int steps) {
    for (int i = 0; i < steps && o.end == Odyssey::NONE; i++) {
        int mode = r.below(3), task = r.below(4);
        volatile int sink = o.correctChance(mode) + o.checklistRisk() + o.score() + Odyssey::amps(mode) + Odyssey::waterFor(mode);
        (void)sink;
        o.stand(mode, o.can(task) ? task : (int)Odyssey::SLEEP, r);
    }
}

static void pokeBubble(Bubble& b, Random& r, int steps) {
    for (int i = 0; i < steps && !b.over; i++) {
        int what = r.below(6);
        if (what == 0) b.buy(r.below(12));
        else if (what == 1) b.sell(r.below(12));
        else if (what == 2 && b.canBorrow()) b.borrow();
        else if (what == 3) b.repay();
        volatile int sink = b.worth() + b.canBuy() + (b.crashed() ? 1 : 0);
        (void)sink;
        b.next(r);
    }
}

static void pokeStall(Stall& s, Random& r, int steps) {
    for (int i = 0; i < steps && !s.over; i++) {
        s.adjustDozens(r.below(21) - 10);
        s.adjustPrice(r.below(5) - 2);
        s.adjustBoards(r.below(3) - 1);
        volatile int sink = s.cost() + s.stock() + s.dozenCost() + s.crowd();
        (void)sink;
        s.open(r);
    }
}

static void pokeMortar(Mortar& m, Random& r, int steps) {
    for (int i = 0; i < steps && m.phase != Mortar::OVER; i++) {
        m.adjustElevation(r.below(7) - 3);
        m.adjustCharge(r.below(5) - 2);
        volatile int sink = Mortar::stillAirRange(m.elevation, m.charge);
        for (int k = 0; k < m.shots && k < Mortar::SHOTS; k++) sink = sink + m.fell[k];
        (void)sink;
        if (m.phase == Mortar::AIMING) {
            int before = m.shots;
            m.fire(r);
            CHECK(m.shots == before + 1, "the mortar is aimed but will not fire (shot %d)", before);
            if (m.shots != before + 1) return;
        } else {
            m.next(r);
        }
    }
}

static void pokeFire(Fire& f, Random& r, int steps) {
    for (int i = 0; i < steps && !f.over(); i++) {
        for (int k = 0; k < 3; k++) {
            int c = r.below(Fire::CELLS);
            if (r.below(2)) f.pull(c);
            else f.soak(c);
        }
        volatile int sink = f.score() + f.standing() + f.burning() + f.spreadChance(r.below(Fire::CELLS), r.below(Fire::CELLS)) +
                            Fire::actionsOn(f.turn);
        for (int k = 0; k < Fire::LANDMARKS; k++) sink = sink + f.cell[Fire::landmark(k)];
        (void)sink;
        f.pass(r);
    }
}

static void pokeMorse(Morse& m, Random& r, int steps) {
    for (int i = 0; i < steps * 8 && m.phase != Morse::OVER; i++) {
        const char* letters = Morse::alphabet(m.level);
        int n = (int)strlen(letters);
        volatile int sink = (int)strlen(m.text) + m.accuracy() + (int)strlen(Morse::code(m.wanted()));
        (void)sink;
        if (m.phase == Morse::RECEIVING) m.key(r.below(3) || n == 0 ? m.wanted() : letters[r.below(n)]);
        else m.next(r);
    }
}

static void pokeBlackBox(BlackBox& b, Random& r, int steps) {
    for (int i = 0; i < steps; i++) {
        int x, y, dx, dy;
        for (int p = 0; p < BlackBox::PORTS; p++) {
            BlackBox::port(p, x, y, dx, dy);
            volatile int sink = BlackBox::portAt(x, y) + b.trace(p) + b.result[p] + b.label[p];
            (void)sink;
        }
        b.fire(r.below(BlackBox::PORTS));
        b.toggle(r.below(BlackBox::CELLS));
        volatile int sink = b.marks() + b.points() + b.wrong();
        (void)sink;
        if (r.below(10) == 0) b.declare();
    }
}

static void pokeCryptogram(Cryptogram& g, Random& r, int steps) {
    for (int i = 0; i < steps; i++) {
        const char* text = Cryptogram::text(g.quote);
        volatile int sink = (int)strlen(Cryptogram::author(g.quote)) + g.left();
        for (const char* p = text; *p; p++) {
            if (*p < 'A' || *p > 'Z') continue;
            int c = g.cipher(*p) - 'A';
            CHECK(c >= 0 && c < 26, "cipher letter %d out of range", c);
            if (c < 0 || c >= 26) return;
            sink = sink + g.guess[c] + (g.given[c] ? 1 : 0) + g.plainFor(c) + (g.used(c) ? 1 : 0);
        }
        (void)sink;
        if (g.solved) return;
        if (r.below(3)) g.assign(r.below(26), r.below(26));
        else g.hint(r);
    }
}

static void pokeNonogram(Nonogram& n, Random& r, int steps) {
    int runs[Nonogram::MAX_RUNS + 1];
    for (int i = 0; i < steps; i++) {
        volatile int sink = n.solved() ? 1 : 0;
        for (int k = 0; k < n.side; k++)
            sink = sink + n.clue(true, k, runs) + n.clue(false, k, runs) + n.laid(true, k, runs) + n.laid(false, k, runs) +
                   (n.lineDone(true, k) ? 1 : 0) + (n.lineDone(false, k) ? 1 : 0);
        (void)sink;
        n.set(r.below(n.side), r.below(n.side), r.below(3));
    }
}

static void pokeLamps(Lamps& l, Random& r, int steps) {
    for (int i = 0; i < steps; i++) {
        volatile int sink = l.dark() + (l.solved() ? 1 : 0);
        (void)sink;
        l.press(r.below(l.side), r.below(l.side));
    }
}

static void pokeFourRow(FourRow& f, Random& r, int steps) {
    // As the app plays it: the reader answers at once, so the game always rests on the player's turn.
    for (int i = 0; i < steps && f.winner == FourRow::EMPTY; i++) {
        volatile int sink = 0;
        for (int c = 0; c < FourRow::W; c++) sink = sink + f.height(c) + (f.canDrop(c) ? 1 : 0);
        (void)sink;
        CHECK(f.turn == FourRow::YOU, "a game that is not over is waiting for the reader");
        if (f.turn != FourRow::YOU) break;
        if (!f.drop(r.below(FourRow::W)) || f.winner != FourRow::EMPTY) continue;
        int m = f.bestMove(r.below(8) == 0 ? 2 : r.below(2), r);
        bool dropped = m >= 0 && f.drop(m);
        CHECK(dropped, "the reader has no move in a game that is not over");
        if (!dropped) break;
    }
    for (int k = 0; k < 4; k++) {
        volatile int sink = f.line[k] >= 0 ? f.cell[f.line[k]] : 0;
        (void)sink;
    }
}

static void pokeMenace(Menace& m, Random& r, int steps) {
    for (int i = 0; i < steps; i++) {
        volatile int sink = m.beadsLeft() + m.change;
        for (int c = 0; c < 9; c++) sink = sink + m.shown[c] + m.board[c];
        for (int k = 0; k < m.historyN; k++) sink = sink + m.history[k];
        (void)sink;
        if (m.result != Menace::PLAYING || !m.begun()) {
            m.newGame(r);
        } else {
            bool room = false;
            for (int c = 0; c < 9; c++) room = room || m.board[c] == Menace::EMPTY;
            CHECK(room, "a game of noughts and crosses still going has no square free");
            if (!room) return;
            m.play(r.below(9), r);
        }
    }
}

static void pokeShutBox(ShutBox& b, Random& r, int steps) {
    for (int i = 0; i < steps * 3 && b.phase != ShutBox::OVER; i++) {
        volatile int sink = b.thrown() + b.openSum() + b.pickedSum() + (b.mayThrowOne() ? 1 : 0) + (b.possible(b.thrown()) ? 1 : 0);
        (void)sink;
        if (b.phase == ShutBox::ROLL) {
            b.roll(r.below(2) == 0, r);
        } else if (b.phase == ShutBox::CHOOSE) {
            if (b.pickedSum() == b.thrown()) {
                b.confirm();
            } else {
                // Any choice that makes the throw, starting from none picked.
                for (int t = 0; t < ShutBox::TILES; t++)
                    if (b.picked[t]) b.pick(t);
                for (int mask = 1; mask < (1 << ShutBox::TILES); mask++) {
                    int sum = 0;
                    bool ok = true;
                    for (int t = 0; t < ShutBox::TILES; t++)
                        if (mask & (1 << t)) {
                            ok = ok && !b.shut[t];
                            sum += t + 1;
                        }
                    if (ok && sum == b.thrown()) {
                        for (int t = 0; t < ShutBox::TILES; t++)
                            if (mask & (1 << t)) b.pick(t);
                        break;
                    }
                }
                bool shut = b.confirm();
                CHECK(shut, "the box wants tiles chosen for a throw of %d that they cannot make", b.thrown());
                if (!shut) return;
            }
        } else {
            b.nextRound();
        }
    }
}

static void pokeGolf(Golf& g, Random& r, int steps) {
    for (int i = 0; i < steps * 4 && g.phase != Golf::OVER; i++) {
        volatile int sink = g.left() + (g.stuck() ? 1 : 0);
        for (int c = 0; c < Golf::COLS; c++) {
            sink = sink + (g.canPlay(c) ? 1 : 0);
            for (int k = 0; k < g.height[c]; k++) sink = sink + Golf::rank(g.col[c][k]) + Golf::suit(g.col[c][k]);
        }
        (void)sink;
        if (g.phase == Golf::HOLED) g.nextHole(r);
        else if (!g.play(r.below(Golf::COLS)) && r.below(3) == 0 && !g.turn()) {
            // Nothing to turn: a column must still be playable, or the hole would have ended.
            bool any = false;
            for (int c = 0; c < Golf::COLS; c++) any = any || g.canPlay(c);
            CHECK(any, "a hole still being played has no card to play and none to turn");
            if (!any) return;
        }
    }
}

static void startTrail(Trail& t, Random& r) { t.start(r.below(3), r); }
static void startOdyssey(Odyssey& o, Random& r) { o.start(r); }
static void startBubble(Bubble& b, Random& r) { b.start(r); }
static void startStall(Stall& s, Random& r) { s.start(r); }
static void startMortar(Mortar& m, Random& r) { m.start(r); }
static void startFire(Fire& f, Random& r) { f.start(r); }
static void startMorse(Morse& m, Random& r) { m.start(r.below(Morse::LEVELS), r); }
static void startBlackBox(BlackBox& b, Random& r) { b.start(r.below(BlackBox::LEVELS), r); }
static void startCryptogram(Cryptogram& g, Random& r) { g.start(r.below(Cryptogram::quoteCount()), r); }
static void startNonogram(Nonogram& n, Random& r) { n.generate(r.below(Nonogram::LEVELS), r); }
static void startLamps(Lamps& l, Random& r) { l.start(r.below(Lamps::LEVELS), r); }
static void startFourRow(FourRow& f, Random&) { f.start(); }
static void startMenace(Menace& m, Random& r) { m.newGame(r); }
static void startShutBox(ShutBox& b, Random&) { b.start(); }
static void startGolf(Golf& g, Random& r) { g.start(r); }

template <class M>
static void fuzzSaves(const char* name, void (*begin)(M&, Random&), void (*poke)(M&, Random&, int), int rounds, uint32_t seed) {
    static const char* const kJunk[] = {"-1", "0",  "1",   "2",      "3",  "5",   "9",  "17",         "52",        "99",
                                        "255", "256", "1000", "100000", "-7", "-100000", "2147483647", "-2147483648", "x",
                                        "",    "1.5", "nan",  "0 0 0 0 0 0 0 0 0 0", "19682 255 255 255 255 255 255 255 255 255"};
    const int nJunk = (int)(sizeof(kJunk) / sizeof(kJunk[0]));
    Random rng(seed);
    int loaded = 0;
    for (int i = 0; i < rounds; i++) {
        // A game played for a while, sometimes to its end. Its own save must load.
        M* good = new M();
        begin(*good, rng);
        poke(*good, rng, rng.below(4) == 0 ? rng.below(80) : rng.below(12));
        std::vector<std::string> lines = saveLines(*good);
        delete good;
        if (lines.empty()) {
            CHECK(false, "%s: nothing saved", name);
            return;
        }
        M* same = new M();
        bool reloads = loadLines(*same, lines);
        delete same;
        if (!reloads) {
            std::string all;
            for (size_t k = 0; k < lines.size() && k < 40; k++) all += lines[k] + " ";
            CHECK(false, "%s: a save made in play is refused: %s", name, all.c_str());
            return;
        }
        int edits = 1 + rng.below(3);
        for (int e = 0; e < edits; e++) lines[rng.below((int)lines.size())] = kJunk[rng.below(nJunk)];
        if (rng.below(12) == 0) lines.resize((size_t)rng.below((int)lines.size()));
        M* m = new M();
        if (loadLines(*m, lines)) {
            loaded++;
            poke(*m, rng, 40);
            CHECK(roundTrip(*m), "%s: a damaged save that loaded does not save and load again", name);
        }
        delete m;
    }
    std::printf("  %-10s %4d of %d damaged saves loaded, and were played on\n", name, loaded, rounds);
}

static void testDamagedSaves() {
    {
        // The last leg, past the last fort, is an ordinary place to stop for the night.
        Random rng(77);
        int lastLegs = 0;
        for (int i = 0; i < 200; i++) {
            Trail t;
            t.start(1, rng);
            int steps = 0;
            while (t.phase != Trail::OVER && steps++ < 500) {
                trailTurn(t, 0, rng);
                if (t.phase == Trail::ROAD && t.stop >= Trail::STOPS) {
                    lastLegs++;
                    CHECK(roundTrip(t), "a wagon on the last leg cannot be saved and loaded");
                    break;
                }
            }
        }
        CHECK(lastLegs > 100, "few wagons reached the last leg (%d of 200)", lastLegs);

        Bubble b;
        b.start(rng);
        std::vector<std::string> lines = saveLines(b);
        lines[0] = std::to_string((int)Bubble::TURNS);  // the year's last fortnight, yet not over
        Bubble loaded;
        CHECK(!loadLines(loaded, lines), "a year at its end but not over should be refused");
        Mortar m;
        m.start(rng);
        lines = saveLines(m);
        lines[2] = "6";  // a wind the beach has no word for
        Mortar gun;
        CHECK(!loadLines(gun, lines), "a wind beyond a storm should be refused");
    }
    std::printf("Damaged saves\n");
    const int n = 3000;
    fuzzSaves<Trail>("trail", startTrail, pokeTrail, n, 101);
    fuzzSaves<Odyssey>("odyssey", startOdyssey, pokeOdyssey, n, 102);
    fuzzSaves<Bubble>("bubble", startBubble, pokeBubble, n, 103);
    fuzzSaves<Stall>("stall", startStall, pokeStall, n, 104);
    fuzzSaves<Mortar>("mortar", startMortar, pokeMortar, n, 105);
    fuzzSaves<Fire>("fire", startFire, pokeFire, n, 106);
    fuzzSaves<Morse>("morse", startMorse, pokeMorse, n, 107);
    fuzzSaves<BlackBox>("blackbox", startBlackBox, pokeBlackBox, n, 108);
    fuzzSaves<Cryptogram>("cipher", startCryptogram, pokeCryptogram, n, 109);
    fuzzSaves<Nonogram>("mosaic", startNonogram, pokeNonogram, n, 110);
    fuzzSaves<Lamps>("lamps", startLamps, pokeLamps, n, 111);
    fuzzSaves<FourRow>("fourrow", startFourRow, pokeFourRow, n / 3, 112);
    fuzzSaves<Menace>("menace", startMenace, pokeMenace, n / 3, 113);
    fuzzSaves<ShutBox>("shutbox", startShutBox, pokeShutBox, n, 114);
    fuzzSaves<Golf>("golf", startGolf, pokeGolf, n, 115);
}

int main(int argc, char** argv) {
    struct Section {
        const char* name;
        void (*run)();
    };
    const Section sections[] = {
        {"trail", testTrail},     {"odyssey", testOdyssey},   {"bubble", testBubble},   {"stall", testStall},
        {"mortar", testMortar},   {"fire", testFire},         {"morse", testMorse},     {"blackbox", testBlackBox},
        {"cipher", testCryptogram}, {"mosaic", testNonogram}, {"lamps", testLamps},     {"fourrow", testFourRow},
        {"menace", testMenace},   {"shutbox", testShutBox},   {"golf", testGolf},
        {"saves", testDamagedSaves},
    };
    for (size_t i = 0; i < sizeof(sections) / sizeof(sections[0]); i++) {
        bool wanted = argc < 2;
        for (int a = 1; a < argc; a++) wanted = wanted || strcmp(argv[a], sections[i].name) == 0;
        if (!wanted) continue;
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        sections[i].run();
        std::fflush(stdout);
        if (msSince(t0) > 5000) std::printf("  (%s took %.0f s)\n", sections[i].name, msSince(t0) / 1000);
    }
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("All game rule checks passed\n");
    return 0;
}
