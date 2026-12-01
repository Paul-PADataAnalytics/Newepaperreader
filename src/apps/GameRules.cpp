#include "GameRules.h"
#include <cmath>
#include <cstring>

namespace Games {

// ===========================================================================
// Wagon West 1848
// ===========================================================================
// Balanced with tools/test_game_rules.cpp: a party that travels steadily,
// eats properly while the food lasts, hunts and buys at the forts and pays
// the ferrymen arrives most years with most of its people; one that drives
// hard on short rations buries them along the way.

namespace {
struct TrailStop {
    int mile;
    int kind;
};
const TrailStop kStops[Trail::STOPS] = {
    {102, Trail::STOP_RIVER},  // Kansas River
    {185, Trail::STOP_RIVER},  // Big Blue River
    {320, Trail::STOP_FORT},   // Fort Kearny
    {640, Trail::STOP_FORT},   // Fort Laramie
    {830, Trail::STOP_MARK},   // Independence Rock
    {990, Trail::STOP_RIVER},  // Green River
    {1050, Trail::STOP_FORT},  // Fort Bridger
    {1290, Trail::STOP_FORT},  // Fort Hall
    {1430, Trail::STOP_RIVER}, // Snake River
    {1550, Trail::STOP_FORT},  // Fort Boise
    {1820, Trail::STOP_FORT},  // The Dalles
};
const int kPace[4] = {125, 165, 60, 0};
const int kPaceHealth[4] = {-3, -9, -4, 12};
const int kRationHealth[3] = {3, -2, -7};
const int kRationPounds[3] = {21, 14, 7};
}

int Trail::stopMile(int s) { return s >= 0 && s < STOPS ? kStops[s].mile : (int)GOAL; }
int Trail::stopKind(int s) { return s >= 0 && s < STOPS ? kStops[s].kind : (int)STOP_MARK; }
int Trail::startCash(int lvl) {
    static const int kCash[LEVELS] = {350, 200, 100};
    return kCash[clampInt(lvl, 0, LEVELS - 1)];
}
int Trail::price(int goods, int f) {
    f = clampInt(f, 0, 5);
    switch (goods) {
        case FOOD: return 10 + 3 * f;
        case OX: return 25 + 5 * f;
        case PART: return 10 + 2 * f;
        default: return 3 + f;
    }
}

void Trail::start(int lvl, Random& rng) {
    (void)rng;
    *this = Trail();
    level = clampInt(lvl, 0, LEVELS - 1);
    cash = startCash(level);
}

int Trail::fort() const {
    int n = -1;
    for (int i = 0; i <= stop && i < STOPS; i++)
        if (kStops[i].kind == STOP_FORT) n++;
    return n < 0 ? 0 : n;
}

int Trail::eats() const { return people * kRationPounds[clampInt(rations, FILLING, BARE)]; }

int Trail::milesFor(int action) const {
    int m = kPace[clampInt(action, STEADY, REST)];
    m = m * (oxen >= 4 ? 100 : (oxen == 3 ? 85 : (oxen == 2 ? 65 : (oxen == 1 ? 40 : 0)))) / 100;
    if (miles >= 1600) m = m * 75 / 100;       // the Blue Mountains and the Cascades
    else if (miles >= 900) m = m * 85 / 100;   // the Rockies
    return m;
}

bool Trail::can(int action) const {
    if (phase != ROAD) return false;
    if (action == HUNT) return ammo > 0;
    return action >= STEADY && action <= REST;
}

void Trail::lose(int n) {
    if (n > people) n = people;
    people -= n;
    died += n;
}

void Trail::endWeek(int h, Random& rng) {
    int eat = eats();
    starved = false;
    if (food >= eat) {
        food -= eat;
    } else {
        // Nothing to eat: no ration and no rest in camp makes up for it.
        food = 0;
        starved = true;
        if (h > 0) h = 0;
        h -= 25;
    }
    health = clampInt(health + h, -100, 100);
    if (health <= 0) {
        lose(1);
        health = 15;
    } else if (health < 35 && chance(rng, (40 - health) * 2)) {
        lose(1);
    }
    week++;
}

void Trail::checkEnd() {
    if (phase == OVER) return;
    if (people <= 0) end = PERISHED;
    else if (oxen <= 0 && phase != FORT) end = STRANDED;
    else if (week >= LAST_WEEK) end = SNOWED;
    if (end != NONE) phase = OVER;
}

void Trail::arrive(Random& rng) {
    reached = true;
    if (stop >= STOPS) {
        miles = GOAL;
        end = ARRIVED;
        phase = OVER;
        return;
    }
    int kind = kStops[stop].kind;
    if (kind == STOP_RIVER) {
        phase = RIVER;
        depth = between(rng, 2, 7);
    } else if (kind == STOP_FORT) {
        phase = FORT;
    } else {
        stop++;
    }
}

void Trail::travel(int action, Random& rng) {
    if (!can(action)) return;
    made = shot = eventN = died = lostFood = lostOx = drowned = 0;
    event = QUIET;
    mishap = SAFE;
    reached = false;
    int h = kPaceHealth[action] + kRationHealth[rations];
    if (action != REST) made = milesFor(action) * between(rng, 85, 110) / 100;
    if (action == HUNT) {
        ammo--;
        shot = between(rng, 120, 300);
        if (miles >= 900) shot = shot * 7 / 10;  // game is scarcer in the mountains
        food += shot;
    }
    if (action != REST) {
        int r = rng.below(100);
        int ox = 19 + (action == HARD ? 4 : 0);
        if (r < 9) {
            event = SICKNESS;
            h -= 20;
            if (chance(rng, 40)) lose(1);
        } else if (r < 15) {
            if (parts > 0) {
                parts--;
                event = WHEEL_MENDED;
            } else {
                event = WHEEL_LOST;
                made = made > 40 ? made - 40 : 0;
                h -= 3;
            }
        } else if (r < ox && oxen > 0) {
            event = OX_LOST;
            oxen--;
        } else if (r < ox + 6) {
            event = THIEF;
            eventN = between(rng, 30, 80);
            if (eventN > food) eventN = food;
            food -= eventN;
        } else if (r < ox + 10) {
            event = GOOD_GRASS;
            h += 5;
        }
        // Late in the year the passes begin to close.
        if (week >= 20 && chance(rng, (week - 19) * 12)) {
            event = SNOW;
            made /= 3;
            h -= 10;
        }
    }
    endWeek(h, rng);
    checkEnd();
    if (phase == OVER) return;
    // Coming up to a river or a fort part-way through a week, the rest of
    // the week's travel is not lost: it is made up on leaving.
    int target = stopMile(stop);
    int go = made + carry;
    carry = 0;
    if (miles + go >= target) {
        carry = miles + go - target;
        if (carry > 80) carry = 80;
        made = target - miles;
        miles = target;
        arrive(rng);
    } else {
        made = go;
        miles += go;
    }
}

int Trail::fordRisk() const { return depth <= 2 ? 3 : clampInt((depth - 2) * 18, 0, 90); }
int Trail::floatRisk() const { return 12 + depth * 2; }

bool Trail::canCross(int how) const {
    if (phase != RIVER) return false;
    return how == FERRY ? cash >= FERRY_FARE : (how >= FORD && how <= WAIT);
}

void Trail::cross(int how, Random& rng) {
    if (!canCross(how)) return;
    made = shot = eventN = died = lostFood = lostOx = drowned = 0;
    event = QUIET;
    mishap = SAFE;
    reached = false;
    if (how == WAIT) {
        endWeek(3 + kRationHealth[rations], rng);
        depth = clampInt(depth + (chance(rng, 30) ? 1 : -between(rng, 0, 2)), 1, 8);
        checkEnd();
        return;
    }
    int risk = how == FERRY ? 0 : (how == FORD ? fordRisk() : floatRisk());
    if (how == FERRY) cash -= FERRY_FARE;
    if (chance(rng, risk)) {
        mishap = SWAMPED;
        lostFood = food * between(rng, 20, 50) / 100;
        food -= lostFood;
        if (oxen > 0 && chance(rng, 25)) {
            oxen--;
            lostOx = 1;
        }
        if (chance(rng, 15)) {
            lose(1);
            drowned = 1;
        }
        health = clampInt(health - 5, -100, 100);
    }
    stop++;
    phase = ROAD;
    checkEnd();
}

bool Trail::canBuy(int goods) const {
    return phase == FORT && goods >= FOOD && goods <= AMMO && cash >= price(goods, fort());
}

void Trail::buy(int goods) {
    if (!canBuy(goods)) return;
    cash -= price(goods, fort());
    if (goods == FOOD) food += 100;
    else if (goods == OX) oxen++;
    else if (goods == PART) parts++;
    else ammo++;
}

void Trail::restAtFort(Random& rng) {
    if (phase != FORT) return;
    made = shot = eventN = died = 0;
    event = QUIET;
    reached = false;
    endWeek(15 + kRationHealth[rations], rng);
    checkEnd();
}

void Trail::leaveFort() {
    if (phase != FORT) return;
    stop++;
    phase = ROAD;
    reached = false;
    checkEnd();
}

int Trail::score() const {
    if (end != ARRIVED) return miles / 20;
    return (people * 200 + (health > 0 ? health : 0) + oxen * 10 + cash / 2 + food / 20) * (level + 1);
}

// ===========================================================================
// Odyssey 1970
// ===========================================================================
// Balanced with tools/test_game_rules.cpp: a crew that lives on the least
// power it can, sleeps when there is nothing else to do, builds the
// lithium hydroxide adaptor in time and keeps to the corridor comes home
// most times; leaving the lights on, or never resting, does not.

int Odyssey::amps(int mode) {
    static const int k[3] = {100, 170, 300};
    return k[clampInt(mode, MINIMUM, FULL)];
}
int Odyssey::waterFor(int mode) { return amps(mode) / 10 + 4; }
int Odyssey::crewFor(int mode) {
    static const int k[3] = {-10, -4, 4};
    return k[clampInt(mode, MINIMUM, FULL)];
}
int Odyssey::sleepFor(int mode) {
    // Nobody sleeps much at three degrees above freezing.
    static const int k[3] = {4, 9, 10};
    return k[clampInt(mode, MINIMUM, FULL)];
}

void Odyssey::start(Random& rng) {
    *this = Odyssey();
    error = chance(rng, 50) ? 2 : -2;
}

bool Odyssey::can(int task) const {
    if (end != NONE) return false;
    switch (task) {
        case SLEEP: return true;
        case MAILBOX: return !mailbox;
        case CORRECT: return error != 0;
        case FAST_RETURN: return watch == 0 && !burned;
        default: return false;
    }
}

int Odyssey::correctChance(int mode) const {
    return clampInt(35 + crew / 2 + (mode == FULL ? 20 : (mode == REDUCED ? 0 : -15)), 5, 95);
}

int Odyssey::checklistRisk() const { return clampInt((40 - crew) * 2, 0, 80); }

void Odyssey::stand(int mode, int task, Random& rng) {
    mode = clampInt(mode, MINIMUM, FULL);
    if (!can(task)) return;
    lastPower = mode;
    lastTask = task;
    taskWorked = false;
    drift = 0;
    int use = amps(mode), c = crewFor(mode);
    switch (task) {
        case SLEEP:
            c += sleepFor(mode);
            taskWorked = true;
            break;
        case MAILBOX:
            mailbox = true;
            taskWorked = true;
            c -= 2;
            break;
        case CORRECT:
            use += 40;
            c -= 3;
            if (chance(rng, correctChance(mode))) {
                taskWorked = true;
                error += error > 0 ? -1 : 1;
                // With the guidance platform up a burn can take out more of the error.
                if (mode == FULL && error != 0) error += error > 0 ? -1 : 1;
            }
            break;
        default:  // FAST_RETURN
            use += 150;
            c -= 3;
            burned = true;
            watches = WATCHES - 1;
            taskWorked = true;
            break;
    }
    power -= use;
    water -= waterFor(mode);
    if (mailbox) co2 = co2 > 3 ? co2 - 3 : 0;
    else if (watch >= 2) co2 += 2;  // the lunar module's own canisters are spent
    if (co2 >= 9) c -= 15;
    else if (co2 >= 6) c -= 6;
    crew = clampInt(crew + c, -200, 100);
    if (chance(rng, 25)) {  // venting gas nudges her off course
        drift = chance(rng, 50) ? 1 : -1;
        error = clampInt(error + drift, -4, 4);
    }
    watch++;
    if (power <= 0) end = DEAD_SHIP;
    else if (water <= 0) end = DRY;
    else if (co2 >= 12) end = SUFFOCATED;
    else if (crew <= 0) end = EXHAUSTED;
    else if (watch >= watches) {
        if (power < RESERVE) end = DEAD_SHIP;
        else if (error >= 2 || error <= -2) end = MISSED;
        else if (chance(rng, checklistRisk())) end = CHECKLIST;
        else end = SPLASHDOWN;
    }
}

int Odyssey::score() const {
    if (end != SPLASHDOWN) return 0;
    return 100 + crew + (power - RESERVE) / 10 + water + (error == 0 ? 50 : 0);
}

// ===========================================================================
// South Sea 1720
// ===========================================================================

void Bubble::start(Random& rng) {
    *this = Bubble();
    crashTurn = between(rng, 9, 20);
    rumour = BULL_1 + rng.below(4);
}

namespace {
// Money in hand after a sum is added, kept inside what a save will hold.
int purse(int cash, long long add) {
    long long v = cash + add;
    if (v > Bubble::MAX_CASH) v = Bubble::MAX_CASH;
    if (v < -(long long)Bubble::MAX_CASH) v = -(long long)Bubble::MAX_CASH;
    return (int)v;
}
}

int Bubble::buy(int n) {
    if (over || n <= 0) return 0;
    if (n > canBuy()) n = canBuy();
    if (shares + n > MAX_SHARES) n = MAX_SHARES - shares;
    if (n <= 0) return 0;
    shares += n;
    cash = purse(cash, -(long long)n * price);
    return n;
}

int Bubble::sell(int n) {
    if (over || n <= 0) return 0;
    if (n > shares) n = shares;
    shares -= n;
    cash = purse(cash, (long long)n * price);
    return n;
}

bool Bubble::canBorrow() const {
    return !over && (long long)(debt + LOAN) * 100 <= (long long)shares * price * 60;
}

void Bubble::borrow() {
    if (!canBorrow()) return;
    debt += LOAN;
    cash += LOAN;
}

void Bubble::repay() {
    if (over) return;
    int pay = debt < LOAN ? debt : LOAN;
    if (pay > cash) pay = cash > 0 ? cash : 0;
    debt -= pay;
    cash -= pay;
}

void Bubble::next(Random& rng) {
    if (over) return;
    before = price;
    if (turn < TURNS) turn++;
    if (turn < crashTurn) {
        int r = rng.below(100);
        int pct = r < 60 ? between(rng, 4, 18) : (r < 80 ? -between(rng, 4, 14) : between(rng, 20, 38));
        price = price * (100 + pct) / 100;
    } else if (price > 200) {
        price = price * between(rng, 55, 80) / 100;
    } else {
        price = price * between(rng, 94, 104) / 100;
        if (price < 110) price = 110;
    }
    if (price > MAX_PRICE) price = MAX_PRICE;
    soldUp = false;
    if (debt > 0) {
        debt += (debt + 49) / 50;  // two per cent a fortnight
        if ((long long)debt * 100 > (long long)shares * price * 85) {
            // The bank sells the shares it holds as security.
            cash = purse(cash, (long long)shares * price - debt);
            shares = 0;
            debt = 0;
            soldUp = true;
        }
    }
    int toCrash = crashTurn - turn;
    if (toCrash <= 0) rumour = turn - crashTurn < 2 ? CRASH_1 + rng.below(2) : (int)CALM;
    else if (toCrash <= 2) rumour = chance(rng, 65) ? WARN_1 + rng.below(4) : BULL_1 + rng.below(4);
    else rumour = chance(rng, 15) ? WARN_1 + rng.below(4) : BULL_1 + rng.below(4);
    if (turn >= TURNS) {
        cash = purse(cash, (long long)shares * price - debt);
        shares = 0;
        debt = 0;
        over = true;
    }
}

// ===========================================================================
// Ginger Beer 1851
// ===========================================================================
// Balanced with tools/test_game_rules.cpp: charging tuppence whatever the
// day turns ten shillings into a few pounds; watching the sky and the
// price of admission does a good deal better.

namespace {
const int kStallBase[3] = {260, 150, 90};
const int kStallWeather[4] = {150, 100, 65, 25};
const int kStallPrice[3][Stall::MAX_PRICE] = {
    {170, 100, 55, 28, 12, 5},     // shilling days: working people
    {150, 110, 85, 60, 38, 22},    // half-crown days
    {120, 110, 100, 88, 72, 55},   // five-shilling days: carriage folk
};
const int kStallBoards[Stall::MAX_BOARDS + 1] = {100, 120, 135, 145};
}

int Stall::crowdOn(int d) {
    int w = (d % 6 + 6) % 6;  // Monday to Saturday
    return w < 4 ? (int)SHILLING : (w == 4 ? (int)HALF_CROWN : (int)FIVE_SHILLING);
}

int Stall::dozenCost() const { return day < 4 ? 8 : (day < 8 ? 10 : 12); }

void Stall::morning(Random& rng) {
    int r = rng.below(100);
    forecast = r < 25 ? HOT : (r < 60 ? FAIR : (r < 85 ? DULL : RAIN));
    event = chance(rng, 8) ? QUEEN : ORDINARY;
    clampPlan();
}

void Stall::start(Random& rng) {
    *this = Stall();
    morning(rng);
}

void Stall::clampPlan() {
    price = clampInt(price, 1, MAX_PRICE);
    boards = clampInt(boards, 0, MAX_BOARDS);
    while (boards > 0 && boards * BOARD_COST > cash) boards--;
    int most = (cash - boards * BOARD_COST) / dozenCost();
    if (most > 2000) most = 2000;
    dozens = clampInt(dozens, 0, most);
}

void Stall::adjustDozens(int d) {
    if (over) return;
    dozens += d;
    if (dozens < 0) dozens = 0;
    clampPlan();
}

void Stall::adjustPrice(int d) {
    if (over) return;
    price += d;
    clampPlan();
}

void Stall::adjustBoards(int d) {
    if (over) return;
    int want = clampInt(boards + d, 0, MAX_BOARDS);
    // Hiring a man may mean brewing a little less.
    if (want * BOARD_COST > cash) return;
    boards = want;
    clampPlan();
}

void Stall::open(Random& rng) {
    if (over) return;
    clampPlan();
    spent = cost();
    cash -= spent;
    weather = forecast;
    if (!chance(rng, 70)) weather = clampInt(forecast + (chance(rng, 50) ? 1 : -1), HOT, RAIN);
    lastEvent = event;
    if (event == ORDINARY && chance(rng, 6)) lastEvent = THUNDER;
    int c = crowd();
    int demand = kStallBase[c] * kStallWeather[weather] / 100;
    demand = demand * kStallPrice[c][price - 1] / 100;
    demand = demand * kStallBoards[boards] / 100;
    demand = demand * between(rng, 85, 115) / 100;
    if (lastEvent == QUEEN) demand = demand * 18 / 10;
    else if (lastEvent == THUNDER) demand = demand * 4 / 10;
    wanted = demand;
    int have = stock();
    sold = demand < have ? demand : have;
    takings = sold * price;
    cash += takings;
    int unsold = have - sold;
    kept = unsold / 2;  // ginger beer keeps a day, if the corks hold
    spoiled = unsold - kept;
    day++;
    if (day >= DAYS) over = true;
    else morning(rng);
}

// ===========================================================================
// Lifeline 1808
// ===========================================================================

namespace {
const int kSin2[5] = {766, 866, 940, 985, 1000};  // sin(2e) for 25..45 degrees
const int kSin[5] = {423, 500, 574, 643, 707};    // sin(e)
int elevIndex(int e) { return clampInt((e - Mortar::MIN_ELEV) / 5, 0, 4); }
}

int Mortar::stillAirRange(int e, int c) { return 30 * c * kSin2[elevIndex(e)] / 1000; }

void Mortar::newWreck(Random& rng) {
    distance = between(rng, 15, 34) * 10;
    wind = between(rng, 0, 5);
    powder = between(rng, 88, 112);
    aboard = between(rng, 8, 24);
    shots = 0;
    washed = 0;
    elevation = 35;
    charge = 9;
    for (int i = 0; i < SHOTS; i++) fell[i] = 0;
    phase = AIMING;
}

void Mortar::start(Random& rng) {
    *this = Mortar();
    newWreck(rng);
}

void Mortar::fire(Random& rng) {
    if (phase != AIMING || shots >= SHOTS) return;
    // No two charges from the same cask burn quite alike.
    int r = stillAirRange(elevation, charge) * (powder + between(rng, -3, 3)) / 100;
    // The gale holds the shot back more the longer it is in the air.
    float flight = kSin[elevIndex(elevation)] / 1000.0f * std::sqrt((float)charge) * 3.0f;
    r -= (int)(wind * flight * between(rng, 60, 140) / 100.0f + 0.5f);
    if (r < 0) r = 0;
    fell[shots++] = r;
    washed = 0;
    int miss = r - distance;
    if (miss <= REACH && miss >= -REACH) {
        saved += aboard;
        phase = RESCUED;
        return;
    }
    if (shots >= 3) {  // she is beginning to break up
        washed = (aboard + 3) / 4;
        aboard -= washed;
        lost += washed;
    }
    if (shots >= SHOTS || aboard <= 0) {
        lost += aboard;
        washed += aboard;
        aboard = 0;
        phase = BROKEN;
    }
}

void Mortar::next(Random& rng) {
    if (phase != RESCUED && phase != BROKEN) return;
    if (wreck + 1 >= WRECKS) {
        phase = OVER;
        return;
    }
    wreck++;
    newWreck(rng);
}

// ===========================================================================
// Great Fire 1666
// ===========================================================================
// Balanced with tools/test_game_rules.cpp: left alone the fire takes most
// of the City; a line of houses pulled down well ahead of it saves about
// half, and more if the wind drops early.

namespace {
const int kLandmarks[Fire::LANDMARKS] = {5 * Fire::W + 1, 2 * Fire::W + 3, 4 * Fire::W + 4, 8 * Fire::W + 7};
const int kFireStart = 8 * Fire::W + 5;  // Pudding Lane, by the bridge
const int kWindX[4] = {-1, 0, 1, 0};
const int kWindY[4] = {0, -1, 0, 1};
}

Fire::Fire() {
    memset(cell, STANDING, sizeof(cell));
    memset(wet, 0, sizeof(wet));
}

int Fire::landmark(int i) { return kLandmarks[clampInt(i, 0, LANDMARKS - 1)]; }
int Fire::isLandmark(int c) {
    for (int i = 0; i < LANDMARKS; i++)
        if (kLandmarks[i] == c) return i;
    return -1;
}
int Fire::actionsOn(int t) { return t < 3 ? 3 : 4; }

void Fire::start(Random& rng) {
    (void)rng;
    *this = Fire();
    // By the time the City is roused, Pudding Lane and Thames Street are gone.
    cell[kFireStart] = BLAZING;
    cell[kFireStart - 1] = ALIGHT;
    cell[kFireStart - W] = ALIGHT;
    actions = actionsOn(0);
}

bool Fire::pull(int c) {
    if (!canPull(c)) return false;
    cell[c] = GAP;
    wet[c] = 0;
    actions--;
    return true;
}

bool Fire::soak(int c) {
    if (!canSoak(c)) return false;
    wet[c] = 1;
    actions--;
    return true;
}

int Fire::spreadChance(int from, int to) const {
    int dx = to % W - from % W, dy = to / W - from / W;
    int p;
    if (wind == CALM) p = 24;
    else if (dx == kWindX[wind] && dy == kWindY[wind]) p = 65;
    else if (dx == -kWindX[wind] && dy == -kWindY[wind]) p = 12;
    else p = 40;
    return wet[to] ? p * 7 / 10 : p;
}

void Fire::pass(Random& rng) {
    uint8_t next[CELLS];
    memcpy(next, cell, sizeof(next));
    caught = 0;
    for (int c = 0; c < CELLS; c++) {
        if (cell[c] != ALIGHT && cell[c] != BLAZING) continue;
        int x = c % W, y = c / W;
        for (int d = 0; d < 4; d++) {
            int nx = x + kWindX[d], ny = y + kWindY[d];
            if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
            int n = ny * W + nx;
            if (cell[n] != STANDING || next[n] != STANDING) continue;
            if (chance(rng, spreadChance(c, n))) {
                next[n] = ALIGHT;
                caught++;
            }
        }
        next[c] = cell[c] == ALIGHT ? BLAZING : ASH;
    }
    memcpy(cell, next, sizeof(next));
    for (int c = 0; c < CELLS; c++)
        if (wet[c]) wet[c]--;
    turn++;
    veered = false;
    if (wind != CALM) {
        if (turn >= 8 && chance(rng, 30)) {
            wind = CALM;
            veered = true;
        } else if (turn >= 4 && chance(rng, 22)) {
            wind = wind == WEST ? NORTH : (wind == NORTH ? (chance(rng, 60) ? WEST : EAST) : NORTH);
            veered = true;
        }
    }
    actions = actionsOn(turn);
}

int Fire::burning() const {
    int n = 0;
    for (int c = 0; c < CELLS; c++)
        if (cell[c] == ALIGHT || cell[c] == BLAZING) n++;
    return n;
}

int Fire::standing() const {
    int n = 0;
    for (int c = 0; c < CELLS; c++)
        if (cell[c] == STANDING) n++;
    return n;
}

int Fire::score() const {
    int s = standing();
    for (int i = 0; i < LANDMARKS; i++)
        if (cell[kLandmarks[i]] == STANDING) s += LANDMARK_WORTH;
    return s;
}

// ===========================================================================
// Wireless 1912
// ===========================================================================

namespace {
const char* const kMorseLetters[26] = {
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..", "--",
    "-.", "---", ".--.", "--.-", ".-.", "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--..",
};
const char* const kMorseDigits[10] = {
    "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----.",
};
// The probationer's eight letters: E T A N I M S O.
const char* const kMorseEasy[] = {
    "TEA AT NINE", "MEET ME AT TEN", "SEAMEN AT SEA", "MIST AT SEA", "NO MOON AT SEA", "SAME TIME", "EAST IS EAST",
    "NINE MEN SENT", "I AM IN STATION", "TEN TONS TIN", "SENT ON TIME", "NOTE IT IS MINE", "STEAM IS ON",
    "MAST IS SET", "TESTS AT NOON", "NO NOISE AT NINE", "ANTENNA IS ON", "A MAN IN A MIST", "SEASON IS ON",
    "TITAN IS AT SEA",
};
const char* const kMorseAll[] = {
    "WHAT HATH GOD WROUGHT", "COME AT ONCE", "WE HAVE STRUCK A BERG", "SAVE OUR SOULS", "ICE REPORTED AHEAD",
    "ENGLAND EXPECTS", "ARRIVE TUESDAY NOON", "ALL WELL ON BOARD", "SEND HELP QUICKLY", "STANDING BY",
    "FOG ON THE GRAND BANKS", "MR WATSON COME HERE", "HEAVY SEAS RUNNING", "PUTTING PASSENGERS IN BOATS",
    "ENGINE ROOM FLOODING", "PROCEEDING AT FULL SPEED", "KEEP OUT I AM BUSY", "GOOD NIGHT OLD MAN",
    "WEATHER CLEAR AND CALM", "REQUIRE IMMEDIATE AID", "CAPTAIN SENDS REGARDS", "PASSED LARGE ICEBERGS",
};
const char* const kMorseFigures[] = {
    "CQD MGY 41 46 N", "POSITION 50 14 W", "SOS 15 APRIL 1912", "ARRIVE 0900 GMT", "ICE AT 42 N 49 W",
    "TRAIN 1035 RUNNING LATE", "SPEED 22 KNOTS", "CARPATHIA 58 MILES OFF", "1500 SOULS ABOARD", "ROOM 40 OB",
    "BERTH 59 PIER 54", "RMS OLYMPIC 500 MILES", "WIND SW FORCE 7", "GLASS 29 80 FALLING", "LAT 41 N LONG 50 W",
    "DEPTH 2 MILES", "20 BOATS 705 SAVED", "WATCH ENDS 0200", "CALL SIGN MGY", "FREQUENCY 500 KC",
};
}

Morse::Morse() {
    memset(text, 0, sizeof(text));
    memset(used, 0, sizeof(used));
}

const char* Morse::code(char c) {
    if (c >= 'A' && c <= 'Z') return kMorseLetters[c - 'A'];
    if (c >= '0' && c <= '9') return kMorseDigits[c - '0'];
    return "";
}

int Morse::messageCount(int lvl) {
    switch (clampInt(lvl, 0, LEVELS - 1)) {
        case 0: return (int)(sizeof(kMorseEasy) / sizeof(kMorseEasy[0]));
        case 1: return (int)(sizeof(kMorseAll) / sizeof(kMorseAll[0]));
        default: return (int)(sizeof(kMorseFigures) / sizeof(kMorseFigures[0]));
    }
}

const char* Morse::messageText(int lvl, int i) {
    lvl = clampInt(lvl, 0, LEVELS - 1);
    i = clampInt(i, 0, messageCount(lvl) - 1);
    return lvl == 0 ? kMorseEasy[i] : (lvl == 1 ? kMorseAll[i] : kMorseFigures[i]);
}

const char* Morse::alphabet(int lvl) {
    return lvl <= 0 ? "ETANIMSO" : (lvl == 1 ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ" : "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
}

void Morse::skipSpaces() {
    while (pos < MAX_LEN && text[pos] == ' ') pos++;
}

void Morse::load(Random& rng) {
    int n = messageCount(level), pick = 0;
    for (int tries = 0; tries < 200; tries++) {
        pick = rng.below(n);
        bool seen = false;
        for (int i = 0; i < message; i++) seen = seen || used[i] == pick;
        if (!seen) break;
    }
    used[message] = (uint8_t)pick;
    const char* s = messageText(level, pick);
    memset(text, 0, sizeof(text));
    for (int i = 0; i < MAX_LEN && s[i]; i++) text[i] = s[i];
    pos = 0;
    strikes = 0;
    slip = false;
    skipSpaces();
    phase = RECEIVING;
}

void Morse::start(int lvl, Random& rng) {
    *this = Morse();
    level = clampInt(lvl, 0, LEVELS - 1);
    load(rng);
}

bool Morse::key(char c) {
    if (phase != RECEIVING || !wanted()) return false;
    if (c == wanted()) {
        right++;
        pos++;
        slip = false;
        skipSpaces();
        if (pos >= MAX_LEN || !text[pos]) phase = MESSAGE_DONE;
        return true;
    }
    wrong++;
    strikes++;
    slip = true;
    if (strikes >= STRIKES) {
        garbled++;
        phase = MESSAGE_DONE;
    }
    return false;
}

void Morse::next(Random& rng) {
    if (phase != MESSAGE_DONE) return;
    if (message + 1 >= MESSAGES) {
        phase = OVER;
        return;
    }
    message++;
    load(rng);
}

// ===========================================================================
// Rutherford 1911
// ===========================================================================

BlackBox::BlackBox() {
    memset(atom, 0, sizeof(atom));
    memset(mark, 0, sizeof(mark));
    for (int i = 0; i < PORTS; i++) {
        result[i] = UNUSED;
        label[i] = 0;
    }
}

void BlackBox::start(int lvl, Random& rng) {
    *this = BlackBox();
    level = clampInt(lvl, 0, LEVELS - 1);
    atoms = 4 + level;
    int placed = 0;
    while (placed < atoms) {
        int c = rng.below(CELLS);
        if (atom[c]) continue;
        atom[c] = true;
        placed++;
    }
}

void BlackBox::port(int p, int& x, int& y, int& dx, int& dy) {
    int side = clampInt(p, 0, PORTS - 1) / N, i = clampInt(p, 0, PORTS - 1) % N;
    switch (side) {
        case 0: x = i; y = -1; dx = 0; dy = 1; break;    // along the top, firing down
        case 1: x = N; y = i; dx = -1; dy = 0; break;    // down the right, firing left
        case 2: x = i; y = N; dx = 0; dy = -1; break;    // along the bottom, firing up
        default: x = -1; y = i; dx = 1; dy = 0; break;   // down the left, firing right
    }
}

int BlackBox::portAt(int x, int y) {
    if (y == -1 && x >= 0 && x < N) return x;
    if (x == N && y >= 0 && y < N) return N + y;
    if (y == N && x >= 0 && x < N) return 2 * N + x;
    if (x == -1 && y >= 0 && y < N) return 3 * N + y;
    return -1;
}

int BlackBox::trace(int p) const {
    int x, y, dx, dy;
    port(p, x, y, dx, dy);
    bool inside = false;
    for (int step = 0; step < 4 * CELLS; step++) {
        int ax = x + dx, ay = y + dy;
        bool in = ax >= 0 && ay >= 0 && ax < N && ay < N;
        if (in && atom[ay * N + ax]) return HIT;
        // The two squares diagonally ahead.
        int lx = ax - dy, ly = ay + dx, rx = ax + dy, ry = ay - dx;
        bool l = lx >= 0 && ly >= 0 && lx < N && ly < N && atom[ly * N + lx];
        bool r = rx >= 0 && ry >= 0 && rx < N && ry < N && atom[ry * N + rx];
        if (l || r) {
            if (!inside) return REFLECT;  // turned back before it was fairly in
            if (l && r) {
                dx = -dx;
                dy = -dy;
            } else if (l) {  // away from the atom on that side
                int t = dx;
                dx = dy;
                dy = -t;
            } else {
                int t = dx;
                dx = -dy;
                dy = t;
            }
            continue;
        }
        x = ax;
        y = ay;
        if (!in) {
            int q = portAt(x, y);
            return q == p || q < 0 ? (int)REFLECT : q;
        }
        inside = true;
    }
    return REFLECT;
}

bool BlackBox::fire(int p) {
    if (declared || p < 0 || p >= PORTS || result[p] != UNUSED) return false;
    int r = trace(p);
    rays++;
    result[p] = (int8_t)r;
    if (r >= 0) {
        paths++;
        result[r] = (int8_t)p;
        label[p] = label[r] = (int8_t)paths;
    }
    return true;
}

void BlackBox::toggle(int c) {
    if (declared || c < 0 || c >= CELLS) return;
    if (!mark[c] && marks() >= atoms) return;
    mark[c] = !mark[c];
}

int BlackBox::marks() const {
    int n = 0;
    for (int i = 0; i < CELLS; i++) n += mark[i] ? 1 : 0;
    return n;
}

bool BlackBox::declare() {
    if (declared || marks() != atoms) return false;
    declared = true;
    return true;
}

int BlackBox::wrong() const {
    int n = 0;
    for (int i = 0; i < CELLS; i++) n += mark[i] && !atom[i] ? 1 : 0;
    return n;
}

int BlackBox::points() const { return rays + paths + (declared ? 5 * wrong() : 0); }

// ===========================================================================
// Cipher 1586
// ===========================================================================

namespace {
struct Quote {
    const char* text;
    const char* author;
};
const Quote kQuotes[] = {
    {"THE BETTER PART OF VALOUR IS DISCRETION", "Shakespeare, Henry IV"},
    {"ALL THAT GLISTERS IS NOT GOLD", "Shakespeare, The Merchant of Venice"},
    {"BREVITY IS THE SOUL OF WIT", "Shakespeare, Hamlet"},
    {"THE COURSE OF TRUE LOVE NEVER DID RUN SMOOTH", "Shakespeare, A Midsummer Night's Dream"},
    {"WE ARE SUCH STUFF AS DREAMS ARE MADE ON", "Shakespeare, The Tempest"},
    {"THE LADY DOTH PROTEST TOO MUCH, METHINKS", "Shakespeare, Hamlet"},
    {"COWARDS DIE MANY TIMES BEFORE THEIR DEATHS", "Shakespeare, Julius Caesar"},
    {"UNEASY LIES THE HEAD THAT WEARS A CROWN", "Shakespeare, Henry IV"},
    {"NOW IS THE WINTER OF OUR DISCONTENT", "Shakespeare, Richard III"},
    {"A HORSE! A HORSE! MY KINGDOM FOR A HORSE!", "Shakespeare, Richard III"},
    {"SOME ARE BORN GREAT, SOME ACHIEVE GREATNESS", "Shakespeare, Twelfth Night"},
    {"A LITTLE LEARNING IS A DANGEROUS THING", "Alexander Pope"},
    {"TO ERR IS HUMAN, TO FORGIVE DIVINE", "Alexander Pope"},
    {"HOPE SPRINGS ETERNAL IN THE HUMAN BREAST", "Alexander Pope"},
    {"THE PROPER STUDY OF MANKIND IS MAN", "Alexander Pope"},
    {"KNOWLEDGE ITSELF IS POWER", "Francis Bacon"},
    {"READING MAKETH A FULL MAN", "Francis Bacon"},
    {"NO MAN IS AN ISLAND, ENTIRE OF ITSELF", "John Donne"},
    {"THE PEN IS MIGHTIER THAN THE SWORD", "Edward Bulwer-Lytton"},
    {"IT WAS THE BEST OF TIMES, IT WAS THE WORST OF TIMES", "Charles Dickens"},
    {"ENGLAND EXPECTS THAT EVERY MAN WILL DO HIS DUTY", "Nelson's signal at Trafalgar"},
    {"DOCTOR LIVINGSTONE, I PRESUME?", "Henry Morton Stanley"},
    {"I THINK, THEREFORE I AM", "Descartes"},
    {"I CAME, I SAW, I CONQUERED", "Julius Caesar"},
    {"TIME AND TIDE WAIT FOR NO MAN", "Proverb"},
    {"A ROLLING STONE GATHERS NO MOSS", "Proverb"},
    {"FORTUNE FAVOURS THE BOLD", "Proverb"},
    {"WHERE THERE IS A WILL THERE IS A WAY", "Proverb"},
    {"NECESSITY IS THE MOTHER OF INVENTION", "Proverb"},
    {"THE CHILD IS FATHER OF THE MAN", "William Wordsworth"},
    {"A THING OF BEAUTY IS A JOY FOR EVER", "John Keats"},
    {"WATER, WATER, EVERY WHERE, NOR ANY DROP TO DRINK", "Samuel Taylor Coleridge"},
    {"TIS BETTER TO HAVE LOVED AND LOST THAN NEVER TO HAVE LOVED AT ALL", "Alfred Tennyson"},
    {"IN THE BEGINNING WAS THE WORD", "The Gospel of John"},
    {"THE RACE IS NOT TO THE SWIFT, NOR THE BATTLE TO THE STRONG", "Ecclesiastes"},
    {"A SOFT ANSWER TURNETH AWAY WRATH", "Proverbs"},
    {"GIVE ME A PLACE TO STAND AND I SHALL MOVE THE EARTH", "Archimedes"},
    {"THE UNEXAMINED LIFE IS NOT WORTH LIVING", "Socrates"},
    {"THREE MAY KEEP A SECRET, IF TWO OF THEM ARE DEAD", "Benjamin Franklin"},
    {"IN MY END IS MY BEGINNING", "The motto of Mary, Queen of Scots"},
};
}

Cryptogram::Cryptogram() {
    for (int i = 0; i < 26; i++) {
        key[i] = (uint8_t)((i + 1) % 26);
        guess[i] = NONE;
        given[i] = false;
    }
}

int Cryptogram::quoteCount() { return (int)(sizeof(kQuotes) / sizeof(kQuotes[0])); }
const char* Cryptogram::text(int q) { return kQuotes[clampInt(q, 0, quoteCount() - 1)].text; }
const char* Cryptogram::author(int q) { return kQuotes[clampInt(q, 0, quoteCount() - 1)].author; }

void Cryptogram::start(int q, Random& rng) {
    *this = Cryptogram();
    quote = clampInt(q, 0, quoteCount() - 1);
    // No letter stands for itself.
    for (int tries = 0; tries < 500; tries++) {
        for (int i = 0; i < 26; i++) key[i] = (uint8_t)i;
        rng.shuffle(key, 26);
        bool fixed = false;
        for (int i = 0; i < 26; i++) fixed = fixed || key[i] == i;
        if (!fixed) return;
    }
    for (int i = 0; i < 26; i++) key[i] = (uint8_t)((i + 1) % 26);
}

char Cryptogram::cipher(char plain) const {
    return plain >= 'A' && plain <= 'Z' ? (char)('A' + key[plain - 'A']) : plain;
}

int Cryptogram::plainFor(int c) const {
    for (int i = 0; i < 26; i++)
        if (key[i] == c) return i;
    return 0;
}

bool Cryptogram::used(int c) const {
    int plain = plainFor(c);
    for (const char* p = text(quote); *p; p++)
        if (*p == 'A' + plain) return true;
    return false;
}

void Cryptogram::assign(int c, int plainLetter) {
    if (solved || c < 0 || c >= 26 || given[c]) return;
    if (plainLetter == NONE || plainLetter < 0 || plainLetter >= 26) {
        guess[c] = NONE;
        return;
    }
    // A plain letter can stand under only one cipher letter.
    for (int i = 0; i < 26; i++) {
        if (i == c || guess[i] != plainLetter) continue;
        if (given[i]) return;
        guess[i] = NONE;
    }
    guess[c] = (uint8_t)plainLetter;
    if (left() == 0) solved = true;
}

bool Cryptogram::hint(Random& rng) {
    if (solved) return false;
    int open[26], n = 0;
    for (int c = 0; c < 26; c++)
        if (used(c) && guess[c] != plainFor(c)) open[n++] = c;
    if (n == 0) return false;
    int c = open[rng.below(n)], plain = plainFor(c);
    for (int i = 0; i < 26; i++)
        if (i != c && guess[i] == plain) guess[i] = NONE;
    guess[c] = (uint8_t)plain;
    given[c] = true;
    hints++;
    if (left() == 0) solved = true;
    return true;
}

int Cryptogram::left() const {
    int n = 0;
    for (int c = 0; c < 26; c++)
        if (used(c) && guess[c] != plainFor(c)) n++;
    return n;
}

// ===========================================================================
// Mosaic 79
// ===========================================================================

Nonogram::Nonogram() {
    memset(picture, 0, sizeof(picture));
    memset(cell, OPEN, sizeof(cell));
}

int Nonogram::sideFor(int level) {
    static const int kSide[LEVELS] = {6, 8, 10};
    return kSide[clampInt(level, 0, LEVELS - 1)];
}

int Nonogram::clue(bool isRow, int index, int* runs) const {
    int n = 0, run = 0;
    for (int i = 0; i < side; i++) {
        bool on = isRow ? picture[at(index, i)] : picture[at(i, index)];
        if (on) {
            run++;
        } else if (run) {
            if (runs) runs[n] = run;
            n++;
            run = 0;
        }
    }
    if (run) {
        if (runs) runs[n] = run;
        n++;
    }
    return n;
}

int Nonogram::laid(bool isRow, int index, int* runs) const {
    int n = 0, run = 0;
    for (int i = 0; i < side; i++) {
        bool on = (isRow ? cell[at(index, i)] : cell[at(i, index)]) == TILE;
        if (on) {
            run++;
        } else if (run) {
            if (runs) runs[n] = run;
            n++;
            run = 0;
        }
    }
    if (run) {
        if (runs) runs[n] = run;
        n++;
    }
    return n;
}

bool Nonogram::lineDone(bool isRow, int index) const {
    int a[MAX_RUNS + 1], b[MAX_RUNS + 1];
    int na = clue(isRow, index, a), nb = laid(isRow, index, b);
    if (na != nb) return false;
    for (int i = 0; i < na; i++)
        if (a[i] != b[i]) return false;
    return true;
}

void Nonogram::set(int row, int col, int v) {
    if (row < 0 || col < 0 || row >= side || col >= side) return;
    cell[at(row, col)] = (uint8_t)clampInt(v, OPEN, BARE);
}

bool Nonogram::solved() const {
    for (int i = 0; i < side; i++)
        if (!lineDone(true, i) || !lineDone(false, i)) return false;
    return true;
}

namespace {
// Every way of laying the runs in a line of n squares that agrees with
// what is known; gathers the squares that are tiled in all of them and in
// any of them.
void layRuns(const int* runs, int count, int i, int from, int n, unsigned sofar, unsigned tiles, unsigned bare,
             unsigned& inAll, unsigned& inAny, bool& found) {
    if (i == count) {
        if (tiles & ~sofar) return;  // a known tile left uncovered
        inAll &= sofar;
        inAny |= sofar;
        found = true;
        return;
    }
    int need = 0;
    for (int k = i; k < count; k++) need += runs[k] + (k > i ? 1 : 0);
    for (int s = from; s + need <= n; s++) {
        unsigned run = ((1u << runs[i]) - 1u) << s;
        if (run & bare) continue;
        // Nothing known to be tiled may be skipped over before this run.
        unsigned skipped = ((1u << s) - 1u) & ~((1u << from) - 1u);
        if (tiles & skipped) break;
        layRuns(runs, count, i + 1, s + runs[i] + 1, n, sofar | run, tiles, bare, inAll, inAny, found);
    }
}
}

bool Nonogram::logical() const {
    uint8_t known[CELLS];
    memset(known, OPEN, sizeof(known));
    bool changed = true;
    while (changed) {
        changed = false;
        for (int pass = 0; pass < 2; pass++) {
            bool isRow = pass == 0;
            for (int index = 0; index < side; index++) {
                int runs[MAX_RUNS + 1];
                int count = clue(isRow, index, runs);
                unsigned tiles = 0, bare = 0;
                for (int i = 0; i < side; i++) {
                    uint8_t k = isRow ? known[at(index, i)] : known[at(i, index)];
                    if (k == TILE) tiles |= 1u << i;
                    else if (k == BARE) bare |= 1u << i;
                }
                unsigned inAll = (1u << side) - 1u, inAny = 0;
                bool found = false;
                layRuns(runs, count, 0, 0, side, 0, tiles, bare, inAll, inAny, found);
                if (!found) return false;
                for (int i = 0; i < side; i++) {
                    int c = isRow ? at(index, i) : at(i, index);
                    if (known[c] != OPEN) continue;
                    if (inAll & (1u << i)) {
                        known[c] = TILE;
                        changed = true;
                    } else if (!(inAny & (1u << i))) {
                        known[c] = BARE;
                        changed = true;
                    }
                }
            }
        }
    }
    for (int r = 0; r < side; r++)
        for (int c = 0; c < side; c++)
            if (known[at(r, c)] == OPEN) return false;
    return true;
}

bool Nonogram::generate(int level, Random& rng) {
    side = sideFor(level);
    memset(cell, OPEN, sizeof(cell));
    for (int attempt = 0; attempt < 400; attempt++) {
        memset(picture, 0, sizeof(picture));
        // Mosaics are symmetrical more often than not: mirror the left half.
        bool mirror = attempt < 300;
        int density = 52 + rng.below(14);
        for (int r = 0; r < side; r++) {
            for (int c = 0; c < side; c++) {
                if (mirror && c >= (side + 1) / 2) picture[at(r, c)] = picture[at(r, side - 1 - c)];
                else picture[at(r, c)] = chance(rng, density);
            }
        }
        bool dull = false;
        for (int i = 0; i < side && !dull; i++) dull = clue(true, i, nullptr) == 0 || clue(false, i, nullptr) == 0;
        if (dull) continue;
        if (logical()) return true;
    }
    return false;
}

// ===========================================================================
// Lamplighter 1807
// ===========================================================================

Lamps::Lamps() {
    for (int i = 0; i < CELLS; i++) lit[i] = true;
}

void Lamps::press(int row, int col) {
    if (row < 0 || col < 0 || row >= side || col >= side) return;
    static const int kD[5][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int d = 0; d < 5; d++) {
        int r = row + kD[d][0], c = col + kD[d][1];
        if (r < 0 || c < 0 || r >= side || c >= side) continue;
        lit[r * MAX + c] = !lit[r * MAX + c];
    }
    presses++;
}

int Lamps::dark() const {
    int n = 0;
    for (int r = 0; r < side; r++)
        for (int c = 0; c < side; c++)
            if (!lit[r * MAX + c]) n++;
    return n;
}

void Lamps::start(int lvl, Random& rng) {
    static const int kSide[LEVELS] = {4, 5, 5};
    static const int kPar[LEVELS] = {4, 6, 10};
    level = clampInt(lvl, 0, LEVELS - 1);
    side = kSide[level];
    par = kPar[level];
    do {
        for (int i = 0; i < CELLS; i++) lit[i] = true;
        int order[CELLS], n = side * side;
        for (int i = 0; i < n; i++) order[i] = i;
        rng.shuffle(order, n);
        for (int i = 0; i < par; i++) press(order[i] / side, order[i] % side);
    } while (solved());
    presses = 0;
}

// ===========================================================================
// The Captain's Mistress
// ===========================================================================

namespace {
const int kFourOrder[FourRow::W] = {3, 2, 4, 1, 5, 0, 6};
const int kFourDirs[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};  // row step, column step
const int kFourWin = 100000;
}

FourRow::FourRow() { start(); }

void FourRow::start() {
    memset(cell, EMPTY, sizeof(cell));
    turn = YOU;
    last = -1;
    winner = EMPTY;
    for (int i = 0; i < 4; i++) line[i] = -1;
}

int FourRow::height(int col) const {
    int n = 0;
    for (int r = 0; r < H; r++)
        if (cell[r * W + col] != EMPTY) n++;
    return n;
}

int FourRow::fourAt(int who, int* out) const {
    for (int r = 0; r < H; r++) {
        for (int c = 0; c < W; c++) {
            for (int d = 0; d < 4; d++) {
                int er = r + 3 * kFourDirs[d][0], ec = c + 3 * kFourDirs[d][1];
                if (er < 0 || er >= H || ec < 0 || ec >= W) continue;
                bool all = true;
                for (int k = 0; k < 4 && all; k++)
                    all = cell[(r + k * kFourDirs[d][0]) * W + c + k * kFourDirs[d][1]] == who;
                if (!all) continue;
                if (out)
                    for (int k = 0; k < 4; k++) out[k] = (r + k * kFourDirs[d][0]) * W + c + k * kFourDirs[d][1];
                return 1;
            }
        }
    }
    return 0;
}

bool FourRow::drop(int col) {
    if (!canDrop(col)) return false;
    int r = H - 1 - height(col);
    cell[r * W + col] = (uint8_t)turn;
    last = r * W + col;
    if (fourAt(turn, line)) {
        winner = turn;
    } else {
        bool full = true;
        for (int c = 0; c < W; c++) full = full && height(c) == H;
        if (full) winner = DRAWN;
        else turn = turn == YOU ? READER : YOU;
    }
    return true;
}

int FourRow::evaluate(int who) const {
    static const int kMine[5] = {0, 1, 4, 20, 0};
    static const int kTheirs[5] = {0, 1, 4, 24, 0};
    int opp = who == YOU ? READER : YOU, score = 0;
    for (int r = 0; r < H; r++) {
        for (int c = 0; c < W; c++) {
            if (c == W / 2) score += cell[r * W + c] == who ? 2 : (cell[r * W + c] == opp ? -2 : 0);
            for (int d = 0; d < 4; d++) {
                int er = r + 3 * kFourDirs[d][0], ec = c + 3 * kFourDirs[d][1];
                if (er < 0 || er >= H || ec < 0 || ec >= W) continue;
                int mine = 0, theirs = 0;
                for (int k = 0; k < 4; k++) {
                    int v = cell[(r + k * kFourDirs[d][0]) * W + c + k * kFourDirs[d][1]];
                    if (v == who) mine++;
                    else if (v == opp) theirs++;
                }
                if (theirs == 0) score += kMine[mine];
                else if (mine == 0) score -= kTheirs[theirs];
            }
        }
    }
    return score;
}

int FourRow::search(int who, int depth, int alpha, int beta) {
    int opp = who == YOU ? READER : YOU;
    int best = -kFourWin * 2;
    bool moved = false;
    for (int k = 0; k < W; k++) {
        int c = kFourOrder[k], h = height(c);
        if (h >= H) continue;
        moved = true;
        int at = (H - 1 - h) * W + c;
        cell[at] = (uint8_t)who;
        int v;
        if (fourAt(who, nullptr)) v = kFourWin + depth;  // sooner is better
        else if (depth <= 1) v = evaluate(who);
        else v = -search(opp, depth - 1, -beta, -alpha);
        cell[at] = EMPTY;
        if (v > best) best = v;
        if (v > alpha) alpha = v;
        if (alpha >= beta) break;
    }
    return moved ? best : 0;
}

int FourRow::bestMove(int level, Random& rng) const {
    int moves[W], n = 0;
    for (int c = 0; c < W; c++)
        if (height(c) < H) moves[n++] = c;
    if (n == 0 || winner != EMPTY) return -1;
    FourRow b = *this;
    int who = turn, opp = who == YOU ? READER : YOU;
    // Whatever the level: take a win, and stop one.
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < n; i++) {
            int at = (H - 1 - b.height(moves[i])) * W + moves[i];
            b.cell[at] = (uint8_t)(pass == 0 ? who : opp);
            bool four = b.fourAt(pass == 0 ? who : opp, nullptr) != 0;
            b.cell[at] = EMPTY;
            if (four && (pass == 0 || level > 0 || chance(rng, 70))) return moves[i];
        }
    }
    rng.shuffle(moves, n);
    if (level <= 0 && chance(rng, 30)) return moves[0];
    if (level == 1 && chance(rng, 12)) return moves[0];  // even a club player nods
    // Centre columns first among equals.
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            int di = moves[i] > 3 ? moves[i] - 3 : 3 - moves[i], dj = moves[j] > 3 ? moves[j] - 3 : 3 - moves[j];
            if (dj < di) {
                int t = moves[i];
                moves[i] = moves[j];
                moves[j] = t;
            }
        }
    int depth = level <= 0 ? 1 : (level == 1 ? 2 : 6);
    int best = moves[0], alpha = -kFourWin * 2;
    for (int i = 0; i < n; i++) {
        int at = (H - 1 - b.height(moves[i])) * W + moves[i];
        b.cell[at] = (uint8_t)who;
        int v;
        if (b.fourAt(who, nullptr)) v = kFourWin + depth;
        else if (depth <= 1) v = b.evaluate(who);
        else v = -b.search(opp, depth - 1, -kFourWin * 2, -alpha);
        b.cell[at] = EMPTY;
        if (v > alpha) {
            alpha = v;
            best = moves[i];
        }
    }
    return best;
}

// ===========================================================================
// MENACE 1961
// ===========================================================================

namespace {
// The eight ways of turning the board over: where each square goes.
const uint8_t kSym[8][9] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8}, {2, 5, 8, 1, 4, 7, 0, 3, 6}, {8, 7, 6, 5, 4, 3, 2, 1, 0}, {6, 3, 0, 7, 4, 1, 8, 5, 2},
    {2, 1, 0, 5, 4, 3, 8, 7, 6}, {6, 7, 8, 3, 4, 5, 0, 1, 2}, {0, 3, 6, 1, 4, 7, 2, 5, 8}, {8, 5, 2, 7, 4, 1, 6, 3, 0},
};
const uint8_t kLines[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
const int kStartBeads[4] = {4, 3, 2, 1};  // by the machine's move: first, second, third, fourth
}

Menace::Menace() { forgetAll(); }

// In place: a spare Menace on the stack would be four kilobytes of it.
void Menace::forgetAll() {
    memset(box, 0, sizeof(box));
    memset(board, EMPTY, sizeof(board));
    memset(history, 0, sizeof(history));
    for (int i = 0; i < 5; i++) usedBox[i] = usedBead[i] = 0;
    for (int i = 0; i < 9; i++) shown[i] = -1;
    for (int i = 0; i < 3; i++) line[i] = -1;
    boxes = used = 0;
    result = PLAYING;
    games = machineWins = yourWins = draws = 0;
    historyN = 0;
    change = 0;
}

bool Menace::begun() const {
    for (int i = 0; i < 9; i++)
        if (board[i] != EMPTY) return true;
    return false;
}

int Menace::beadsLeft() const {
    int n = 0;
    for (int i = 0; i < boxes; i++)
        for (int b = 0; b < 9; b++) n += box[i].beads[b];
    return n;
}

int Menace::winnerOf(int* out) const {
    for (int l = 0; l < 8; l++) {
        int a = board[kLines[l][0]];
        if (a != EMPTY && a == board[kLines[l][1]] && a == board[kLines[l][2]]) {
            if (out)
                for (int k = 0; k < 3; k++) out[k] = kLines[l][k];
            return a;
        }
    }
    return EMPTY;
}

int Menace::findBox(const uint8_t* b, int& symmetry) {
    int bestCode = 1 << 30;
    symmetry = 0;
    for (int s = 0; s < 8; s++) {
        uint8_t t[9];
        for (int i = 0; i < 9; i++) t[kSym[s][i]] = b[i];
        int code = 0;
        for (int i = 8; i >= 0; i--) code = code * 3 + t[i];
        if (code < bestCode) {
            bestCode = code;
            symmetry = s;
        }
    }
    for (int i = 0; i < boxes; i++)
        if (box[i].code == bestCode) return i;
    if (boxes >= MAX_BOXES) return -1;
    Box& nb = box[boxes];
    nb.code = (uint16_t)bestCode;
    int pieces = 0;
    for (int i = 0; i < 9; i++) pieces += b[i] != EMPTY ? 1 : 0;
    int start = kStartBeads[clampInt(pieces / 2, 0, 3)];
    for (int i = 0; i < 9; i++) nb.beads[kSym[symmetry][i]] = b[i] == EMPTY ? (uint8_t)start : 0;
    return boxes++;
}

void Menace::finish(int r) {
    result = r;
    int delta = r == MACHINE_WON ? 3 : (r == DRAWN ? 1 : -1);
    change = 0;
    for (int i = 0; i < used; i++) {
        uint8_t& beads = box[usedBox[i]].beads[usedBead[i]];
        int v = clampInt(beads + delta, 0, 250);
        change += v - beads;
        beads = (uint8_t)v;
    }
    games++;
    if (r == MACHINE_WON) machineWins++;
    else if (r == YOU_WON) yourWins++;
    else draws++;
    if (historyN >= HISTORY) {
        memmove(history, history + 1, HISTORY - 1);
        historyN = HISTORY - 1;
    }
    history[historyN++] = (uint8_t)r;
}

void Menace::machineMove(Random& rng) {
    int empty[9], n = 0;
    for (int i = 0; i < 9; i++)
        if (board[i] == EMPTY) empty[n++] = i;
    for (int i = 0; i < 9; i++) shown[i] = -1;
    if (n == 0) return;
    int cellPicked = empty[0];
    int symmetry = 0;
    int b = n > 1 ? findBox(board, symmetry) : -1;  // the last square needs no box
    if (b >= 0) {
        int total = 0;
        for (int i = 0; i < n; i++) total += box[b].beads[kSym[symmetry][empty[i]]];
        if (total == 0) {
            // An empty box: the machine has learnt that this position is
            // lost. It is refilled, so that it can go on playing.
            int pieces = 9 - n;
            for (int i = 0; i < n; i++) box[b].beads[kSym[symmetry][empty[i]]] = (uint8_t)kStartBeads[clampInt(pieces / 2, 0, 3)];
            for (int i = 0; i < n; i++) total += box[b].beads[kSym[symmetry][empty[i]]];
        }
        for (int i = 0; i < n; i++) shown[empty[i]] = box[b].beads[kSym[symmetry][empty[i]]];
        int draw = rng.below(total);
        for (int i = 0; i < n; i++) {
            draw -= box[b].beads[kSym[symmetry][empty[i]]];
            if (draw < 0) {
                cellPicked = empty[i];
                break;
            }
        }
        if (used < 5) {
            usedBox[used] = b;
            usedBead[used] = kSym[symmetry][cellPicked];
            used++;
        }
    } else if (n > 1) {
        cellPicked = empty[rng.below(n)];
    }
    board[cellPicked] = MACHINE;
    if (winnerOf(line) == MACHINE) finish(MACHINE_WON);
    else if (n == 1) finish(DRAWN);
}

void Menace::newGame(Random& rng) {
    memset(board, EMPTY, sizeof(board));
    result = PLAYING;
    used = 0;
    change = 0;
    for (int i = 0; i < 3; i++) line[i] = -1;
    machineMove(rng);
}

bool Menace::play(int c, Random& rng) {
    if (result != PLAYING || c < 0 || c >= 9 || board[c] != EMPTY) return false;
    board[c] = YOU;
    if (winnerOf(line) == YOU) {
        finish(YOU_WON);
        return true;
    }
    machineMove(rng);
    return true;
}

// ===========================================================================
// Shut the Box
// ===========================================================================

ShutBox::ShutBox() { start(); }

void ShutBox::start() {
    for (int i = 0; i < TILES; i++) shut[i] = picked[i] = false;
    die[0] = die[1] = 1;
    dice = 2;
    round = 0;
    total = 0;
    boxesShut = 0;
    phase = ROLL;
}

bool ShutBox::mayThrowOne() const { return shut[6] && shut[7] && shut[8]; }

bool ShutBox::possible(int sum) const {
    for (int mask = 1; mask < (1 << TILES); mask++) {
        int s = 0;
        bool ok = true;
        for (int i = 0; i < TILES && ok; i++) {
            if (!(mask & (1 << i))) continue;
            if (shut[i]) ok = false;
            else s += i + 1;
        }
        if (ok && s == sum) return true;
    }
    return false;
}

int ShutBox::openSum() const {
    int s = 0;
    for (int i = 0; i < TILES; i++)
        if (!shut[i]) s += i + 1;
    return s;
}

void ShutBox::roll(bool one, Random& rng) {
    if (phase != ROLL) return;
    dice = one && mayThrowOne() ? 1 : 2;
    die[0] = 1 + rng.below(6);
    die[1] = 1 + rng.below(6);
    for (int i = 0; i < TILES; i++) picked[i] = false;
    if (possible(thrown())) {
        phase = CHOOSE;
    } else {
        total += openSum();
        phase = ROUND_OVER;
    }
}

void ShutBox::pick(int tile) {
    if (phase != CHOOSE || tile < 0 || tile >= TILES || shut[tile]) return;
    picked[tile] = !picked[tile];
}

int ShutBox::pickedSum() const {
    int s = 0;
    for (int i = 0; i < TILES; i++)
        if (picked[i] && !shut[i]) s += i + 1;
    return s;
}

bool ShutBox::confirm() {
    if (phase != CHOOSE || pickedSum() != thrown()) return false;
    for (int i = 0; i < TILES; i++) {
        if (picked[i]) shut[i] = true;
        picked[i] = false;
    }
    if (openSum() == 0) {
        boxesShut++;
        phase = ROUND_OVER;
    } else {
        phase = ROLL;
    }
    return true;
}

void ShutBox::nextRound() {
    if (phase != ROUND_OVER) return;
    if (round + 1 >= ROUNDS) {
        phase = OVER;
        return;
    }
    round++;
    for (int i = 0; i < TILES; i++) shut[i] = picked[i] = false;
    phase = ROLL;
}

// ===========================================================================
// Nine Holes
// ===========================================================================

Golf::Golf() {
    for (int c = 0; c < COLS; c++) {
        height[c] = 0;
        for (int r = 0; r < ROWS; r++) col[c][r] = NO_CARD;
    }
    for (int i = 0; i < STOCK; i++) stock[i] = 0;
}

void Golf::deal(Random& rng) {
    uint8_t pack[52];
    for (int i = 0; i < 52; i++) pack[i] = (uint8_t)i;
    rng.shuffle(pack, 52);
    int n = 0;
    for (int c = 0; c < COLS; c++) {
        height[c] = ROWS;
        for (int r = 0; r < ROWS; r++) col[c][r] = pack[n++];
    }
    waste = pack[n++];
    stockN = STOCK;
    for (int i = 0; i < STOCK; i++) stock[i] = pack[n++];
    phase = PLAYING;
}

void Golf::start(Random& rng) {
    *this = Golf();
    deal(rng);
}

bool Golf::fits(uint8_t card) const {
    if (waste == NO_CARD || card == NO_CARD) return false;
    int d = rank(card) - rank(waste);
    return d == 1 || d == -1 || d == 12 || d == -12;  // an ace and a king are neighbours too
}

bool Golf::canPlay(int c) const {
    return phase == PLAYING && c >= 0 && c < COLS && height[c] > 0 && fits(col[c][height[c] - 1]);
}

int Golf::left() const {
    int n = 0;
    for (int c = 0; c < COLS; c++) n += height[c];
    return n;
}

bool Golf::stuck() const {
    if (stockN > 0) return false;
    for (int c = 0; c < COLS; c++)
        if (canPlay(c)) return false;
    return true;
}

void Golf::finishHole() {
    if (phase != PLAYING) return;
    strokes += left();
    phase = HOLED;
}

bool Golf::play(int c) {
    if (!canPlay(c)) return false;
    waste = col[c][height[c] - 1];
    col[c][height[c] - 1] = NO_CARD;
    height[c]--;
    if (left() == 0 || stuck()) finishHole();
    return true;
}

bool Golf::turn() {
    if (phase != PLAYING || stockN <= 0) return false;
    waste = stock[--stockN];
    if (stuck()) finishHole();
    return true;
}

void Golf::nextHole(Random& rng) {
    if (phase != HOLED) return;
    if (hole + 1 >= HOLES) {
        phase = OVER;
        return;
    }
    hole++;
    deal(rng);
}

} // namespace Games
