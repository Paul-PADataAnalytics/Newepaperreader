#include "GameModels.h"
#include <cmath>
#include <cstring>

namespace Games {

// ===========================================================================
// Channel Balloon 1785
// ===========================================================================
// Balanced with tools/test_game_models.cpp: an aeronaut who keeps clear of
// the water and moves to the best wind when it is worth the sand reaches
// France about three flights in four with four or five belongings left;
// riding as high as she will go gets there less often and nearly naked;
// throwing nothing out until the car touches the waves fails most flights.

namespace {
// The wind in each band wanders between these limits. Just above the waves
// it is light and may even set back towards England.
const int kWindMin[Balloon::BANDS] = {0, -1, 0, 0, 0, 0};
const int kWindMax[Balloon::BANDS] = {0, 2, 5, 5, 5, 5};
}

void Balloon::start(Random& rng) {
    *this = Balloon();
    wind[1] = between(rng, 0, 2);
    for (int b = 2; b < BANDS; b++) wind[b] = between(rng, 1, 4);
}

bool Balloon::can(int action) const {
    if (outcome != FLYING) return false;
    switch (action) {
        case HOLD: return true;
        case DROP_ONE: return lift() >= 1 && alt < BANDS - 1;
        case DROP_TWO: return lift() >= 2 && alt < BANDS - 2;
        case VALVE: return alt >= 2;
        default: return false;
    }
}

int Balloon::sinkChance() const {
    // The envelope leaks faster in the thin air, and faster as the day wears on.
    return clampInt(15 + 12 * (alt - 1) + turn, 5, 92);
}

void Balloon::step(int action, Random& rng) {
    if (!can(action)) return;
    thrown[0] = thrown[1] = NOTHING;
    int n = action == DROP_ONE ? 1 : (action == DROP_TWO ? 2 : 0);
    for (int i = 0; i < n; i++) {
        if (sand > 0) {
            sand--;
            thrown[i] = SANDBAG;
        } else {
            thrown[i] = ITEMS - items;
            items--;
        }
        alt++;
    }
    if (action == VALVE) alt--;
    alt = clampInt(alt, 0, BANDS - 1);

    drift = 0;
    int p = sinkChance();
    int r = rng.below(100);
    if (r < p) drift = r < p / 8 ? -2 : -1;
    else if (r >= 94) drift = 1;
    int before = alt;
    alt = clampInt(alt + drift, 0, BANDS - 1);
    drift = alt - before;

    made = alt > 0 ? wind[alt] : 0;
    dist += made;
    if (dist < 0) dist = 0;
    turn++;
    if (dist >= COAST) outcome = LANDED;
    else if (alt <= 0) outcome = DITCHED;

    for (int b = 1; b < BANDS; b++) wind[b] = clampInt(wind[b] + between(rng, -1, 1), kWindMin[b], kWindMax[b]);
}

int Balloon::score() const {
    if (outcome != LANDED) return dist / 2;  // miles made good
    int quick = 20 - turn;
    return 100 + 20 * items + 10 * sand + 5 * (quick > 0 ? quick : 0);
}

// ===========================================================================
// Summit 1924
// ===========================================================================
// Balanced with tools/test_game_models.cpp (see the figures printed there):
// a climber who acclimatises, waits for the weather and turns back early
// reaches the top in about a quarter of expeditions with oxygen; pressing on
// along the ridge doubles that, at the price of some who do not come down.
// Without oxygen the summit is rare. Rushing the mountain always fails.

namespace {
const int kCampFeet[Everest::CAMPS] = {16500, 21000, 23000, 25300, 26800};
const int kStageFeet[Everest::STAGES] = {27300, 27890, 28280, Everest::SUMMIT_FT};
const int kNight[Everest::CAMPS] = {24, 16, 10, 0, -3};
const int kRest[Everest::CAMPS] = {18, 14, 10, 2, 0};
// Tomorrow's weather given today's: clear, wind, storm (percent).
const int kWeather[3][3] = {{62, 28, 10}, {40, 38, 22}, {30, 45, 25}};
}

int Everest::campFeet(int camp) { return kCampFeet[clampInt(camp, 0, CAMPS - 1)]; }
int Everest::stageFeet(int s) { return kStageFeet[clampInt(s, 0, STAGES - 1)]; }
int Everest::restGain(int camp) { return kRest[clampInt(camp, 0, CAMPS - 1)]; }

void Everest::rollTomorrow(Random& rng) {
    int r = rng.below(100);
    const int* row = kWeather[weather];
    next = r < row[0] ? CLEAR : (r < row[0] + row[1] ? WIND : STORM);
    forecast = next;
    if (chance(rng, 25)) forecast = (next + 1 + rng.below(2)) % 3;
}

void Everest::start(bool withOxygen, Random& rng) {
    *this = Everest();
    oxygen = withOxygen;
    monsoon = between(rng, 21, 26);
    weather = chance(rng, 60) ? CLEAR : WIND;
    rollTomorrow(rng);
}

bool Everest::can(int action) const {
    if (phase == OVER) return false;
    if (phase == RIDGE) return action == GO_ON || action == TURN_BACK;
    switch (action) {
        case CLIMB: return pos < CAMP6 && weather != STORM;
        case REST: return true;
        case DOWN: return pos > BASE;
        case TO_BASE: return pos > CAMP3;
        case ASSAULT: return pos == CAMP6 && weather != STORM;
        default: return false;
    }
}

int Everest::climbCost() const {
    int to = pos + 1;
    int cost = 5 + 3 * to;
    if (to > accl) cost += 6;            // breaking new ground
    if (weather == WIND) cost += 5;
    if (oxygen && to >= CAMP4) cost += 2;  // thirty pounds of apparatus
    return cost;
}

int Everest::nightGain(int camp) const {
    int g = kNight[clampInt(camp, 0, CAMPS - 1)];
    if (camp > accl) g -= 5;  // the first night at a new height is a bad one
    if (weather == STORM && camp >= CAMP4) g -= 8;
    return g;
}

void Everest::legCost(int& lo, int& hi) const {
    lo = 5 + 2 * stage + (weather == WIND ? 5 : 0) - (oxygen ? 4 : 0);
    hi = lo + 5;
}

void Everest::endDay(Random& rng) {
    night = nightGain(pos);
    newHeight = pos > accl;
    if (newHeight) accl = pos;
    strength = clampInt(strength + night, -200, 100);
    if (strength <= 0) {
        if (pos >= CAMP4) {
            end = CARRIED;
            phase = OVER;
            return;
        }
        strength = 5;
    }
    day++;
    weather = next;
    rollTomorrow(rng);
    if (day >= monsoon) {
        end = WITHDREW;
        phase = OVER;
    }
}

void Everest::descend(Random& rng) {
    int cost = 0;
    for (int i = 0; i < stage; i++) cost += between(rng, 3, 6);
    if (weather == STORM) cost += 10;
    if (hour + stage > 19) {
        benighted = true;
        cost += 15;
    }
    spent += cost;
    strength -= cost;
    if (strength <= 0) {
        end = chance(rng, 50) ? CARRIED : LOST;
        phase = OVER;
        return;
    }
    if (topped) {
        end = SUMMIT;
        phase = OVER;
        return;
    }
    phase = CAMP;
    pos = CAMP6;
    cameDown = true;
    endDay(rng);
}

void Everest::act(int action, Random& rng) {
    if (!can(action)) return;
    spent = 0;
    night = 0;
    newHeight = benighted = stormTurned = cameDown = false;

    if (phase == RIDGE) {
        if (action == TURN_BACK) {
            descend(rng);
            return;
        }
        int lo, hi;
        legCost(lo, hi);
        int cost = between(rng, lo, hi);
        int hours = 2 + (chance(rng, 40) ? 1 : 0) + (weather == WIND && chance(rng, 50) ? 1 : 0);
        if (oxygen && hours > 2 && chance(rng, 60)) hours--;
        spent = cost;
        strength -= cost;
        hour += hours;
        if (strength <= 0) {
            end = LOST;
            phase = OVER;
            return;
        }
        if (highest < kStageFeet[stage]) highest = kStageFeet[stage];
        stage++;
        if (stage == STAGES) {
            topped = true;
            descend(rng);
            return;
        }
        if (weather == CLEAR && chance(rng, 10)) weather = WIND;
        else if (weather == WIND && chance(rng, 14)) weather = STORM;
        if (weather == STORM) {
            stormTurned = true;
            descend(rng);
        }
        return;
    }

    switch (action) {
        case CLIMB:
            spent = climbCost();
            pos++;
            break;
        case REST:
            spent = -kRest[pos];
            break;
        case DOWN:
            spent = weather == STORM ? 6 : 3;
            pos--;
            break;
        case TO_BASE:
            spent = pos * (weather == STORM ? 6 : 3);
            pos = BASE;
            break;
        case ASSAULT:
            phase = RIDGE;
            stage = 0;
            hour = weather == WIND ? 7 : 6;
            return;
        default:
            return;
    }
    strength = clampInt(strength - spent, -200, 100);
    if (highest < kCampFeet[pos]) highest = kCampFeet[pos];
    if (strength <= 0) {
        if (pos >= CAMP4) {
            end = CARRIED;
            phase = OVER;
            return;
        }
        strength = 5;
    }
    endDay(rng);
}

int Everest::score() const {
    int s = (highest - kCampFeet[BASE]) / 10;
    if (end == SUMMIT) s += 400 + (oxygen ? 0 : 200);
    else if (end == CARRIED) s -= 150;
    else if (end == LOST) s /= 3;
    return s < 0 ? 0 : s;
}

// ===========================================================================
// Ten Harvests
// ===========================================================================

void Sumer::start(Random& rng) {
    *this = Sumer();
    price = 17 + rng.below(10);
    defaultPlan();
}

void Sumer::defaultPlan() {
    // Feed everyone and sow all that can be tilled. In a lean year, keep at
    // least six in ten alive, sow with what is left, and eat any remainder.
    planLand = 0;
    planPlant = 0;
    int want = people * RATION;
    if (want <= grain) {
        planFeed = want;
    } else {
        int least = (people * 6 + 9) / 10 * RATION;
        planFeed = least <= grain ? least : (grain / RATION) * RATION;
    }
    adjustPlant(1 << 28);
    adjustFeed(1 << 28);
}

void Sumer::clampPlan() {
    if (planLand < -land) planLand = -land;
    if (planLand > 0 && planLand * price > grain) planLand = grain / price;
    int spare = grain - planLand * price;
    int maxFeed = people * RATION;
    if (planFeed > maxFeed) planFeed = maxFeed;
    if (planFeed > spare) planFeed = (spare / RATION) * RATION;
    if (planFeed < 0) planFeed = 0;
    spare -= planFeed;
    int maxPlant = landAfter();
    if (maxPlant > people * TILL) maxPlant = people * TILL;
    if (maxPlant > spare * 2) maxPlant = spare * 2;
    if (planPlant > maxPlant) planPlant = maxPlant;
    if (planPlant < 0) planPlant = 0;
}

void Sumer::adjustLand(int d) {
    if (over) return;
    int room = grainLeft();
    if (d > 0 && d * price > room) d = room > 0 ? room / price : 0;
    planLand += d;
    clampPlan();
}

void Sumer::adjustFeed(int d) {
    if (over) return;
    int room = grainLeft();
    if (d > 0 && d > room) d = room > 0 ? (room / RATION) * RATION : 0;
    planFeed += d;
    clampPlan();
}

void Sumer::adjustPlant(int d) {
    if (over) return;
    int room = grainLeft() * 2;
    if (d > 0 && d > room) d = room > 0 ? room : 0;
    planPlant += d;
    clampPlan();
}

void Sumer::commit(Random& rng) {
    if (over) return;
    clampPlan();
    land += planLand;
    grain -= planLand * price + planFeed + seed(planPlant);
    if (grain < 0) grain = 0;

    yield = between(rng, 1, 5);
    harvest = planPlant * yield;
    rats = chance(rng, 40) ? grain * between(rng, 10, 30) / 100 : 0;
    grain += harvest - rats;

    int fedPeople = planFeed / RATION;
    starved = fedPeople < people ? people - fedPeople : 0;
    totalStarved += starved;
    starvedPctSum += people > 0 ? starved * 100 / people : 0;
    if (starved * 100 > 45 * people) {
        people -= starved;
        arrived = plague = 0;
        deposed = true;
        over = true;
        return;
    }
    people -= starved;
    arrived = starved > 0 || people <= 0 ? 0 : between(rng, 1, 5) * (20 * land + grain) / people / 100 + 1;
    people += arrived;
    plague = chance(rng, 15) ? people / 2 : 0;
    people -= plague;

    year++;
    price = 17 + rng.below(10);
    if (year > YEARS || people <= 0) over = true;
    else defaultPlan();
}

int Sumer::avgStarvedPct() const {
    int years = year - 1;
    if (deposed) years = year;
    return years > 0 ? starvedPctSum / years : 0;
}

int Sumer::rating() const {
    if (deposed || people <= 0) return 0;
    int p = avgStarvedPct(), l = acresPerHead();
    if (p > 33 || l < 7) return 0;
    if (p > 10 || l < 9) return 1;
    if (p > 3 || l < 10) return 2;
    return 3;
}

int Sumer::score() const {
    if (deposed) return 0;
    int s = land + 4 * people - 5 * totalStarved;
    return s < 0 ? 0 : s;
}

// ===========================================================================
// Eagle 1969
// ===========================================================================
// Fuel is measured in throttle-seconds. The loads are set from the least a
// perfect pilot needs (printed by tools/test_game_models.cpp): generous for
// training, a fair margin for the flight plan, and close to the bone for
// the landing as it was flown.

namespace {
const float kMoonG = 5.32f;      // ft/s^2
const float kThrust = 2.6f;      // ft/s^2 per throttle step
const float kStartAlt = 7500.0f; // "high gate"
const float kStartVel = 125.0f;
const float kFuel[Lander::LEVELS] = {300.0f, 235.0f, 190.0f};
}

float Lander::startFuel(int level) { return kFuel[clampInt(level, 0, LEVELS - 1)]; }

void Lander::start(int lvl) {
    *this = Lander();
    level = clampInt(lvl, 0, LEVELS - 1);
    alt = kStartAlt;
    vel = kStartVel;
    fuel = kFuel[level];
}

float Lander::stepSeconds() const { return alt > 1500.0f ? 10.0f : (alt > 250.0f ? 5.0f : 2.0f); }

Lander Lander::after(int throttle) const {
    Lander n = *this;
    if (state != FLYING) return n;
    throttle = clampInt(throttle, 0, THROTTLES - 1);
    float remaining = stepSeconds();
    while (remaining > 1e-4f) {
        float th = n.fuel > 0.0f ? (float)throttle : 0.0f;
        float dt = remaining;
        if (th > 0.0f && th * dt > n.fuel) dt = n.fuel / th;  // the tanks run dry part-way
        float a = kMoonG - th * kThrust;                      // downwards
        float h1 = n.alt - (n.vel * dt + 0.5f * a * dt * dt);
        // She may also touch and "bounce" inside the step when braking hard.
        bool dips = a < 0.0f && n.vel > 0.0f && n.vel < -a * dt && n.vel * n.vel >= -2.0f * a * n.alt;
        if (h1 <= 0.0f || dips) {
            float x;
            if (std::fabs(a) < 1e-4f) {
                x = n.vel > 0.0f ? n.alt / n.vel : dt;
            } else {
                float disc = n.vel * n.vel + 2.0f * a * n.alt;
                if (disc < 0.0f) disc = 0.0f;
                x = (-n.vel + std::sqrt(disc)) / a;
            }
            if (x < 0.0f) x = 0.0f;
            if (x > dt) x = dt;
            n.vel += a * x;
            n.fuel -= th * x;
            if (n.fuel < 0.0f) n.fuel = 0.0f;
            n.time += x;
            n.alt = 0.0f;
            n.impact = n.vel > 0.0f ? n.vel : 0.0f;
            n.state = n.impact <= 12.0f ? LANDED : (n.impact <= 25.0f ? HARD : CRASHED);
            return n;
        }
        n.alt = h1;
        n.vel += a * dt;
        n.fuel -= th * dt;
        if (n.fuel < 1e-3f) n.fuel = 0.0f;
        n.time += dt;
        remaining -= dt;
    }
    return n;
}

void Lander::burn(int throttle) {
    if (state != FLYING) return;
    int b = burns;
    *this = after(throttle);
    burns = b + 1;
}

int Lander::score() const {
    if (state != LANDED) return 0;
    return 100 + (int)(fuel + 0.5f) + (perfect() ? 50 : 0);
}

// ===========================================================================
// Hansa 1392
// ===========================================================================
// Measured with tools/test_game_models.cpp: a merchant who fills the hold
// with whatever is cheapest and carries it to where it usually sells best
// ends the season with about twelve thousand marks; one season in ten
// brings under nine thousand, one in ten over fifteen.

namespace {
const int kBasePrice[Hansa::GOODS] = {10, 16, 24, 40, 60};  // salt, stockfish, wool, cloth, furs
// Usual price in each port, percent of the base. Each good is cheap where
// it is made: salt at Luebeck, stockfish at Bergen, wool in London, cloth
// at Bruges, furs at Novgorod.
const int kUsual[Hansa::PORTS][Hansa::GOODS] = {
    {65, 115, 110, 115, 110},   // Luebeck
    {135, 65, 105, 120, 100},   // Bergen
    {100, 120, 65, 100, 130},   // London
    {110, 130, 130, 65, 135},   // Bruges
    {130, 100, 115, 135, 65},   // Novgorod
};
const int kWeeks[Hansa::PORTS][Hansa::PORTS] = {
    {0, 2, 3, 2, 3}, {2, 0, 2, 2, 5}, {3, 2, 0, 1, 5}, {2, 2, 1, 0, 4}, {3, 5, 5, 4, 0},
};
}

Hansa::Hansa() {
    for (int p = 0; p < PORTS; p++)
        for (int g = 0; g < GOODS; g++) shock[p][g] = glut[p][g] = 100;
}

int Hansa::weeksBetween(int a, int b) { return kWeeks[clampInt(a, 0, PORTS - 1)][clampInt(b, 0, PORTS - 1)]; }
int Hansa::basePrice(int good) { return kBasePrice[clampInt(good, 0, GOODS - 1)]; }
int Hansa::usual(int p, int g) {
    return kBasePrice[clampInt(g, 0, GOODS - 1)] * kUsual[clampInt(p, 0, PORTS - 1)][clampInt(g, 0, GOODS - 1)] / 100;
}
int Hansa::toll(int m) {
    int t = m / 5;
    return t < 30 ? (m < 30 ? m : 30) : t;
}

void Hansa::start(Random& rng) {
    *this = Hansa();
    arrive(LUBECK, 0, rng);
    sea = QUIET;
    voyages = 0;
}

int Hansa::cargo() const {
    int n = 0;
    for (int g = 0; g < GOODS; g++) n += hold[g];
    return n;
}

int Hansa::buy(int g, int n) {
    if (phase != IN_PORT || g < 0 || g >= GOODS || price[g] <= 0) return 0;
    if (n > room()) n = room();
    if (n > marks / price[g]) n = marks / price[g];
    if (n <= 0) return 0;
    hold[g] += n;
    marks -= n * price[g];
    traded[g] -= n;
    return n;
}

int Hansa::sell(int g, int n) {
    if (phase != IN_PORT || g < 0 || g >= GOODS) return 0;
    if (n > hold[g]) n = hold[g];
    if (n <= 0) return 0;
    hold[g] -= n;
    marks += n * price[g];
    traded[g] += n;
    return n;
}

void Hansa::sellAll() {
    for (int g = 0; g < GOODS; g++) sell(g, hold[g]);
}

bool Hansa::canSail(int to) const {
    return phase == IN_PORT && to >= 0 && to < PORTS && to != port && week + kWeeks[port][to] <= WEEKS;
}

bool Hansa::canSailAnywhere() const {
    for (int p = 0; p < PORTS; p++)
        if (canSail(p)) return true;
    return false;
}

void Hansa::leave(int weeks) {
    // What was landed here stays on the market for a while (and what was
    // bought up is missed), so the same run pays less each time it is made.
    for (int g = 0; g < GOODS; g++) {
        glut[port][g] = clampInt(glut[port][g] - traded[g] * 2 / 3, 50, 150);
        traded[g] = 0;
    }
    for (int p = 0; p < PORTS; p++)
        for (int g = 0; g < GOODS; g++) {
            int v = glut[p][g];
            int step = 5 * weeks;
            glut[p][g] = v < 100 ? (v + step > 100 ? 100 : v + step) : (v - step < 100 ? 100 : v - step);
        }
}

void Hansa::arrive(int to, int weeks, Random& rng) {
    port = to;
    week += weeks;
    phase = IN_PORT;
    newsGood = -1;
    newsPct = 100;
    for (int g = 0; g < GOODS; g++) {
        traded[g] = 0;
        int pct = kUsual[port][g] * between(rng, 88, 114) / 100 * glut[port][g] / 100;
        if (shock[port][g] != 100) {
            newsGood = g;
            newsPct = shock[port][g];
            pct = pct * shock[port][g] / 100;
            shock[port][g] = 100;
        }
        price[g] = kBasePrice[g] * pct / 100;
        if (price[g] < 1) price[g] = 1;
    }
    // Talk on the quay: a glut or a dearth waiting in another port.
    rumourPort = (port + 1 + rng.below(PORTS - 1)) % PORTS;
    rumourGood = rng.below(GOODS);
    bool dear = chance(rng, 50);
    // Nobody pays over the odds where the thing is made; it is simply plentiful.
    if (rumourPort == rumourGood) dear = false;  // port n makes good n
    shock[rumourPort][rumourGood] = dear ? 145 : 70;
}

void Hansa::sail(int to, Random& rng) {
    if (!canSail(to)) return;
    voyages++;
    sea = QUIET;
    seaLoss = 0;
    dest = to;
    int weeks = kWeeks[port][to];
    int pirateChance = clampInt(6 * weeks, 6, 24);
    if (voyages > 1 && chance(rng, pirateChance)) {
        phase = PIRATES;
        return;
    }
    int r = rng.below(100);
    if (r < 13) {
        sea = STORM;
        for (int g = 0; g < GOODS; g++) {
            int lost = hold[g] * between(rng, 10, 30) / 100;
            hold[g] -= lost;
            seaLoss += lost;
        }
        if (seaLoss == 0 && week + weeks + 1 <= WEEKS) weeks++;
    } else if (r < 25 && weeks > 1) {
        sea = FAIR_WIND;
        weeks--;
    }
    leave(weeks);
    arrive(to, weeks, rng);
}

void Hansa::pirates(int choice, Random& rng) {
    if (phase != PIRATES) return;
    seaLoss = 0;
    if (choice == PAY) {
        seaLoss = toll(marks);
        marks -= seaLoss;
        sea = PAID;
    } else if (choice == RUN) {
        if (chance(rng, 60)) {
            sea = ESCAPED;
        } else {
            sea = CAUGHT;
            for (int g = 0; g < GOODS; g++) {
                int lost = (hold[g] + 1) / 2;
                hold[g] -= lost;
                seaLoss += lost;
            }
        }
    } else {
        if (chance(rng, 45)) {
            sea = WON_FIGHT;
            seaLoss = between(rng, 80, 200);
            marks += seaLoss;
        } else {
            sea = LOST_FIGHT;
            for (int g = 0; g < GOODS; g++) {
                seaLoss += hold[g];
                hold[g] = 0;
            }
            marks -= marks / 5;
        }
    }
    leave(kWeeks[port][dest]);
    arrive(dest, kWeeks[port][dest], rng);
}

void Hansa::layUp() {
    if (phase != IN_PORT) return;
    sellAll();
    phase = OVER;
}

int Hansa::worth() const {
    int w = marks;
    for (int g = 0; g < GOODS; g++) w += hold[g] * price[g];
    return w;
}

// ===========================================================================
// The Labyrinth
// ===========================================================================

int Labyrinth::exitOf(int r, int k) {
    // A dodecahedron drawn as three rings: 0-4 outer, 5-14 middle, 15-19 inner.
    if (r < 5) {
        if (k == 0) return (r + 1) % 5;
        if (k == 1) return (r + 4) % 5;
        return 5 + 2 * r;
    }
    if (r < 15) {
        int j = r - 5;
        if (k == 0) return 5 + (j + 1) % 10;
        if (k == 1) return 5 + (j + 9) % 10;
        return (j % 2 == 0) ? j / 2 : 15 + (j - 1) / 2;
    }
    int i = r - 15;
    if (k == 0) return 15 + (i + 1) % 5;
    if (k == 1) return 15 + (i + 4) % 5;
    return 5 + 2 * i + 1;
}

bool Labyrinth::adjacent(int a, int b) {
    for (int k = 0; k < 3; k++)
        if (exitOf(a, k) == b) return true;
    return false;
}

bool Labyrinth::hasPit(int r) const {
    for (int i = 0; i < MAX_PITS; i++)
        if (pit[i] == r) return true;
    return false;
}

bool Labyrinth::hasBats(int r) const {
    for (int i = 0; i < MAX_BATS; i++)
        if (bats[i] == r) return true;
    return false;
}

int Labyrinth::warnings(int r) const {
    int w = 0;
    for (int k = 0; k < 3; k++) {
        int n = exitOf(r, k);
        if (n == beast) w |= SMELL;
        if (hasPit(n)) w |= DRAUGHT;
        if (hasBats(n)) w |= WINGS;
    }
    return w;
}

void Labyrinth::start(int lvl, Random& rng) {
    static const int kPits[LEVELS] = {1, 2, 3};
    static const int kBats[LEVELS] = {1, 2, 2};
    static const int kSpears[LEVELS] = {5, 3, 2};
    *this = Labyrinth();
    level = clampInt(lvl, 0, LEVELS - 1);
    spears = kSpears[level];
    int order[ROOMS];
    for (int tries = 0; tries < 200; tries++) {
        for (int i = 0; i < ROOMS; i++) order[i] = i;
        rng.shuffle(order, ROOMS);
        int n = 0;
        beast = order[n++];
        for (int i = 0; i < MAX_PITS; i++) pit[i] = i < kPits[level] ? order[n++] : -1;
        for (int i = 0; i < MAX_BATS; i++) bats[i] = i < kBats[level] ? order[n++] : -1;
        room = order[n++];
        // Start somewhere quiet: nothing to smell, feel or hear.
        if (warnings(room) == 0) break;
        if (tries >= 150 && !(warnings(room) & (SMELL | DRAUGHT))) break;
    }
    seen[room] = true;
}

void Labyrinth::enter(int r, Random& rng) {
    for (int hop = 0; hop < 6; hop++) {
        room = r;
        seen[r] = true;
        if (r == beast) {
            state = GORED;
            return;
        }
        if (hasPit(r)) {
            state = FELL;
            return;
        }
        if (!hasBats(r)) return;
        // The bats drop you somewhere else and settle in a new roost.
        event = CARRIED;
        for (int i = 0; i < MAX_BATS; i++) {
            if (bats[i] != r) continue;
            for (int t = 0; t < 50; t++) {
                int n = rng.below(ROOMS);
                if (n != r && n != beast && !hasPit(n) && !hasBats(n)) {
                    bats[i] = n;
                    break;
                }
            }
        }
        int dest = rng.below(ROOMS);
        if (hop >= 4) {
            for (int t = 0; t < ROOMS; t++) {
                int n = (dest + t) % ROOMS;
                if (n != beast && !hasPit(n) && !hasBats(n)) {
                    dest = n;
                    break;
                }
            }
        }
        r = dest;
    }
}

void Labyrinth::move(int to, Random& rng) {
    if (state != PLAYING || !adjacent(room, to)) return;
    event = NO_EVENT;
    moves++;
    enter(to, rng);
    // On the hardest level the beast does not keep still.
    if (state == PLAYING && level == LEVELS - 1 && moves % 4 == 0) {
        int k = rng.below(3);
        for (int i = 0; i < 3; i++) {
            int n = exitOf(beast, (k + i) % 3);
            if (n != room && !hasPit(n)) {
                beast = n;
                if (event == NO_EVENT) event = PROWLED;
                break;
            }
        }
    }
}

void Labyrinth::hurl(int to, Random& rng) {
    if (state != PLAYING || spears <= 0 || !adjacent(room, to)) return;
    moves++;
    if (to == beast) {
        state = WON;
        event = NO_EVENT;
        return;
    }
    spears--;
    event = MISSED;
    if (chance(rng, 75)) {
        event = MISSED_STIRRED;
        beast = exitOf(beast, rng.below(3));
        if (beast == room) {
            state = GORED;
            return;
        }
    }
    if (spears == 0) state = DISARMED;
}

// ===========================================================================
// Dig 1922
// ===========================================================================

Dig::Dig() {
    for (int i = 0; i < CELLS; i++) {
        find[i] = EMPTY;
        dug[i] = false;
    }
}

int Dig::findSize(int f) {
    static const int kSize[FINDS] = {4, 3, 2, 1};
    return kSize[clampInt(f, 0, FINDS - 1)];
}

int Dig::budgetFor(int lvl) {
    // A methodical digger needs about 21 trenches (see the test tool).
    static const int kBudget[LEVELS] = {30, 25, 22};
    return kBudget[clampInt(lvl, 0, LEVELS - 1)];
}

void Dig::start(int lvl, Random& rng) {
    *this = Dig();
    level = clampInt(lvl, 0, LEVELS - 1);
    budget = budgetFor(level);
    for (int f = 0; f < FINDS; f++) {
        int size = findSize(f);
        for (int tries = 0; tries < 2000; tries++) {
            bool across = rng.below(2) == 0;
            int x = rng.below(across ? W - size + 1 : W);
            int y = rng.below(across ? H : H - size + 1);
            bool ok = true;
            // Finds never touch, not even at a corner.
            for (int i = 0; i < size && ok; i++) {
                int cx = x + (across ? i : 0), cy = y + (across ? 0 : i);
                for (int dy = -1; dy <= 1 && ok; dy++)
                    for (int dx = -1; dx <= 1 && ok; dx++) {
                        int nx = cx + dx, ny = cy + dy;
                        if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                        if (find[ny * W + nx] != EMPTY) ok = false;
                    }
            }
            if (!ok) continue;
            for (int i = 0; i < size; i++) find[(y + (across ? 0 : i)) * W + x + (across ? i : 0)] = (uint8_t)f;
            break;
        }
    }
}

int Dig::clue(int cell) const {
    int x = cell % W, y = cell / W, n = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dy) continue;
            int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
            if (find[ny * W + nx] != EMPTY) n++;
        }
    return n;
}

bool Dig::dig(int cell) {
    if (state != PLAYING || cell < 0 || cell >= CELLS || dug[cell]) return false;
    dug[cell] = true;
    days++;
    if (found() == BURIED) state = WON;
    else if (days >= budget) state = OUT_OF_DAYS;
    return find[cell] != EMPTY;
}

int Dig::uncovered(int f) const {
    int n = 0;
    for (int i = 0; i < CELLS; i++)
        if (dug[i] && find[i] == f) n++;
    return n;
}

int Dig::found() const {
    int n = 0;
    for (int i = 0; i < CELLS; i++)
        if (dug[i] && find[i] != EMPTY) n++;
    return n;
}

// ===========================================================================
// Reversi 1883
// ===========================================================================

namespace {
const int8_t kSquare[64] = {
    100, -20, 10, 5,  5,  10, -20, 100,
    -20, -50, -2, -2, -2, -2, -50, -20,
    10,  -2,  1,  0,  0,  1,  -2,  10,
    5,   -2,  0,  1,  1,  0,  -2,  5,
    5,   -2,  0,  1,  1,  0,  -2,  5,
    10,  -2,  1,  0,  0,  1,  -2,  10,
    -20, -50, -2, -2, -2, -2, -50, -20,
    100, -20, 10, 5,  5,  10, -20, 100,
};
// Squares in the order worth trying: corners, edges, centre, then the rest.
const uint8_t kOrder[64] = {
    0,  7,  56, 63, 2,  5,  16, 23, 40, 47, 58, 61, 3,  4,  24, 31, 32, 39, 59, 60, 18, 21,
    42, 45, 27, 28, 35, 36, 19, 20, 26, 29, 34, 37, 43, 44, 10, 11, 12, 13, 17, 22, 25, 30,
    33, 38, 41, 46, 50, 51, 52, 53, 1,  6,  8,  15, 48, 55, 57, 62, 9,  14, 49, 54,
};
const int kDirs[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};
const int kWin = 100000;
}

Reversi::Reversi() { start(); }

void Reversi::start() {
    memset(cell, EMPTY, sizeof(cell));
    cell[27] = WHITE;
    cell[36] = WHITE;
    cell[28] = BLACK;
    cell[35] = BLACK;
    turn = BLACK;
    last = -1;
    passed = false;
}

int Reversi::flips(int pos, int who, int* out) const {
    if (pos < 0 || pos >= 64 || cell[pos] != EMPTY) return 0;
    int opp = other(who), total = 0;
    int r0 = pos / 8, c0 = pos % 8;
    for (int d = 0; d < 8; d++) {
        int r = r0 + kDirs[d][0], c = c0 + kDirs[d][1], n = 0;
        while (r >= 0 && r < 8 && c >= 0 && c < 8 && cell[r * 8 + c] == opp) {
            r += kDirs[d][0];
            c += kDirs[d][1];
            n++;
        }
        if (n == 0 || r < 0 || r >= 8 || c < 0 || c >= 8 || cell[r * 8 + c] != who) continue;
        for (int i = 1; i <= n; i++) {
            if (out) out[total] = (r0 + kDirs[d][0] * i) * 8 + c0 + kDirs[d][1] * i;
            total++;
        }
    }
    return total;
}

bool Reversi::canMove(int who) const {
    for (int i = 0; i < 64; i++)
        if (cell[i] == EMPTY && flips(i, who)) return true;
    return false;
}

bool Reversi::play(int pos) {
    int list[24];
    int n = flips(pos, turn, list);
    if (n == 0) return false;
    cell[pos] = (uint8_t)turn;
    for (int i = 0; i < n; i++) cell[list[i]] = (uint8_t)turn;
    last = pos;
    int opp = other(turn);
    if (canMove(opp)) {
        turn = opp;
        passed = false;
    } else {
        passed = canMove(turn);  // the other side passes; if nobody can move the game is over
    }
    return true;
}

int Reversi::count(int who) const {
    int n = 0;
    for (int i = 0; i < 64; i++)
        if (cell[i] == who) n++;
    return n;
}

int Reversi::evaluate(int who) const {
    int opp = other(who), s = 0, mine = 0, theirs = 0;
    for (int i = 0; i < 64; i++) {
        if (cell[i] == who) {
            s += kSquare[i];
        } else if (cell[i] == opp) {
            s -= kSquare[i];
        } else {
            if (flips(i, who)) mine++;
            if (flips(i, opp)) theirs++;
        }
    }
    return s + 7 * (mine - theirs);
}

int Reversi::search(int who, int depth, int alpha, int beta, bool passedBefore, bool exact) const {
    if (depth <= 0 && !exact) return evaluate(who);
    int opp = other(who);
    bool moved = false;
    int best = -kWin * 2;
    int list[24];
    for (int k = 0; k < 64; k++) {
        int pos = kOrder[k];
        if (cell[pos] != EMPTY) continue;
        int n = flips(pos, who, list);
        if (!n) continue;
        moved = true;
        Reversi b = *this;
        b.cell[pos] = (uint8_t)who;
        for (int i = 0; i < n; i++) b.cell[list[i]] = (uint8_t)who;
        int v = -b.search(opp, depth - 1, -beta, -alpha, false, exact);
        if (v > best) best = v;
        if (v > alpha) alpha = v;
        if (alpha >= beta) break;
    }
    if (moved) return best;
    if (passedBefore) {
        int diff = count(who) - count(opp);
        return diff > 0 ? kWin + diff : (diff < 0 ? -kWin + diff : 0);
    }
    return -search(opp, depth, -beta, -alpha, true, exact);
}

int Reversi::bestMove(int level, Random& rng) const {
    int moves[32], n = 0;
    for (int i = 0; i < 64 && n < 32; i++)
        if (cell[i] == EMPTY && flips(i, turn)) moves[n++] = i;
    if (n == 0) return -1;
    if (n == 1) return moves[0];
    rng.shuffle(moves, n);
    if (level <= 0 && chance(rng, 35)) return moves[0];
    int empties = count(EMPTY);
    // Deep enough to play well, shallow enough for the reader's processor:
    // the hardest level takes about a second there at worst.
    int depth = level <= 0 ? 1 : (level == 1 ? 2 : 4);
    bool exact = level > 0 && empties <= (level == 1 ? 6 : 8);
    int opp = other(turn);
    int best = moves[0], alpha = -kWin * 2;
    int list[24];
    for (int m = 0; m < n; m++) {
        Reversi b = *this;
        int f = flips(moves[m], turn, list);
        b.cell[moves[m]] = (uint8_t)turn;
        for (int i = 0; i < f; i++) b.cell[list[i]] = (uint8_t)turn;
        int v = -b.search(opp, depth - 1, -kWin * 2, -alpha, false, exact);
        if (v > alpha) {
            alpha = v;
            best = moves[m];
        }
    }
    return best;
}

// ===========================================================================
// Peg Solitaire 1697
// ===========================================================================
// The English board. Every pattern can be played down to one peg in the
// centre hole (checked by tools/test_game_models.cpp).

namespace {
const char* const kPegPatterns[Pegs::PUZZLES] = {
    // The Cross
    "##...##" "##.o.##" "..ooo.." "...o..." "...o..." "##...##" "##...##",
    // The Plus
    "##...##" "##.o.##" "...o..." ".ooooo." "...o..." "##.o.##" "##...##",
    // The Fireplace
    "##ooo##" "##ooo##" "..ooo.." "..o.o.." "......." "##...##" "##...##",
    // The Pyramid
    "##...##" "##.o.##" "..ooo.." ".ooooo." "ooooooo" "##...##" "##...##",
    // The Arrow
    "##.o.##" "##ooo##" ".ooooo." "...o..." "...o..." "##ooo##" "##ooo##",
    // The Diamond
    "##.o.##" "##ooo##" ".ooooo." "ooo.ooo" ".ooooo." "##ooo##" "##.o.##",
    // The Full Board
    "##ooo##" "##ooo##" "ooooooo" "ooo.ooo" "ooooooo" "##ooo##" "##ooo##",
};
}

Pegs::Pegs() {
    memset(from, 0, sizeof(from));
    memset(to, 0, sizeof(to));
    start(0);
}

bool Pegs::onBoard(int c) {
    if (c < 0 || c >= CELLS) return false;
    int r = c / SIDE, col = c % SIDE;
    return (r >= 2 && r <= 4) || (col >= 2 && col <= 4);
}

const char* Pegs::pattern(int p) { return kPegPatterns[clampInt(p, 0, PUZZLES - 1)]; }

void Pegs::start(int p) {
    puzzle = clampInt(p, 0, PUZZLES - 1);
    const char* s = kPegPatterns[puzzle];
    for (int i = 0; i < CELLS; i++) cell[i] = !onBoard(i) ? OFF : (s[i] == 'o' ? PEG : HOLE);
    moves = 0;
}

bool Pegs::canJump(int a, int b) const {
    if (!onBoard(a) || !onBoard(b) || cell[a] != PEG || cell[b] != HOLE) return false;
    int ar = a / SIDE, ac = a % SIDE, br = b / SIDE, bc = b % SIDE;
    bool line = (ar == br && (ac - bc == 2 || bc - ac == 2)) || (ac == bc && (ar - br == 2 || br - ar == 2));
    return line && cell[(a + b) / 2] == PEG;
}

int Pegs::jumpsFrom(int a, int* dests) const {
    static const int kStep[4] = {-2 * SIDE, 2 * SIDE, -2, 2};
    int n = 0;
    for (int d = 0; d < 4; d++) {
        int b = a + kStep[d];
        if (b >= 0 && b < CELLS && canJump(a, b)) {
            if (dests) dests[n] = b;
            n++;
        }
    }
    return n;
}

bool Pegs::jump(int a, int b) {
    if (!canJump(a, b) || moves >= MAX_MOVES) return false;
    cell[a] = HOLE;
    cell[(a + b) / 2] = HOLE;
    cell[b] = PEG;
    from[moves] = (uint8_t)a;
    to[moves] = (uint8_t)b;
    moves++;
    return true;
}

bool Pegs::undo() {
    if (moves <= 0) return false;
    moves--;
    int a = from[moves], b = to[moves];
    cell[a] = PEG;
    cell[(a + b) / 2] = PEG;
    cell[b] = HOLE;
    return true;
}

int Pegs::pegs() const {
    int n = 0;
    for (int i = 0; i < CELLS; i++)
        if (cell[i] == PEG) n++;
    return n;
}

bool Pegs::stuck() const {
    for (int i = 0; i < CELLS; i++)
        if (cell[i] == PEG && jumpsFrom(i, nullptr)) return false;
    return true;
}

// ===========================================================================
// Fifteen 1880
// ===========================================================================

Fifteen::Fifteen() {
    int n = side * side;
    for (int i = 0; i < MAX_CELLS; i++) tile[i] = i < n ? (uint8_t)((i + 1) % n) : 0;
}

int Fifteen::gap() const {
    for (int i = 0; i < side * side; i++)
        if (tile[i] == 0) return i;
    return 0;
}

void Fifteen::start(int s, Random& rng) {
    side = clampInt(s, 3, MAX_SIDE);
    int n = side * side;
    for (int i = 0; i < MAX_CELLS; i++) tile[i] = i < n ? (uint8_t)((i + 1) % n) : 0;
    // Shuffled by sliding, so that it can always be put right again.
    int g = n - 1, prev = -1;
    do {
        for (int step = 0; step < 80 * n; step++) {
            int opts[4], k = 0;
            int r = g / side, c = g % side;
            if (r > 0) opts[k++] = g - side;
            if (r < side - 1) opts[k++] = g + side;
            if (c > 0) opts[k++] = g - 1;
            if (c < side - 1) opts[k++] = g + 1;
            int pick = opts[rng.below(k)];
            if (pick == prev && k > 1) continue;
            tile[g] = tile[pick];
            tile[pick] = 0;
            prev = g;
            g = pick;
        }
    } while (solved());
    moves = 0;
}

int Fifteen::tap(int cell) {
    int n = side * side;
    if (cell < 0 || cell >= n || tile[cell] == 0) return 0;
    int g = gap();
    int gr = g / side, gc = g % side, r = cell / side, c = cell % side;
    if (gr != r && gc != c) return 0;
    int step = gr == r ? (c < gc ? -1 : 1) : (r < gr ? -side : side);
    int moved = 0;
    while (g != cell) {
        tile[g] = tile[g + step];
        g += step;
        moved++;
    }
    tile[cell] = 0;
    moves += moved;
    return moved;
}

bool Fifteen::solved() const {
    int n = side * side;
    for (int i = 0; i < n; i++)
        if (tile[i] != (i + 1) % n) return false;
    return true;
}

// ===========================================================================
// Riverboat 1857
// ===========================================================================

Vingt::Vingt() {
    for (int i = 0; i < 52; i++) deck[i] = (uint8_t)i;
    memset(player, 0, sizeof(player));
    memset(dealer, 0, sizeof(dealer));
}

int Vingt::total(const uint8_t* cards, int n, bool* soft) {
    int t = 0;
    bool ace = false;
    for (int i = 0; i < n; i++) {
        int r = rank(cards[i]);
        t += r >= 9 ? 10 : r + 1;
        if (r == 0) ace = true;
    }
    bool s = ace && t <= 11;
    if (soft) *soft = s;
    return s ? t + 10 : t;
}

void Vingt::shuffle(Random& rng) {
    for (int i = 0; i < 52; i++) deck[i] = (uint8_t)i;
    rng.shuffle(deck, 52);
    deckN = 52;
}

uint8_t Vingt::draw(Random& rng) {
    if (deckN <= 0) shuffle(rng);
    return deck[--deckN];
}

void Vingt::start(Random& rng) {
    *this = Vingt();
    shuffle(rng);
}

void Vingt::deal(int stake, Random& rng) {
    if (!canBet(stake)) return;
    if (deckN < 16) shuffle(rng);
    hand++;
    bet = stake;
    doubled = false;
    result = NO_RESULT;
    delta = 0;
    pn = dn = 0;
    player[pn++] = draw(rng);
    dealer[dn++] = draw(rng);
    player[pn++] = draw(rng);
    dealer[dn++] = draw(rng);
    phase = PLAYER;
    bool mine = total(player, pn) == 21, house = total(dealer, dn) == 21;
    if (mine || house) {
        result = mine && house ? PUSH : (mine ? NATURAL : LOST);
        delta = result == NATURAL ? bet * 3 / 2 : (result == LOST ? -bet : 0);
        purse += delta;
        phase = SETTLED;
    }
}

void Vingt::settle(Random& rng, bool playDealer) {
    int mine = total(player, pn);
    if (mine > 21) {
        result = BUST;
    } else {
        if (playDealer)
            while (total(dealer, dn) < 17 && dn < MAX_CARDS) dealer[dn++] = draw(rng);
        int house = total(dealer, dn);
        result = house > 21 ? DEALER_BUST : (mine > house ? WON : (mine < house ? LOST : PUSH));
    }
    delta = (result == WON || result == DEALER_BUST) ? bet : (result == PUSH ? 0 : -bet);
    purse += delta;
    if (purse < 0) purse = 0;
    phase = SETTLED;
}

void Vingt::hit(Random& rng) {
    if (phase != PLAYER) return;
    if (pn >= MAX_CARDS) {
        settle(rng, true);
        return;
    }
    player[pn++] = draw(rng);
    int t = total(player, pn);
    if (t > 21) settle(rng, false);
    else if (t == 21 || pn >= MAX_CARDS) settle(rng, true);
}

void Vingt::stand(Random& rng) {
    if (phase == PLAYER) settle(rng, true);
}

void Vingt::doubleDown(Random& rng) {
    if (!canDouble()) return;
    bet *= 2;
    doubled = true;
    player[pn++] = draw(rng);
    settle(rng, total(player, pn) <= 21);
}

void Vingt::next() {
    if (phase != SETTLED) return;
    phase = (hand >= HANDS || purse < MIN_BET) ? OVER : BET;
}

// ===========================================================================
// Yacht 1938
// ===========================================================================

Yacht::Yacht() { start(); }

void Yacht::start() {
    for (int i = 0; i < DICE; i++) {
        dice[i] = i + 1;
        held[i] = false;
    }
    rollsLeft = ROLLS;
    for (int i = 0; i < CATEGORIES; i++) score[i] = -1;
}

int Yacht::scoreFor(int category, const int* d) {
    int counts[7] = {0}, sum = 0;
    for (int i = 0; i < DICE; i++) {
        counts[clampInt(d[i], 1, 6)]++;
        sum += d[i];
    }
    if (category >= ONES && category <= SIXES) return (category + 1) * counts[category + 1];
    switch (category) {
        case FULL_HOUSE: {
            bool three = false, two = false;
            for (int f = 1; f <= 6; f++) {
                if (counts[f] == 3) three = true;
                if (counts[f] == 2) two = true;
            }
            return three && two ? sum : 0;
        }
        case FOUR_OF_A_KIND:
            for (int f = 1; f <= 6; f++)
                if (counts[f] >= 4) return 4 * f;
            return 0;
        case LITTLE_STRAIGHT:
            return counts[1] == 1 && counts[2] == 1 && counts[3] == 1 && counts[4] == 1 && counts[5] == 1 ? 30 : 0;
        case BIG_STRAIGHT:
            return counts[2] == 1 && counts[3] == 1 && counts[4] == 1 && counts[5] == 1 && counts[6] == 1 ? 30 : 0;
        case CHOICE:
            return sum;
        case YACHT:
            for (int f = 1; f <= 6; f++)
                if (counts[f] == 5) return 50;
            return 0;
        default:
            return 0;
    }
}

void Yacht::roll(Random& rng) {
    if (rollsLeft <= 0 || over()) return;
    bool first = !rolled();
    for (int i = 0; i < DICE; i++) {
        if (first) held[i] = false;
        if (!held[i]) dice[i] = 1 + rng.below(6);
    }
    rollsLeft--;
}

void Yacht::toggle(int die) {
    if (die < 0 || die >= DICE || !rolled() || rollsLeft <= 0) return;
    held[die] = !held[die];
}

bool Yacht::take(int category) {
    if (category < 0 || category >= CATEGORIES || !rolled() || score[category] >= 0) return false;
    score[category] = scoreFor(category, dice);
    rollsLeft = ROLLS;
    for (int i = 0; i < DICE; i++) held[i] = false;
    return true;
}

int Yacht::filled() const {
    int n = 0;
    for (int i = 0; i < CATEGORIES; i++)
        if (score[i] >= 0) n++;
    return n;
}

int Yacht::total() const {
    int t = 0;
    for (int i = 0; i < CATEGORIES; i++)
        if (score[i] > 0) t += score[i];
    return t;
}

} // namespace Games
