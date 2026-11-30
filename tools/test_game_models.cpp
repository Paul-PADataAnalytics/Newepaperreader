// Host-side checks and balance figures for the games in GameModels.
//
//   g++ -std=c++11 -O2 -Iinclude -o test_game_models tools/test_game_models.cpp
//       src/apps/GameModels.cpp && ./test_game_models
// (one command line; name sections to run only those, e.g. "balloon hansa")
//
// Exits non-zero if a rule check fails. The Monte Carlo sections print how
// each story game plays out for a few simple strategies; the numbers quoted
// in GameModels.cpp and manual/10_games.md come from here.

#include "GameArchive.h"
#include "GameModels.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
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
    M copy;
    for (int pass = 0; pass < 2; pass++) {
        FILE* f = tmpfile();
        if (!f) return false;
        GameArchive w(f, true);
        (pass == 0 ? m : copy).io(w);
        long size = ftell(f);
        rewind(f);
        text[pass].resize((size_t)size);
        if (size > 0 && fread(&text[pass][0], 1, (size_t)size, f) != (size_t)size) {
            fclose(f);
            return false;
        }
        if (pass == 0) {
            rewind(f);
            GameArchive r(f, false);
            copy.io(r);
            if (!r.ok()) {
                fclose(f);
                return false;
            }
        }
        fclose(f);
    }
    return text[0] == text[1];
}

// ---------------------------------------------------------------------------
// Archive
// ---------------------------------------------------------------------------

static void testArchive() {
    FILE* f = tmpfile();
    {
        GameArchive w(f, true);
        w.tag("demo 1");
        int a = -42;
        bool b = true;
        float c = 1234.5f;
        std::string s = "two\nlines";
        std::vector<std::string> v;
        v.push_back("alpha");
        v.push_back("");
        v.push_back("gamma delta");
        uint8_t arr[3] = {1, 2, 250};
        w(a); w(b); w(c); w(s); w(v); w(arr);
        CHECK(w.ok(), "archive write failed");
    }
    rewind(f);
    {
        GameArchive r(f, false);
        r.tag("demo 1");
        int a = 0;
        bool b = false;
        float c = 0;
        std::string s;
        std::vector<std::string> v;
        uint8_t arr[3] = {0, 0, 0};
        r(a); r(b); r(c); r(s); r(v); r(arr);
        CHECK(r.ok(), "archive read failed");
        CHECK(a == -42 && b && c == 1234.5f, "archive scalars");
        CHECK(s == "two lines", "archive string: '%s'", s.c_str());
        CHECK(v.size() == 3 && v[0] == "alpha" && v[1].empty() && v[2] == "gamma delta", "archive vector");
        CHECK(arr[0] == 1 && arr[2] == 250, "archive array");
        int more = 7;
        r(more);
        CHECK(!r.ok() && more == 7, "reading past the end must fail and leave the value alone");
    }
    rewind(f);
    {
        GameArchive r(f, false);
        r.tag("demo 2");
        CHECK(!r.ok(), "a different tag must fail");
    }
    fclose(f);
    f = tmpfile();
    fputs("nan\ninf\n1e30\n2.5\n", f);
    rewind(f);
    for (int i = 0; i < 4; i++) {
        GameArchive r(f, false);
        float v = 1.0f;
        for (int skip = 0; skip < i; skip++) {
            std::string s;
            r(s);
        }
        r(v);
        CHECK(r.ok() == (i == 3) && v == (i == 3 ? 2.5f : 1.0f), "float %d: only finite, sane values load", i);
        rewind(f);
    }
    fclose(f);
    f = tmpfile();
    fputs("12\nabc\n", f);
    rewind(f);
    {
        GameArchive r(f, false);
        int v = 3;
        r.ranged(v, 0, 10);
        CHECK(!r.ok() && v == 3, "out-of-range value must fail");
    }
    fclose(f);
}

// ---------------------------------------------------------------------------
// Channel Balloon
// ---------------------------------------------------------------------------

// 0: careful - climbs for a better wind while there is lift to spare.
// 1: timid - only throws anything out when about to touch the sea.
// 2: high - rides as high as she will go.
static int balloonBot(const Balloon& b, int style) {
    if (style == 2) return b.can(Balloon::DROP_ONE) ? Balloon::DROP_ONE : Balloon::HOLD;
    if (b.alt <= 1 && style == 0 && b.can(Balloon::DROP_TWO) && b.lift() > 2) return Balloon::DROP_TWO;
    if (b.alt <= 1) return b.can(Balloon::DROP_ONE) ? Balloon::DROP_ONE : Balloon::HOLD;
    if (style == 1) return Balloon::HOLD;
    // Weigh each band within reach: its wind, the sand it costs to get
    // there, how fast it leaks, and how close it is to the water.
    const int acts[4] = {Balloon::HOLD, Balloon::DROP_ONE, Balloon::DROP_TWO, Balloon::VALVE};
    const int rise[4] = {0, 1, 2, -1};
    int best = Balloon::HOLD;
    double bestValue = -1e9;
    for (int i = 0; i < 4; i++) {
        if (!b.can(acts[i])) continue;
        int to = b.alt + rise[i];
        int cost = rise[i] > 0 ? rise[i] : 0;
        if (to < 2 || (cost && b.lift() - cost < 2)) continue;
        double value = b.wind[to] - 0.9 * cost - 0.25 * (to - 2) - (to == 2 ? 2.5 : 0.0);
        if (value > bestValue) {
            bestValue = value;
            best = acts[i];
        }
    }
    return best;
}

static void testBalloon() {
    Random rng(7);
    Balloon b;
    b.start(rng);
    CHECK(b.alt == 3 && b.dist == 0 && b.lift() == Balloon::SAND + Balloon::ITEMS, "balloon start");
    CHECK(!b.can(Balloon::DROP_TWO) || b.alt < Balloon::BANDS - 2, "drop two needs headroom");
    int lift = b.lift();
    b.step(Balloon::DROP_ONE, rng);
    CHECK(b.lift() == lift - 1 && b.thrown[0] == Balloon::SANDBAG && b.turn == 1, "drop one");
    CHECK(roundTrip(b), "balloon round trip");

    const char* names[3] = {"careful", "timid", "always high"};
    std::printf("Channel Balloon (20000 flights each)\n");
    for (int style = 0; style < 3; style++) {
        int n = 20000, landed = 0;
        long items = 0, score = 0, turns = 0, bare = 0;
        Random r(1000 + style);
        for (int i = 0; i < n; i++) {
            Balloon g;
            g.start(r);
            int guard = 0;
            while (g.outcome == Balloon::FLYING && guard++ < 200) g.step(balloonBot(g, style), r);
            CHECK(g.outcome != Balloon::FLYING, "balloon flight never ended");
            if (g.outcome == Balloon::LANDED) {
                landed++;
                items += g.items;
                turns += g.turn;
                if (g.items == 0) bare++;
            }
            score += g.score();
        }
        std::printf("  %-12s reaches France %4.1f%%, %.1f belongings left, %.1f turns, in underclothes %4.1f%%, "
                    "mean score %.0f\n",
                    names[style], 100.0 * landed / n, landed ? (double)items / landed : 0.0,
                    landed ? (double)turns / landed : 0.0, 100.0 * bare / n, (double)score / n);
        if (style == 0) CHECK(landed > n * 60 / 100 && landed < n * 95 / 100, "careful balloon play out of band");
    }
}

// ---------------------------------------------------------------------------
// Summit 1924
// ---------------------------------------------------------------------------

// 0: cautious - sleeps high, rests low, and turns back on the ridge unless
//    even the worst case leaves enough to get down.
// 1: rush - climbs whenever the weather allows and goes on to the end.
// 2: bold - as cautious, but goes on while the likely cost can be met.
static int everestBot(const Everest& e, int style) {
    if (e.phase == Everest::RIDGE) {
        if (style == 1) return Everest::GO_ON;
        int lo, hi;
        e.legCost(lo, hi);
        if (style == 2) return e.strength - (lo + hi) / 2 - 5 * (e.stage + 1) > 2 ? Everest::GO_ON : Everest::TURN_BACK;
        int down = 6 * (e.stage + 1) + (e.hour + 3 + e.stage + 1 > 19 ? 15 : 0);
        return e.strength - hi - down > 2 ? Everest::GO_ON : Everest::TURN_BACK;
    }
    if (style == 1) {
        if (e.can(Everest::ASSAULT)) return Everest::ASSAULT;
        return e.can(Everest::CLIMB) ? Everest::CLIMB : Everest::REST;
    }
    // Strength wanted on the morning of the attempt.
    int need = style == 2 ? (e.oxygen ? 46 : 60) : (e.oxygen ? 48 : 64);
    if (e.pos == Everest::CAMP6) {
        if (e.can(Everest::ASSAULT) && e.strength >= need + (e.weather == Everest::WIND ? 16 : 0))
            return Everest::ASSAULT;
        if (e.strength >= need + 8) return Everest::REST;  // wait a day for the weather
        return Everest::DOWN;
    }
    if (e.accl < Everest::CAMP6) {
        // Getting used to the height: as high as strength allows, a night
        // there, then down to the North Col to recover.
        int floor = e.pos >= Everest::CAMP5 ? 30 : (e.pos == Everest::CAMP4 ? 74 : 50);
        if (e.can(Everest::CLIMB) && e.strength - e.climbCost() >= floor) return Everest::CLIMB;
        if (e.pos >= Everest::CAMP5) return Everest::DOWN;
        return Everest::REST;
    }
    // The push: rest at the North Col until strong, then go straight up.
    if (e.pos < Everest::CAMP4) return e.can(Everest::CLIMB) && e.strength >= 70 ? Everest::CLIMB : Everest::REST;
    if (e.pos == Everest::CAMP4) {
        bool strong = e.strength >= 96 || (e.strength >= 86 && e.day >= 17);
        return strong && e.can(Everest::CLIMB) && e.forecast != Everest::STORM ? Everest::CLIMB : Everest::REST;
    }
    if (e.can(Everest::CLIMB) && e.strength - e.climbCost() >= need + 4) return Everest::CLIMB;
    if (e.weather == Everest::STORM && e.strength >= need + 30) return Everest::REST;
    return Everest::DOWN;
}

static void testEverest() {
    Random rng(11);
    Everest e;
    e.start(true, rng);
    CHECK(e.pos == Everest::BASE && e.strength == 100 && e.phase == Everest::CAMP, "everest start");
    CHECK(!e.can(Everest::ASSAULT) && !e.can(Everest::DOWN), "nothing to descend from base");
    CHECK(roundTrip(e), "everest round trip");
    CHECK(Everest::campFeet(Everest::CAMP6) < Everest::stageFeet(0), "camp VI lies below the ridge");

    const char* names[3] = {"cautious", "rush", "bold"};
    int summits[2][3] = {{0, 0, 0}, {0, 0, 0}};
    std::printf("Summit 1924 (20000 expeditions each)\n");
    for (int oxygen = 1; oxygen >= 0; oxygen--) {
        for (int style = 0; style < 3; style++) {
            int n = 20000, ends[5] = {0, 0, 0, 0, 0};
            long height = 0, score = 0, days = 0;
            Random r(2000 + style * 2 + oxygen);
            for (int i = 0; i < n; i++) {
                Everest g;
                g.start(oxygen != 0, r);
                int guard = 0;
                while (g.phase != Everest::OVER && guard++ < 400) {
                    int a = everestBot(g, style);
                    if (!g.can(a)) a = g.phase == Everest::RIDGE ? Everest::TURN_BACK : Everest::REST;
                    g.act(a, r);
                }
                CHECK(g.phase == Everest::OVER, "expedition never ended");
                CHECK(g.strength <= 100, "strength over 100");
                ends[g.end]++;
                height += g.highest;
                score += g.score();
                days += g.day;
            }
            summits[oxygen][style] = ends[Everest::SUMMIT];
            std::printf("  %-8s %-10s summit %4.1f%%, withdrew %4.1f%%, carried down %4.1f%%, lost %4.1f%%, "
                        "mean height %ld ft, score %ld\n",
                        names[style], oxygen ? "oxygen" : "no oxygen", 100.0 * ends[Everest::SUMMIT] / n,
                        100.0 * ends[Everest::WITHDREW] / n, 100.0 * ends[Everest::CARRIED] / n,
                        100.0 * ends[Everest::LOST] / n, height / n, score / n);
            if (style == 0 && oxygen)
                CHECK(ends[Everest::SUMMIT] > n * 15 / 100 && ends[Everest::SUMMIT] < n * 60 / 100,
                      "cautious climber with oxygen out of band");
            if (style == 0) CHECK(ends[Everest::LOST] < n * 8 / 100, "cautious climber lost too often");
            if (style == 1) CHECK(ends[Everest::SUMMIT] < n * 10 / 100, "rushing must not work");
        }
    }
    CHECK(summits[1][2] > summits[1][0] && summits[0][2] > summits[0][0], "boldness on the ridge should pay");
    CHECK(summits[1][2] > 2 * summits[0][2], "oxygen should make the summit much likelier");
}

// ---------------------------------------------------------------------------
// Ten Harvests
// ---------------------------------------------------------------------------

static void testSumer() {
    Random rng(3);
    Sumer s;
    s.start(rng);
    CHECK(s.people == 100 && s.grain == 2800 && s.land == 1000, "sumer start");
    CHECK(s.planFeed == 2000 && s.grainLeft() >= 0 && s.planPlant <= 1000, "default plan: feed %d plant %d left %d",
          s.planFeed, s.planPlant, s.grainLeft());
    s.adjustLand(1000000);
    CHECK(s.grainLeft() >= 0 && s.planLand >= 0, "cannot buy more land than the grain pays for");
    s.adjustLand(-10000000);
    CHECK(s.planLand == -s.land && s.planPlant == 0, "selling all the land leaves nothing to sow");
    s.defaultPlan();
    s.adjustFeed(-100000);
    CHECK(s.planFeed == 0, "feed floor");
    s.adjustFeed(100000);
    CHECK(s.planFeed <= s.people * Sumer::RATION && s.grainLeft() >= 0, "feed ceiling");
    CHECK(roundTrip(s), "sumer round trip");
    // Starving more than 45% in a year ends the reign.
    s.start(rng);
    s.planFeed = 0;
    s.commit(rng);
    CHECK(s.deposed && s.over && s.rating() == 0 && s.score() == 0, "starving everyone gets you deposed");

    std::printf("Ten Harvests (20000 reigns each)\n");
    for (int style = 0; style < 2; style++) {
        int n = 20000, rate[4] = {0, 0, 0, 0}, deposed = 0;
        long score = 0;
        Random r(3000 + style);
        for (int i = 0; i < n; i++) {
            Sumer g;
            g.start(r);
            int guard = 0;
            while (!g.over && guard++ < 20) {
                if (style == 1) {
                    // A careful steward: sells land in a lean year so that nobody
                    // starves and the fields are sown; buys it when it is cheap
                    // and the granary is full.
                    int need = g.people * Sumer::RATION + Sumer::seed(g.people * Sumer::TILL);
                    if (g.grain < need) {
                        g.adjustLand(-((need - g.grain) / g.price + 1));
                    } else if (g.price <= 20 && g.grain > need + 1200) {
                        g.adjustLand((g.grain - need - 1200) / g.price);
                    }
                    g.adjustFeed(1 << 28);
                    g.adjustPlant(1 << 28);
                }
                CHECK(g.grainLeft() >= 0, "plan overspends the granary");
                g.commit(r);
                CHECK(g.grain >= 0 && g.people >= 0 && g.land >= 0, "negative stores");
            }
            CHECK(g.over, "reign never ended");
            rate[g.rating()]++;
            deposed += g.deposed ? 1 : 0;
            score += g.score();
        }
        std::printf("  %-14s deposed %4.1f%%; ratings 0-3: %4.1f%% %4.1f%% %4.1f%% %4.1f%%; mean score %ld\n",
                    style ? "careful" : "as proposed", 100.0 * deposed / n, 100.0 * rate[0] / n,
                    100.0 * rate[1] / n, 100.0 * rate[2] / n, 100.0 * rate[3] / n, score / n);
    }
}

// ---------------------------------------------------------------------------
// Eagle 1969
// ---------------------------------------------------------------------------

// Most fuel that can be left after a landing no faster than `limit`,
// searching every sequence of burns (states merged on a fine grid).
static std::map<long, float> g_landerSeen;
static float landerBest(const Lander& l, float limit) {
    if (l.state != Lander::FLYING) return l.impact <= limit ? l.fuel : -1.0f;
    if (l.alt > 9000.0f || l.vel < -40.0f || l.time > 400.0f) return -1.0f;
    long key = (long)(l.alt / 10.0f) * 100000L + (long)(l.vel + 60.0f);
    std::map<long, float>::iterator it = g_landerSeen.find(key);
    if (it != g_landerSeen.end() && it->second >= l.fuel) return -1.0f;
    g_landerSeen[key] = l.fuel;
    float best = -1.0f;
    for (int t = Lander::THROTTLES - 1; t >= 0; t--) {
        float v = landerBest(l.after(t), limit);
        if (v > best) best = v;
    }
    return best;
}

static void testLander() {
    Lander l;
    l.start(1);
    CHECK(l.state == Lander::FLYING && l.fuel == Lander::startFuel(1), "lander start");
    Lander coast = l.after(0);
    CHECK(coast.alt < l.alt && coast.vel > l.vel && coast.fuel == l.fuel, "coasting falls faster and burns nothing");
    Lander full = l.after(5);
    CHECK(full.vel < l.vel && full.fuel < l.fuel, "a full burn slows her");
    // Free fall all the way is a crash.
    Lander fall = l;
    int guard = 0;
    while (fall.state == Lander::FLYING && guard++ < 100) fall.burn(0);
    CHECK(fall.state == Lander::CRASHED && fall.alt == 0, "free fall must crash (impact %.0f)", fall.impact);
    // Out of fuel: the engine stops part-way through the turn.
    Lander dry = l;
    dry.fuel = 5.0f;
    Lander after = dry.after(5);
    CHECK(after.fuel == 0.0f && after.vel > dry.vel, "dry tanks");
    CHECK(roundTrip(l), "lander round trip");

    std::printf("Eagle 1969\n");
    Lander probe;
    probe.start(0);
    probe.fuel = 1000.0f;
    g_landerSeen.clear();
    float soft = landerBest(probe, 12.0f);
    g_landerSeen.clear();
    float perfect = landerBest(probe, 5.0f);
    CHECK(soft > 0 && perfect > 0, "no landing found");
    float need = 1000.0f - soft, needPerfect = 1000.0f - perfect;
    std::printf("  least fuel for a safe landing %.0f, for a perfect one %.0f\n", need, needPerfect);
    for (int lvl = 0; lvl < Lander::LEVELS; lvl++) {
        float f = Lander::startFuel(lvl);
        std::printf("  level %d: %.0f fuel, margin %.0f%% over the least possible\n", lvl, f, 100.0f * (f - need) / need);
        CHECK(f > needPerfect * 1.04f, "level %d cannot be landed perfectly with any margin", lvl);
    }
}

// ---------------------------------------------------------------------------
// Hansa
// ---------------------------------------------------------------------------

// 0: plain - fills up with whatever is cheapest here against its usual
//    price, carries it to where it usually sells best.
// 1: canny - weighs every good and port by profit per week, and believes rumours.
static void hansaTurn(Hansa& h, int style, Random& r) {
    if (h.phase == Hansa::PIRATES) {
        h.pirates(h.cargo() * 20 > h.marks ? Hansa::RUN : Hansa::PAY, r);
        return;
    }
    h.sellAll();
    if (!h.canSailAnywhere()) {
        h.layUp();
        return;
    }
    int bestGood = -1, bestPort = -1;
    long bestValue = 0;
    for (int to = 0; to < Hansa::PORTS; to++) {
        if (!h.canSail(to)) continue;
        for (int g = 0; g < Hansa::GOODS; g++) {
            int there = Hansa::usual(to, g);
            if (style == 1 && h.rumourPort == to && h.rumourGood == g) there = there * 3 / 2;
            int qty = h.marks / h.price[g];
            if (qty > Hansa::HOLD) qty = Hansa::HOLD;
            long profit = (long)(there - h.price[g]) * qty;
            long value = style == 1 ? profit * 10 / Hansa::weeksBetween(h.port, to) : profit;
            if (value > bestValue) {
                bestValue = value;
                bestGood = g;
                bestPort = to;
            }
        }
    }
    if (bestGood < 0) {
        // Nothing worth carrying: go to the nearest port.
        for (int to = 0; to < Hansa::PORTS; to++)
            if (h.canSail(to) && (bestPort < 0 || Hansa::weeksBetween(h.port, to) < Hansa::weeksBetween(h.port, bestPort)))
                bestPort = to;
    } else {
        h.buy(bestGood, Hansa::HOLD);
    }
    h.sail(bestPort, r);
}

static void testHansa() {
    Random rng(5);
    Hansa h;
    h.start(rng);
    CHECK(h.port == Hansa::LUBECK && h.marks == 300 && h.cargo() == 0 && h.week == 0, "hansa start");
    for (int a = 0; a < Hansa::PORTS; a++)
        for (int b = 0; b < Hansa::PORTS; b++)
            CHECK(Hansa::weeksBetween(a, b) == Hansa::weeksBetween(b, a) && (a == b) == (Hansa::weeksBetween(a, b) == 0),
                  "distance table not symmetric at %d,%d", a, b);
    int before = h.marks;
    int got = h.buy(0, 1000);
    CHECK(got > 0 && got <= Hansa::HOLD && h.marks == before - got * h.price[0] && h.marks >= 0, "buy clamps");
    CHECK(h.sell(0, 1000) == got && h.marks == before, "selling straight back is free");
    CHECK(!h.canSail(h.port), "cannot sail to where you are");
    CHECK(Hansa::toll(1000) == 200 && Hansa::toll(100) == 30 && Hansa::toll(10) == 10, "toll");
    CHECK(roundTrip(h), "hansa round trip");
    // Rumour never has a port paying over the odds for what it makes itself,
    // and whatever is said is what the next call there finds.
    for (int i = 0; i < 3000; i++) {
        Hansa t;
        t.start(rng);
        CHECK(t.rumourPort != t.port && t.rumourPort >= 0 && t.rumourGood >= 0, "rumour about the wrong port");
        bool dear = t.shock[t.rumourPort][t.rumourGood] > 100;
        CHECK(!(dear && t.rumourPort == t.rumourGood), "rumour of a dearth where the good is made");
    }

    std::printf("Hansa 1392 (20000 seasons each)\n");
    for (int style = 0; style < 2; style++) {
        int n = 20000;
        long total = 0, voyages = 0;
        std::vector<int> worth;
        Random r(4000 + style);
        for (int i = 0; i < n; i++) {
            Hansa g;
            g.start(r);
            int guard = 0;
            while (g.phase != Hansa::OVER && guard++ < 200) hansaTurn(g, style, r);
            CHECK(g.phase == Hansa::OVER, "season never ended");
            CHECK(g.week <= Hansa::WEEKS && g.marks >= 0 && g.cargo() == 0, "season ended badly: week %d", g.week);
            total += g.marks;
            voyages += g.voyages;
            worth.push_back(g.marks);
        }
        std::sort(worth.begin(), worth.end());
        std::printf("  %-6s mean %ld marks (10%% %d, median %d, 90%% %d), %.1f voyages\n", style ? "canny" : "plain",
                    total / n, worth[n / 10], worth[n / 2], worth[n * 9 / 10], (double)voyages / n);
        CHECK(total / n > 300, "trading should pay");
    }
}

// ---------------------------------------------------------------------------
// The Labyrinth
// ---------------------------------------------------------------------------

static void testLabyrinth() {
    // The passages form a dodecahedron: 3 exits each, symmetric, no loops
    // to self, 30 passages in all.
    int edges = 0;
    for (int r = 0; r < Labyrinth::ROOMS; r++) {
        std::set<int> seen;
        for (int k = 0; k < 3; k++) {
            int n = Labyrinth::exitOf(r, k);
            CHECK(n >= 0 && n < Labyrinth::ROOMS && n != r, "bad exit %d of room %d", k, r);
            CHECK(Labyrinth::adjacent(n, r), "passage %d-%d is one-way", r, n);
            seen.insert(n);
            edges++;
        }
        CHECK(seen.size() == 3, "room %d has a doubled passage", r);
    }
    CHECK(edges == 60, "expected 30 passages");

    Random rng(13);
    for (int lvl = 0; lvl < Labyrinth::LEVELS; lvl++) {
        int quiet = 0, n = 2000;
        for (int i = 0; i < n; i++) {
            Labyrinth l;
            l.start(lvl, rng);
            std::set<int> used;
            used.insert(l.room);
            used.insert(l.beast);
            int hazards = 2;
            for (int p = 0; p < Labyrinth::MAX_PITS; p++)
                if (l.pit[p] >= 0) {
                    used.insert(l.pit[p]);
                    hazards++;
                }
            for (int b = 0; b < Labyrinth::MAX_BATS; b++)
                if (l.bats[b] >= 0) {
                    used.insert(l.bats[b]);
                    hazards++;
                }
            CHECK((int)used.size() == hazards, "level %d: two things share a chamber", lvl);
            CHECK(!(l.warnings(l.room) & (Labyrinth::SMELL | Labyrinth::DRAUGHT)), "level %d: deadly start", lvl);
            quiet += l.warnings(l.room) == 0 ? 1 : 0;
            CHECK(l.seen[l.room] && l.state == Labyrinth::PLAYING, "start state");
            if (i == 0) CHECK(roundTrip(l), "labyrinth round trip");
        }
        CHECK(quiet > n * 9 / 10, "level %d: start is rarely quiet (%d of %d)", lvl, quiet, n);
    }
    // A spear into the beast's chamber wins; walking in loses.
    Labyrinth l;
    l.start(1, rng);
    l.room = Labyrinth::exitOf(l.beast, 0);
    Labyrinth m = l;
    l.hurl(l.beast, rng);
    CHECK(l.state == Labyrinth::WON, "spear should kill");
    m.move(m.beast, rng);
    CHECK(m.state == Labyrinth::GORED, "walking into the beast should be fatal");
    // Random walks always terminate in a legal state.
    for (int i = 0; i < 3000; i++) {
        Labyrinth g;
        g.start(i % 3, rng);
        for (int step = 0; step < 200 && g.state == Labyrinth::PLAYING; step++) {
            int to = Labyrinth::exitOf(g.room, rng.below(3));
            if (rng.below(8) == 0) g.hurl(to, rng);
            else g.move(to, rng);
            CHECK(g.room >= 0 && g.room < Labyrinth::ROOMS && g.spears >= 0, "walked out of the maze");
            if (g.state == Labyrinth::PLAYING) CHECK(g.room != g.beast && !g.hasPit(g.room), "alive in a deadly room");
        }
    }
}

// ---------------------------------------------------------------------------
// Dig 1922
// ---------------------------------------------------------------------------

// A methodical digger: follows a find along its line, otherwise digs where
// the numbers say something is most likely, otherwise opens fresh ground.
static int digBot(const Dig& d, Random& rng) {
    const int W = Dig::W, H = Dig::H;
    bool dead[Dig::CELLS];  // known to hide nothing
    for (int i = 0; i < Dig::CELLS; i++) dead[i] = false;
    for (int i = 0; i < Dig::CELLS; i++) {
        if (!d.dug[i]) continue;
        int x = i % W, y = i / W;
        bool none = d.find[i] == Dig::EMPTY && d.clue(i) == 0;
        bool done = d.find[i] != Dig::EMPTY && d.complete(d.find[i]);
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int nx = x + dx, ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                int n = ny * W + nx;
                if (none || (done && d.find[n] != d.find[i])) dead[n] = true;
                // A different find never touches this one, even at a corner.
                if (d.find[i] != Dig::EMPTY && (dx != 0 && dy != 0)) dead[n] = true;
            }
    }
    // Extend a find that is not complete.
    for (int i = 0; i < Dig::CELLS; i++) {
        if (!d.dug[i] || d.find[i] == Dig::EMPTY || d.complete(d.find[i])) continue;
        int x = i % W, y = i / W;
        bool across = (x > 0 && d.dug[i - 1] && d.find[i - 1] == d.find[i]) ||
                      (x < W - 1 && d.dug[i + 1] && d.find[i + 1] == d.find[i]);
        bool down = (y > 0 && d.dug[i - W] && d.find[i - W] == d.find[i]) ||
                    (y < H - 1 && d.dug[i + W] && d.find[i + W] == d.find[i]);
        int opts[4], k = 0;
        if (!down) {
            if (x > 0 && !d.dug[i - 1] && !dead[i - 1]) opts[k++] = i - 1;
            if (x < W - 1 && !d.dug[i + 1] && !dead[i + 1]) opts[k++] = i + 1;
        }
        if (!across) {
            if (y > 0 && !d.dug[i - W] && !dead[i - W]) opts[k++] = i - W;
            if (y < H - 1 && !d.dug[i + W] && !dead[i + W]) opts[k++] = i + W;
        }
        if (k) return opts[rng.below(k)];
    }
    // Otherwise weigh each untouched square by the numbers around it.
    int best = -1;
    double bestScore = -1;
    for (int i = 0; i < Dig::CELLS; i++) {
        if (d.dug[i] || dead[i]) continue;
        int x = i % W, y = i / W;
        double score = 0;
        int fresh = 0;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int nx = x + dx, ny = y + dy;
                if ((!dx && !dy) || nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                int n = ny * W + nx;
                if (!d.dug[n]) {
                    fresh++;
                    continue;
                }
                if (d.find[n] != Dig::EMPTY) continue;
                // Share this clue among the squares that could still explain it.
                int open = 0, known = 0;
                for (int ey = -1; ey <= 1; ey++)
                    for (int ex = -1; ex <= 1; ex++) {
                        int mx = nx + ex, my = ny + ey;
                        if ((!ex && !ey) || mx < 0 || my < 0 || mx >= W || my >= H) continue;
                        int m = my * W + mx;
                        if (d.dug[m]) known += d.find[m] != Dig::EMPTY ? 1 : 0;
                        else if (!dead[m]) open++;
                    }
                int left = d.clue(n) - known;
                if (left > 0 && open > 0) {
                    double p = (double)left / open;
                    if (p > score) score = p;
                }
            }
        if (score == 0) score = 0.02 + fresh * 0.012;  // fresh ground: prefer squares that reveal most
        score += rng.below(1000) * 1e-6;
        if (score > bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

static void testDig() {
    Random rng(17);
    for (int i = 0; i < 2000; i++) {
        Dig d;
        d.start(i % Dig::LEVELS, rng);
        int counts[Dig::FINDS] = {0, 0, 0, 0}, buried = 0;
        for (int c = 0; c < Dig::CELLS; c++) {
            if (d.find[c] == Dig::EMPTY) continue;
            buried++;
            counts[d.find[c]]++;
            int x = c % Dig::W, y = c / Dig::W;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= Dig::W || ny >= Dig::H) continue;
                    uint8_t o = d.find[ny * Dig::W + nx];
                    CHECK(o == Dig::EMPTY || o == d.find[c], "two finds touch");
                }
        }
        CHECK(buried == Dig::BURIED, "expected %d buried squares, got %d", (int)Dig::BURIED, buried);
        for (int f = 0; f < Dig::FINDS; f++) CHECK(counts[f] == Dig::findSize(f), "find %d has the wrong size", f);
        if (i == 0) CHECK(roundTrip(d), "dig round trip");
    }
    Dig d;
    d.start(0, rng);
    int cell = 0;
    while (d.find[cell] == Dig::EMPTY) cell++;
    CHECK(d.dig(cell) && d.days == 1 && !d.dig(cell) && d.days == 1, "digging twice costs nothing");

    std::printf("Dig 1922 (methodical digger, 5000 sites)\n");
    int n = 5000, hist[Dig::CELLS + 1];
    memset(hist, 0, sizeof(hist));
    long total = 0;
    Random r(5000);
    for (int i = 0; i < n; i++) {
        Dig g;
        g.start(0, r);
        g.budget = Dig::CELLS;
        while (g.state == Dig::PLAYING) {
            int c = digBot(g, r);
            CHECK(c >= 0, "digger has nowhere to dig");
            if (c < 0) break;
            g.dig(c);
        }
        CHECK(g.state == Dig::WON, "site not cleared");
        hist[g.days]++;
        total += g.days;
    }
    std::printf("  mean %.1f trenches to clear the site\n", (double)total / n);
    for (int lvl = 0; lvl < Dig::LEVELS; lvl++) {
        int ok = 0;
        for (int dd = 0; dd <= Dig::budgetFor(lvl); dd++) ok += hist[dd];
        std::printf("  level %d: %d days, the digger finishes in time %4.1f%%\n", lvl, Dig::budgetFor(lvl), 100.0 * ok / n);
    }
}

// ---------------------------------------------------------------------------
// Reversi
// ---------------------------------------------------------------------------

static void testReversi() {
    Reversi b;
    CHECK(b.count(Reversi::BLACK) == 2 && b.count(Reversi::WHITE) == 2 && b.turn == Reversi::BLACK, "reversi start");
    int legal = 0;
    for (int i = 0; i < 64; i++) legal += b.flips(i, Reversi::BLACK) ? 1 : 0;
    CHECK(legal == 4, "black has four opening moves, found %d", legal);
    CHECK(!b.play(0), "corner is not a legal first move");
    CHECK(b.play(19) && b.cell[27] == Reversi::BLACK && b.turn == Reversi::WHITE && b.count(Reversi::BLACK) == 4,
          "d3 turns d4");
    CHECK(roundTrip(b), "reversi round trip");

    std::printf("Reversi 1883\n");
    Random r(6000);
    double worst[Reversi::LEVELS] = {0, 0, 0};
    const int pairs[3][2] = {{1, 0}, {2, 0}, {2, 1}};
    for (int p = 0; p < 3; p++) {
        int games = 40, wins = 0, draws = 0;
        for (int g = 0; g < games; g++) {
            Reversi rb;
            int strongSide = g % 2 ? Reversi::BLACK : Reversi::WHITE;
            int guard = 0;
            while (!rb.over() && guard++ < 200) {
                int lvl = rb.turn == strongSide ? pairs[p][0] : pairs[p][1];
                std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
                int m = rb.bestMove(lvl, r);
                double ms = msSince(t0);
                if (ms > worst[lvl]) worst[lvl] = ms;
                CHECK(m >= 0 && rb.flips(m, rb.turn) > 0, "engine chose an illegal move");
                if (m < 0) break;
                rb.play(m);
            }
            CHECK(rb.over(), "game never ended");
            int s = rb.count(strongSide), w = rb.count(Reversi::other(strongSide));
            wins += s > w ? 1 : 0;
            draws += s == w ? 1 : 0;
        }
        std::printf("  level %d beats level %d in %d of %d games (%d drawn)\n", pairs[p][0], pairs[p][1], wins, games,
                    draws);
        CHECK(wins * 100 >= games * 65, "level %d is not clearly stronger than level %d", pairs[p][0], pairs[p][1]);
    }
    std::printf("  slowest move on this machine: %.1f, %.1f and %.1f ms for the three levels\n", worst[0], worst[1],
                worst[2]);
}

// ---------------------------------------------------------------------------
// Peg Solitaire
// ---------------------------------------------------------------------------

static std::set<uint64_t> g_pegDead;
static uint64_t pegKey(const Pegs& p) {
    uint64_t k = 0;
    for (int i = 0; i < Pegs::CELLS; i++)
        if (p.cell[i] == Pegs::PEG) k |= (uint64_t)1 << i;
    return k;
}
static bool pegSolve(Pegs& p) {
    if (p.pegs() == 1) return p.cell[Pegs::CENTRE] == Pegs::PEG;
    uint64_t key = pegKey(p);
    if (g_pegDead.count(key)) return false;
    for (int a = 0; a < Pegs::CELLS; a++) {
        if (p.cell[a] != Pegs::PEG) continue;
        int dests[4];
        int n = p.jumpsFrom(a, dests);
        for (int i = 0; i < n; i++) {
            p.jump(a, dests[i]);
            if (pegSolve(p)) return true;
            p.undo();
        }
    }
    g_pegDead.insert(key);
    return false;
}

static void testPegs() {
    std::printf("Peg Solitaire 1697\n");
    for (int puzzle = 0; puzzle < Pegs::PUZZLES; puzzle++) {
        Pegs p;
        p.start(puzzle);
        int start = p.pegs();
        for (int i = 0; i < Pegs::CELLS; i++) CHECK((p.cell[i] == Pegs::OFF) == !Pegs::onBoard(i), "pattern off the board");
        CHECK(strlen(Pegs::pattern(puzzle)) == Pegs::CELLS, "pattern %d has the wrong length", puzzle);
        CHECK(start - 1 <= Pegs::MAX_MOVES, "pattern %d needs more moves than the history holds", puzzle);
        if (puzzle == 0) CHECK(roundTrip(p), "pegs round trip");
        g_pegDead.clear();
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        bool ok = pegSolve(p);
        std::printf("  pattern %d: %2d pegs, %s (%.0f ms)\n", puzzle, start, ok ? "solvable to the centre" : "NO SOLUTION",
                    msSince(t0));
        CHECK(ok, "pattern %d cannot be solved", puzzle);
        if (ok) {
            CHECK(p.solved() && p.moves == start - 1 && p.stuck(), "solution state");
            while (p.undo()) {}
            CHECK(p.pegs() == start && p.moves == 0, "undo does not restore the start");
        }
    }
    Pegs p;
    p.start(Pegs::PUZZLES - 1);
    CHECK(p.pegs() == 32 && !p.stuck() && !p.undo(), "full board");
    CHECK(p.canJump(10, 24) && !p.canJump(24, 10) && !p.canJump(9, 24), "opening jumps");
}

// ---------------------------------------------------------------------------
// Fifteen
// ---------------------------------------------------------------------------

static bool fifteenSolvable(const Fifteen& f) {
    int n = f.side * f.side, inv = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (f.tile[i] && f.tile[j] && f.tile[i] > f.tile[j]) inv++;
    if (f.side % 2 == 1) return inv % 2 == 0;
    int rowFromBottom = f.side - f.gap() / f.side;
    return (inv + rowFromBottom) % 2 == 1;
}

static void testFifteen() {
    Random rng(19);
    for (int side = 3; side <= Fifteen::MAX_SIDE; side++) {
        for (int i = 0; i < 300; i++) {
            Fifteen f;
            f.start(side, rng);
            std::set<int> seen;
            for (int c = 0; c < side * side; c++) seen.insert(f.tile[c]);
            CHECK((int)seen.size() == side * side, "tiles are not a permutation");
            CHECK(!f.solved() && f.moves == 0, "shuffle left it solved");
            CHECK(fifteenSolvable(f), "shuffle cannot be solved");
            if (i == 0) CHECK(roundTrip(f), "fifteen round trip");
        }
    }
    Fifteen f;
    f.side = 4;
    for (int i = 0; i < 16; i++) f.tile[i] = (uint8_t)((i + 1) % 16);
    CHECK(f.solved() && f.gap() == 15, "solved board");
    CHECK(f.tap(12) == 3 && f.gap() == 12 && f.tile[15] == 15 && f.tile[13] == 13, "sliding a whole row");
    CHECK(f.tap(5) == 0, "a tile out of line does not move");
    CHECK(f.tap(0) == 3 && f.gap() == 0 && f.moves == 6, "sliding a whole column");
}

// ---------------------------------------------------------------------------
// Riverboat
// ---------------------------------------------------------------------------

static void testVingt() {
    uint8_t a10[2] = {0, 9};     // ace, ten
    uint8_t soft[3] = {0, 5, 13};  // ace, six, ace
    uint8_t hard[3] = {0, 9, 8};   // ace, ten, nine
    bool s = false;
    CHECK(Vingt::total(a10, 2, &s) == 21 && s, "ace and ten");
    CHECK(Vingt::total(soft, 3, &s) == 18 && s, "two aces and a six");
    CHECK(Vingt::total(hard, 3, &s) == 20 && !s, "ace counted low");

    // A hand already holding the most cards it can must not take another.
    {
        Random r2(1);
        Vingt full;
        full.start(r2);
        full.phase = Vingt::PLAYER;
        full.bet = 5;
        full.pn = Vingt::MAX_CARDS;
        full.dn = 2;
        full.hit(r2);
        CHECK(full.pn == Vingt::MAX_CARDS && full.phase == Vingt::SETTLED, "a full hand must stand");
    }
    // A saved summit day that claims to be past the last stretch is refused.
    {
        Everest e;
        e.phase = Everest::RIDGE;
        e.stage = Everest::STAGES;
        CHECK(!roundTrip(e), "impossible ridge position must not load");
    }

    std::printf("Riverboat 1857 (20000 trips, simple strategy)\n");
    int n = 20000, broke = 0;
    long total = 0, hands = 0;
    Random r(7000);
    for (int i = 0; i < n; i++) {
        Vingt v;
        v.start(r);
        if (i == 0) CHECK(roundTrip(v), "vingt round trip");
        int guard = 0;
        while (v.phase != Vingt::OVER && guard++ < 1000) {
            if (v.phase == Vingt::BET) {
                v.deal(v.canBet(10) ? 10 : 5, r);
            } else if (v.phase == Vingt::PLAYER) {
                bool softHand = false;
                int t = Vingt::total(v.player, v.pn, &softHand);
                int up = Vingt::rank(v.dealer[0]);
                int upValue = up == 0 ? 11 : (up >= 9 ? 10 : up + 1);
                if (v.canDouble() && !softHand && (t == 10 || t == 11) && upValue < 10) v.doubleDown(r);
                else if (softHand ? t <= 17 : (t <= 11 || (t <= 16 && upValue >= 7) || t == 12)) v.hit(r);
                else v.stand(r);
            } else {
                CHECK(v.purse >= 0 && v.pn >= 2 && v.dn >= 2, "settled hand state");
                v.next();
            }
        }
        CHECK(v.phase == Vingt::OVER && v.hand <= Vingt::HANDS, "trip never ended");
        hands += v.hand;
        total += v.purse;
        broke += v.purse < Vingt::MIN_BET ? 1 : 0;
    }
    std::printf("  mean purse $%.1f after %.1f hands, broke %.2f%%\n", (double)total / n, (double)hands / n,
                100.0 * broke / n);
    CHECK(total / n > 85 && total / n < 105, "the game should be close to fair");
}

// ---------------------------------------------------------------------------
// Yacht
// ---------------------------------------------------------------------------

static void testYacht() {
    int full[5] = {6, 6, 6, 5, 5}, four[5] = {4, 4, 4, 4, 2}, little[5] = {3, 1, 2, 5, 4}, big[5] = {2, 3, 4, 5, 6};
    int yacht[5] = {3, 3, 3, 3, 3}, junk[5] = {1, 1, 3, 4, 6};
    CHECK(Yacht::scoreFor(Yacht::FULL_HOUSE, full) == 28, "full house");
    CHECK(Yacht::scoreFor(Yacht::FULL_HOUSE, yacht) == 0, "five of a kind is not a full house");
    CHECK(Yacht::scoreFor(Yacht::FOUR_OF_A_KIND, four) == 16 && Yacht::scoreFor(Yacht::FOUR_OF_A_KIND, yacht) == 12,
          "four of a kind");
    CHECK(Yacht::scoreFor(Yacht::LITTLE_STRAIGHT, little) == 30 && Yacht::scoreFor(Yacht::BIG_STRAIGHT, little) == 0,
          "little straight");
    CHECK(Yacht::scoreFor(Yacht::BIG_STRAIGHT, big) == 30 && Yacht::scoreFor(Yacht::LITTLE_STRAIGHT, big) == 0,
          "big straight");
    CHECK(Yacht::scoreFor(Yacht::YACHT, yacht) == 50 && Yacht::scoreFor(Yacht::YACHT, four) == 0, "yacht");
    CHECK(Yacht::scoreFor(Yacht::ONES, junk) == 2 && Yacht::scoreFor(Yacht::SIXES, junk) == 6 &&
              Yacht::scoreFor(Yacht::CHOICE, junk) == 15,
          "numbers and choice");

    Random r(8000);
    Yacht y;
    CHECK(!y.take(Yacht::CHOICE), "cannot score before rolling");
    y.roll(r);
    y.toggle(0);
    int kept = y.dice[0];
    y.roll(r);
    y.roll(r);
    CHECK(y.dice[0] == kept && y.rollsLeft == 0, "a held die stays");
    y.roll(r);
    CHECK(y.rollsLeft == 0, "only three rolls");
    CHECK(roundTrip(y), "yacht round trip");
    CHECK(y.take(Yacht::CHOICE) && !y.rolled() && !y.held[0], "taking a box starts the next turn");
    // Greedy play: always take the best box on the third roll.
    long total = 0;
    int n = 5000;
    for (int i = 0; i < n; i++) {
        Yacht g;
        while (!g.over()) {
            g.roll(r);
            g.roll(r);
            g.roll(r);
            int best = -1, bestScore = -1;
            for (int c = 0; c < Yacht::CATEGORIES; c++)
                if (g.score[c] < 0 && Yacht::scoreFor(c, g.dice) > bestScore) {
                    bestScore = Yacht::scoreFor(c, g.dice);
                    best = c;
                }
            CHECK(g.take(best), "could not take a box");
        }
        CHECK(g.total() <= 297, "score over the maximum");
        total += g.total();
    }
    std::printf("Yacht 1938: rolling blindly and taking the best box averages %.0f points\n", (double)total / n);
}

int main(int argc, char** argv) {
    // With arguments, runs only the named sections (e.g. "balloon hansa").
    struct Section {
        const char* name;
        void (*run)();
    };
    const Section sections[] = {
        {"archive", testArchive}, {"balloon", testBalloon},     {"summit", testEverest}, {"harvests", testSumer},
        {"eagle", testLander},    {"hansa", testHansa},         {"labyrinth", testLabyrinth}, {"dig", testDig},
        {"reversi", testReversi}, {"pegs", testPegs},           {"fifteen", testFifteen}, {"riverboat", testVingt},
        {"yacht", testYacht},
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
    std::printf("All game model checks passed\n");
    return 0;
}
