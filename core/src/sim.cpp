#include "sim.hpp"
#include <climits>

namespace privacy_park {

namespace {

// 8-way, 1024 ≈ 1. Index 0 is still.
const int COS[9] = {0, 0, 724, 1024, 724, 0, -724, -1024, -724};
const int SIN[9] = {0, -1024, -724, 0, 724, 1024, 724, 0, -724};

// 256-way mouse aim. Index 0 is east, +Y is south (screen).
const int C256[256] = {
     1024,  1024,  1023,  1021,  1019,  1016,  1013,  1009,  1004,   999,   993,   987,   980,   972,   964,   955,
      946,   936,   926,   915,   903,   891,   878,   865,   851,   837,   822,   807,   792,   775,   759,   742,
      724,   706,   688,   669,   650,   630,   610,   590,   569,   548,   526,   505,   483,   460,   438,   415,
      392,   369,   345,   321,   297,   273,   249,   224,   200,   175,   150,   125,   100,    75,    50,    25,
        0,   -25,   -50,   -75,  -100,  -125,  -150,  -175,  -200,  -224,  -249,  -273,  -297,  -321,  -345,  -369,
     -392,  -415,  -438,  -460,  -483,  -505,  -526,  -548,  -569,  -590,  -610,  -630,  -650,  -669,  -688,  -706,
     -724,  -742,  -759,  -775,  -792,  -807,  -822,  -837,  -851,  -865,  -878,  -891,  -903,  -915,  -926,  -936,
     -946,  -955,  -964,  -972,  -980,  -987,  -993,  -999, -1004, -1009, -1013, -1016, -1019, -1021, -1023, -1024,
    -1024, -1024, -1023, -1021, -1019, -1016, -1013, -1009, -1004,  -999,  -993,  -987,  -980,  -972,  -964,  -955,
     -946,  -936,  -926,  -915,  -903,  -891,  -878,  -865,  -851,  -837,  -822,  -807,  -792,  -775,  -759,  -742,
     -724,  -706,  -688,  -669,  -650,  -630,  -610,  -590,  -569,  -548,  -526,  -505,  -483,  -460,  -438,  -415,
     -392,  -369,  -345,  -321,  -297,  -273,  -249,  -224,  -200,  -175,  -150,  -125,  -100,   -75,   -50,   -25,
        0,    25,    50,    75,   100,   125,   150,   175,   200,   224,   249,   273,   297,   321,   345,   369,
      392,   415,   438,   460,   483,   505,   526,   548,   569,   590,   610,   630,   650,   669,   688,   706,
      724,   742,   759,   775,   792,   807,   822,   837,   851,   865,   878,   891,   903,   915,   926,   936,
      946,   955,   964,   972,   980,   987,   993,   999,  1004,  1009,  1013,  1016,  1019,  1021,  1023,  1024,
};
const int S256[256] = {
        0,    25,    50,    75,   100,   125,   150,   175,   200,   224,   249,   273,   297,   321,   345,   369,
      392,   415,   438,   460,   483,   505,   526,   548,   569,   590,   610,   630,   650,   669,   688,   706,
      724,   742,   759,   775,   792,   807,   822,   837,   851,   865,   878,   891,   903,   915,   926,   936,
      946,   955,   964,   972,   980,   987,   993,   999,  1004,  1009,  1013,  1016,  1019,  1021,  1023,  1024,
     1024,  1024,  1023,  1021,  1019,  1016,  1013,  1009,  1004,   999,   993,   987,   980,   972,   964,   955,
      946,   936,   926,   915,   903,   891,   878,   865,   851,   837,   822,   807,   792,   775,   759,   742,
      724,   706,   688,   669,   650,   630,   610,   590,   569,   548,   526,   505,   483,   460,   438,   415,
      392,   369,   345,   321,   297,   273,   249,   224,   200,   175,   150,   125,   100,    75,    50,    25,
        0,   -25,   -50,   -75,  -100,  -125,  -150,  -175,  -200,  -224,  -249,  -273,  -297,  -321,  -345,  -369,
     -392,  -415,  -438,  -460,  -483,  -505,  -526,  -548,  -569,  -590,  -610,  -630,  -650,  -669,  -688,  -706,
     -724,  -742,  -759,  -775,  -792,  -807,  -822,  -837,  -851,  -865,  -878,  -891,  -903,  -915,  -926,  -936,
     -946,  -955,  -964,  -972,  -980,  -987,  -993,  -999, -1004, -1009, -1013, -1016, -1019, -1021, -1023, -1024,
    -1024, -1024, -1023, -1021, -1019, -1016, -1013, -1009, -1004,  -999,  -993,  -987,  -980,  -972,  -964,  -955,
     -946,  -936,  -926,  -915,  -903,  -891,  -878,  -865,  -851,  -837,  -822,  -807,  -792,  -775,  -759,  -742,
     -724,  -706,  -688,  -669,  -650,  -630,  -610,  -590,  -569,  -548,  -526,  -505,  -483,  -460,  -438,  -415,
     -392,  -369,  -345,  -321,  -297,  -273,  -249,  -224,  -200,  -175,  -150,  -125,  -100,   -75,   -50,   -25,
};

//                             Beat     Armour   Riot     Tracer   Interceptor  Captain
const int64_t kKindR[kKinds] = {13 * kU, 14 * kU, 15 * kU, 13 * kU, 12 * kU,     18 * kU};
const int64_t kKindHp[kKinds] = {3,      7,       10,      5,       2,           40};
const int64_t kKindSp[kKinds] = {96,     54,      72,      80,      125,         60};   // runner: 140

int64_t clamp64(int64_t v, int64_t lo, int64_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

}  // namespace

int64_t dist2(int64_t ax, int64_t ay, int64_t bx, int64_t by) {
    const int64_t dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

int64_t clampW(int64_t v) {
    return clamp64(v, 0, kWorld);
}

int dir8(int64_t dx, int64_t dy) {
    if (dx == 0 && dy == 0) return kDirStill;
    const int64_t ax = dx < 0 ? -dx : dx;
    const int64_t ay = dy < 0 ? -dy : dy;
    if (ax * 2 < ay) return dy < 0 ? kDirN : kDirS;
    if (ay * 2 < ax) return dx > 0 ? kDirE : kDirW;
    if (dx > 0) return dy < 0 ? kDirNE : kDirSE;
    return dy < 0 ? kDirNW : kDirSW;
}

int dir256(int64_t dx, int64_t dy) {
    if (dx == 0 && dy == 0) return 0;
    const int64_t ax = dx < 0 ? -dx : dx;
    const int64_t ay = dy < 0 ? -dy : dy;
    const int64_t u = ax >= ay ? ax : ay;
    const int64_t v = ax >= ay ? ay : ax;
    int n = 0;
    if (u > 0) n = (int)((v * 32 + u / 2) / u);
    if (n > 32) n = 32;
    const int a = ax >= ay ? n : (64 - n);
    if (dx >= 0 && dy >= 0) return a & 255;
    if (dx < 0 && dy >= 0) return (128 - a) & 255;
    if (dx < 0 && dy < 0) return (128 + a) & 255;
    return (256 - a) & 255;
}

void moveDir(int64_t& x, int64_t& y, int dir, int64_t speed) {
    if (dir <= 0 || dir >= kDirs || speed <= 0) return;
    x = clampW(x + (int64_t)COS[dir] * speed / 1024);
    y = clampW(y + (int64_t)SIN[dir] * speed / 1024);
}

void Sim::reset(gk::Rng* r) {
    rng = r;
    me = Node{};
    mate = Node{};
    duo = false;
    enemies.clear();
    pings.clear();
    packets.clear();
    pickups.clear();
    enemies.reserve(kMaxEnemies);
    pings.reserve(kMaxPings);
    packets.reserve(kMaxPackets);
    pickups.reserve(kMaxPickups);
    trailN = trailI = 0;
    burst = Burst{};
    meshWave = Burst{};
    for (int i = 0; i < kUpgrades; i++) up[i] = 0;
    speedBoost = 0;
    triggerBoost = 0;
    nOffer = 0;
    choosing = false;
    resumeIn = 0;
    lastPick = -1;
    duoKey = 0;
    t = 0;
    aliveTicks = 0;
    packetsGot = 0;
    hits = 0;
    kills = 0;
    xp = 0;
    need = levelNeed(1);
    level = 1;
    wave = 0;
    spawnIn = 40;
    lootIn = 8;
    fireIn = 6;
    dead = false;
    for (int i = 0; i < kWeapons; i++) wepLv[i] = 0;
    wepLv[kWepPistol] = 1;
    if (rng) {
        lootIn = 0;
        spawnLoot();
        lootIn = 0;
        spawnLoot();
        lootIn = 18;
    }
}

int64_t Sim::nodeSpeed() const {
    return kBaseSpeed + up[kUpBand] * 18 + speedBoost;
}

int64_t Sim::firePeriod() const { return firePeriodOf(me); }

int64_t Sim::firePeriodOf(const Node& n) const {
    int64_t period = 16;
    if (n.wep == kWepMachine) period = 6;
    else if (n.wep == kWepShotgun) period = 24;
    else if (n.wep == kWepDualGun) period = 13;
    else if (n.wep == kWepDualShot) period = 26;
    else if (n.wep == kWepLaser) period = 11;
    else if (n.wep == kWepDualLaser) period = 13;
    else if (n.wep == kWepDualMachine) period = 7;
    int lv = 1;
    if (n.wep >= 0 && n.wep < kWeapons && wepLv[n.wep] > 0) lv = wepLv[n.wep];
    period -= up[kUpRelay] * 2;
    period -= triggerBoost;
    period -= (lv - 1);
    if (period < 5) period = 5;
    return period;
}

int64_t Sim::draw(int what, int64_t idx, int64_t n) {
    if (!duo) return rng->below(n);
    if (n <= 1) return 0;
    return drawAt((uint64_t)t, what, idx, n);
}
int64_t Sim::drawFixed(int what, int64_t idx, int64_t n) {
    if (!duo) return rng->below(n);
    if (n <= 1) return 0;
    return drawAt(0x5eedull, what, idx, n);
}
int64_t Sim::drawAt(uint64_t when, int what, int64_t idx, int64_t n) {
    uint64_t z = duoKey ^ (when * 0x9e3779b97f4a7c15ull) ^ ((uint64_t)what << 56) ^ ((uint64_t)idx * 0xd6e8feb86659fd93ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    z ^= z >> 31;
    return (int64_t)(z % (uint64_t)n);
}

void Sim::beginDuo(int mapId) {
    (void)mapId;
    duo = true;
    // From the room's seed (the rng state both players start from); reading it draws nothing.
    duoKey = rng ? (((uint64_t)rng->s[0] << 32) | rng->s[1]) ^ (((uint64_t)rng->s[2] << 32) | rng->s[3]) : 1;
    resumeIn = 0;
    lastPick = -1;
    me.x = kSpawn0X;
    me.y = kSpawn0Y;
    mate = Node{};
    mate.x = kSpawn1X;
    mate.y = kSpawn1Y;
}

void Sim::chaseToward(int64_t& tx, int64_t& ty, int64_t x, int64_t y) const {
    tx = me.x;
    ty = me.y;
    if (!duo) return;
    if (me.out() && !mate.out()) { tx = mate.x; ty = mate.y; return; }
    if (mate.out()) return;
    if (dist2(x, y, mate.x, mate.y) < dist2(x, y, me.x, me.y)) {
        tx = mate.x;
        ty = mate.y;
    }
}

int64_t Sim::speedOf(const Enemy& e) const {
    int64_t s = kKindSp[e.kind];
    int64_t trace = (duo && me.out()) ? mate.trace : me.trace;
    if (duo && !me.out() && !mate.out() && dist2(e.x, e.y, mate.x, mate.y) < dist2(e.x, e.y, me.x, me.y)) trace = mate.trace;
    s = s * (100 + trace) / 100;
    if (e.slow > 0) {
        const int64_t mul = (e.kind == kKindRiot || e.kind == kKindCaptain) ? 75 : 50;
        s = s * mul / 100;
    }
    if (s < 8) s = 8;
    return s;
}

int Sim::nearest(int64_t x, int64_t y) const {
    int best = -1;
    int64_t bd = INT64_MAX;
    for (int i = 0; i < (int)enemies.size(); i++) {
        if (!enemies[(size_t)i].alive) continue;
        const int64_t d = dist2(x, y, enemies[(size_t)i].x, enemies[(size_t)i].y);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void Sim::trailPush() {
    if (!me.moving) return;
    trail[trailI] = {me.x, me.y};
    trailI = (trailI + 1) % kTrail;
    if (trailN < kTrail) trailN++;
}

void Sim::trailHit() {
    return; // walking leaves no line and no trail damage
    const int64_t rr = (12 * kU) * (12 * kU);
    for (Enemy& e : enemies) {
        if (!e.alive) continue;
        bool hit = false;
        const int n = trailN;
        for (int k = 0; k < n; k++) {
            const TrailPt& p = trail[(trailI - 1 - k + kTrail * 4) % kTrail];
            if (dist2(e.x, e.y, p.x, p.y) <= rr) { hit = true; break; }
        }
        if (!hit) continue;
        e.slow = 10;
        if ((t & 3) == 0) hurtEnemy(e, 1);
    }
}

void Sim::spawnEnemyAt(int kind, int64_t x, int64_t y) {
    Enemy* slot = nullptr;
    for (Enemy& e : enemies) if (!e.alive) { slot = &e; break; }
    if (!slot) {
        if ((int)enemies.size() >= kMaxEnemies) return;
        enemies.push_back(Enemy{});
        slot = &enemies.back();
    }
    Enemy& e = *slot;
    e = Enemy{};
    e.alive = true;
    e.kind = kind < 0 ? 0 : (kind >= kKinds ? kKinds - 1 : kind);
    e.r = kKindR[e.kind];
    int64_t bonus = 0;
    if (wave > 3) bonus = (wave - 3) / 2;
    e.hp = e.maxHp = kKindHp[e.kind] + (e.kind == kKindCaptain ? wave * 2 : bonus);
    if (e.kind == kKindCaptain) e.call = kCaptainCallTicks;
    e.x = clampW(x);
    e.y = clampW(y);
    int64_t tx = 0, ty = 0;
    chaseToward(tx, ty, x, y);
    e.dir = dir8(tx - e.x, ty - e.y);
}

void Sim::spawnGroup(int n, int g) {
    if (n < 1) return;
    int64_t ox = 0, oy = 0;
    if (duo) {
        // Co-op timetable: wave w's group g always comes from the same spot on the park edge, from the
        // room key alone. No player position takes part, so both PCs spawn it in the same place even
        // while one is still guessing where the other runner stands.
        const int64_t key = wave * 8 + g;
        const int64_t side = draw(1, key, 4);
        const int64_t along = 100 * kU + draw(2, key, kWorld - 200 * kU);
        if (side == 0) { ox = 0; oy = along; }
        else if (side == 1) { ox = kWorld; oy = along; }
        else if (side == 2) { ox = along; oy = 0; }
        else { ox = along; oy = kWorld; }
    }
    int tries = duo ? 8 : 0;
    while (tries < 8) {
        const int64_t side = draw(1, g * 16 + tries, 4);
        const int64_t along = draw(2, g * 16 + tries, kWorld);
        if (side == 0) { ox = 0; oy = along; }
        else if (side == 1) { ox = kWorld; oy = along; }
        else if (side == 2) { ox = along; oy = 0; }
        else { ox = along; oy = kWorld; }
        tries++;
        int64_t tx = 0, ty = 0;
        chaseToward(tx, ty, ox, oy);
        if (dist2(ox, oy, tx, ty) >= (220 * kU) * (220 * kU)) break;
    }
    const int64_t spread = 20 * kU;
    for (int i = 0; i < n; i++) {
        int kind = kKindBeat;
        if (wave <= 1) {
            kind = kKindBeat;
        } else if (wave == 2) {
            kind = (i == 0) ? kKindArmor : kKindBeat;
        } else {
            const int64_t roll = draw(3, (wave * 8 + g) * 16 + i, 100);
            if (wave >= 4 && roll < 30) kind = kKindRiot;
            else if (roll < 58) kind = kKindArmor;
        }
        const int64_t jx = draw(4, (wave * 8 + g) * 16 + i, 9) - 4;
        const int64_t jy = draw(5, (wave * 8 + g) * 16 + i, 9) - 4;
        spawnEnemyAt(kind, ox + jx * spread, oy + jy * spread);
    }
}

void Sim::spawnWave() {
    if (spawnIn > 0) { spawnIn--; return; }
    int live = 0;
    for (const Enemy& e : enemies) if (e.alive) live++;
    // Solo: a full park holds the next wave back. Co-op keeps the timetable: the wave comes on time
    // and brings only as many cops as there are free places (kills can't shift the schedule).
    if (live >= kMaxEnemies && !duo) { spawnIn = 12; return; }
    wave++;
    int groups = 1;
    if (wave >= 5) groups = 2;
    if (wave >= 8) groups = 3;
    if (wave >= 12) groups = 4;
    int squad = 3;
    if (wave >= 4) squad = 4;
    if (wave >= 7) squad = 5;
    if (wave >= 11) squad = 6;
    for (int g = 0; g < groups; g++) spawnGroup(squad, g);
    if (wave >= 2) spawnTracers();
    if (wave >= 3 && wave % 2 == 1) spawnInterceptors();
    if (wave % 5 == 0) spawnCaptain();
    int64_t gap = 150 - wave * 6;
    if (gap < 55) gap = 55;
    spawnIn = gap;
}

// One of the 8 directions as a unit step (still: none).
void Sim::dirVec(int d, int64_t& dx, int64_t& dy) {
    static const int kDx[kDirs] = {0, 0, 1, 1, 1, 0, -1, -1, -1};
    static const int kDy[kDirs] = {0, -1, -1, 0, 1, 1, 1, 0, -1};
    if (d < 0 || d >= kDirs) d = kDirStill;
    dx = kDx[d];
    dy = kDy[d];
}

// Tracers: one per wave from wave 2 (two from wave 6), each from its own spot on an edge.
void Sim::spawnTracers() {
    const int n = wave >= 6 ? 2 : 1;
    for (int i = 0; i < n; i++) {
        const int64_t side = draw(20, wave * 4 + i, 4);
        const int64_t along = 150 * kU + draw(21, wave * 4 + i, kWorld - 300 * kU);
        const int64_t x = side == 0 ? 0 : side == 1 ? kWorld : along;
        const int64_t y = side == 2 ? 0 : side == 3 ? kWorld : along;
        spawnEnemyAt(kKindTracer, x, y);
    }
}

// Interceptors: a pair (a trio from wave 8) from two opposite edges at once, to cut off kiting.
void Sim::spawnInterceptors() {
    const int n = wave >= 8 ? 3 : 2;
    const bool across = draw(15, wave, 2) == 0;   // west + east, or north + south
    for (int i = 0; i < n; i++) {
        const int64_t along = 150 * kU + draw(16, wave * 8 + i, kWorld - 300 * kU);
        const bool far = (i % 2) == 1;
        const int64_t x = across ? (far ? kWorld : 0) : along;
        const int64_t y = across ? along : (far ? kWorld : 0);
        spawnEnemyAt(kKindInterceptor, x, y);
    }
}

// The SWAT Captain: one per 5th wave, from an edge.
void Sim::spawnCaptain() {
    const int64_t side = draw(17, wave, 4);
    const int64_t along = 200 * kU + draw(18, wave, kWorld - 400 * kU);
    const int64_t x = side == 0 ? 0 : side == 1 ? kWorld : along;
    const int64_t y = side == 2 ? 0 : side == 3 ? kWorld : along;
    spawnEnemyAt(kKindCaptain, side < 2 ? x : along, side < 2 ? along : y);
}

// Backup: a Beat Cop from each of the four edges, lined up with whoever the Captain chases (tx, ty).
void Sim::captainCalls(int64_t tx, int64_t ty) {
    spawnEnemyAt(kKindBeat, 0, ty);
    spawnEnemyAt(kKindBeat, kWorld, ty);
    spawnEnemyAt(kKindBeat, tx, 0);
    spawnEnemyAt(kKindBeat, tx, kWorld);
}

// How many Tracers have this runner inside their radar ring.
int64_t Sim::tracersNear(const Node& n) const {
    int64_t c = 0;
    for (const Enemy& e : enemies)
        if (e.alive && e.kind == kKindTracer && dist2(e.x, e.y, n.x, n.y) <= kTracerR * kTracerR) c++;
    return c;
}

void Sim::spawnLoot() {
    if (lootIn > 0) { lootIn--; return; }
    lootIn = 33 + draw(6, 0, 27);   // a new drop in the park every 1.1-2 s
    Pickup* slot = freePickup();
    if (!slot) return;
    Pickup& p = *slot;
    p = Pickup{};
    const int64_t lo = 120 * kU;
    const int64_t span = 1560 * kU;
    const int64_t minD = 110 * kU;
    const int64_t min2 = minD * minD;
    int tries = 48;
    bool far = false;
    do {
        p.x = lo + draw(7, tries, span);
        p.y = lo + draw(8, tries, span);
        far = dist2(p.x, p.y, me.x, me.y) > min2 && (!duo || mate.out() || dist2(p.x, p.y, mate.x, mate.y) > min2);
        if (far) {
            for (const Pickup& o : pickups) {
                if (!o.alive) continue;
                if (&o == &p) continue;
                if (dist2(p.x, p.y, o.x, o.y) <= (140 * kU) * (140 * kU)) { far = false; break; }
            }
        }
        tries--;
    } while (tries > 0 && !far);
    if (!far) return;
    rollLoot(p, 0, false);
}

Pickup* Sim::freePickup() {
    for (Pickup& p : pickups) if (!p.alive) return &p;
    if ((int)pickups.size() >= kMaxPickups) return nullptr;
    pickups.push_back(Pickup{});
    return &pickups.back();
}

void Sim::rollLoot(Pickup& p, int64_t idx, bool fromCop) {
    p.alive = true;
    // 32% a gun (all 8 ids), 26% LV+ for the held gun, 26% a med kit, 12% a shield, 4% +1 life
    // (a cop never drops a life: that one turns into a med kit).
    const int roll = (int)draw(9, idx, 100);
    if (roll < 32) {
        p.kind = kPickWeapon;
        p.id = (int)draw(10, idx, kWeapons);
    } else if (roll < 58) {
        p.kind = kPickWepUp;
        p.id = me.wep;
    } else if (roll < 84 || (fromCop && roll >= 96)) {
        p.kind = kPickHeal;
        p.id = 0;
    } else if (roll < 96) {
        p.kind = kPickBoost;
        p.id = kBoostShield;
    } else {
        p.kind = kPickLife;
        p.id = 0;
    }
}

void Sim::thinkEnemies() {
    // Captains' calls are spawned after the loop: a spawn can grow `enemies` and move it.
    int64_t callX[4], callY[4];
    int calls = 0;
    for (Enemy& e : enemies) {
        if (!e.alive) continue;
        const int64_t slot = &e - enemies.data();
        if (e.slow > 0) e.slow--;
        if (e.wait > 0) { e.wait--; }
        else {
            int64_t tx = 0, ty = 0;
            chaseToward(tx, ty, e.x, e.y);
            e.dir = dir8(tx - e.x, ty - e.y);
            if (e.kind == kKindArmor) {
                const int64_t jx = draw(11, slot, 5);
                const int64_t jy = draw(12, slot, 5);
                e.dir = dir8(tx - e.x + (jx - 2) * 40 * kU, ty - e.y + (jy - 2) * 40 * kU);
                e.wait = 6;
            } else if (e.kind == kKindRiot || e.kind == kKindCaptain) {
                e.wait = 2;
            } else {
                e.wait = 1;
            }
        }
        moveDir(e.x, e.y, e.dir, speedOf(e));
        if (e.kind == kKindCaptain && --e.call <= 0 && calls < 4) {
            e.call = kCaptainCallTicks;
            chaseToward(callX[calls], callY[calls], e.x, e.y);
            calls++;
        }
    }
    for (int i = 0; i < calls; i++) captainCalls(callX[i], callY[i]);
}

void Sim::hurtEnemy(Enemy& e, int64_t dmg) {
    if (!e.alive || dmg <= 0) return;
    const int64_t dealt = dmg < e.hp ? dmg : e.hp;
    e.hp -= dmg;
    hits += dealt;
    if (e.hp <= 0) killEnemy(e);
}

void Sim::killEnemy(Enemy& e) {
    if (!e.alive) return;
    e.alive = false;
    kills++;
    bool clear = true;   // never on top of another drop (their badges would overlap)
    for (const Pickup& o : pickups) if (o.alive && dist2(o.x, o.y, e.x, e.y) < (90 * kU) * (90 * kU)) { clear = false; break; }
    if (e.kind == kKindCaptain) {   // a Captain always drops big: a shield, dual lasers or dual shotguns
        if (Pickup* d = freePickup()) {
            *d = Pickup{};
            d->alive = true;
            d->x = e.x;
            d->y = e.y;
            const int64_t pick = draw(19, kills, 3);
            if (pick == 0) { d->kind = kPickBoost; d->id = kBoostShield; }
            else { d->kind = kPickWeapon; d->id = pick == 1 ? kWepDualLaser : kWepDualShot; }
        }
    } else if (clear && draw(14, kills, 100) < kKillDropPct) {   // keyed by the takedown count: the same on both PCs
        if (Pickup* d = freePickup()) {
            *d = Pickup{};
            d->x = e.x;
            d->y = e.y;
            rollLoot(*d, kills, true);
        }
    }
    dropPacket(e.x, e.y);
    if (e.kind == kKindTracer) {   // bonus packets, and the trace he was feeding fades
        dropPacket(e.x + 14 * kU, e.y);
        dropPacket(e.x - 14 * kU, e.y);
        me.trace = me.trace > kTracerRelief ? me.trace - kTracerRelief : 0;
        if (duo) mate.trace = mate.trace > kTracerRelief ? mate.trace - kTracerRelief : 0;
    }
}

void Sim::dropPacket(int64_t x, int64_t y) {
    x = clampW(x);
    y = clampW(y);
    if ((int)packets.size() >= kMaxPackets) {
        for (Packet& p : packets) if (!p.alive) {
            p.alive = true;
            p.x = x;
            p.y = y;
            return;
        }
        return;
    }
    packets.push_back({x, y, true});
}

void Sim::emitShot(int dir, int64_t x, int64_t y, int64_t dmg, int64_t pierce,
                   int64_t speed, int64_t life, int style, int wep) {
    const int a = dir & 255;
    Ping p;
    p.alive = true;
    p.x = x;
    p.y = y;
    p.vx = (int64_t)C256[a] * speed / 1024;
    p.vy = (int64_t)S256[a] * speed / 1024;
    p.dmg = dmg;
    p.life = life;
    p.pierce = pierce;
    p.r = style == kPingLaser ? kLaserR : kPingR;
    p.dir = a;
    p.style = style;
    p.wep = wep;
    if ((int)pings.size() < kMaxPings) pings.push_back(p);
    else {
        for (Ping& slot : pings) if (!slot.alive) { slot = p; return; }
    }
}

void Sim::emitSpread(int dir, int64_t x, int64_t y, int64_t dmg, int64_t pierce,
                     int64_t speed, int64_t life, int style, int wep) {
    emitShot(dir, x, y, dmg, pierce, speed, life, style, wep);
    emitShot((dir - 12) & 255, x, y, dmg, pierce, speed, life, style, wep);
    emitShot((dir + 12) & 255, x, y, dmg, pierce, speed, life, style, wep);
}

void Sim::pulse(int64_t radius, int64_t dmg, const Node& at) {
    if (radius < 0) radius = 0;
    // Shield / big burst. Mesh shot-waves must not replace this.
    burst = {at.x, at.y, radius, 36, 36};
    const int64_t rr = radius * radius;
    for (Enemy& e : enemies) {
        if (!e.alive) continue;
        if (dist2(at.x, at.y, e.x, e.y) <= rr) hurtEnemy(e, dmg);
    }
}

void Sim::meshPulse(int64_t radius, int64_t dmg) {
    if (radius < 0) radius = 0;
    meshWave = {me.x, me.y, radius, 20, 20};
    const int64_t rr = radius * radius;
    for (Enemy& e : enemies) {
        if (!e.alive) continue;
        if (dist2(me.x, me.y, e.x, e.y) <= rr) hurtEnemy(e, dmg);
    }
}

void Sim::fire() {
    if (fireIn > 0) { fireIn--; return; }
    fireIn = firePeriod();
    const int aim = me.aim & 255;
    int wi = me.wep;
    if (wi < 0 || wi >= kWeapons) wi = 0;
    int lv = wepLv[wi];
    if (lv < 1) lv = 1;
    int64_t dmg = kWepDmg[wi] + (lv - 1) + up[kUpRelay];
    int64_t pierce = up[kUpOnion];
    int style = kPingBullet;
    int64_t speed = kPingSpeed;
    int64_t life = kPingLife;
    const bool laser = wepFamily(me.wep) == kWepLaser;
    if (laser) {
        style = kPingLaser;
        speed = kLaserSpeed;
        life = kLaserLife;
        if (pierce < 2) pierce = 2;
    }
    const bool shotgun = wepFamily(me.wep) == kWepShotgun || up[kUpOnion] >= 2;
    const bool dual = wepIsDual(me.wep);
    const int64_t fx = (int64_t)C256[aim] * kMuzzle / 1024;
    const int64_t fy = (int64_t)S256[aim] * kMuzzle / 1024;
    const int64_t screenRight = kHandRight;
    const int64_t rx = clampW(me.x + screenRight + fx);
    const int64_t ry = clampW(me.y + kHandY + fy);
    const int64_t lx = clampW(me.x - kHandLeft + fx);
    const int64_t ly = clampW(me.y + kHandY + fy);
    const int64_t sx = clampW(me.x + screenRight + fx);
    const int64_t sy = clampW(me.y + kHandY + fy);
    if (dual) {
        if (shotgun && !laser) {
            emitSpread(aim, rx, ry, dmg, pierce, speed, life, style, me.wep);
            emitSpread(aim, lx, ly, dmg, pierce, speed, life, style, me.wep);
        } else {
            emitShot(aim, rx, ry, dmg, pierce, speed, life, style, me.wep);
            emitShot(aim, lx, ly, dmg, pierce, speed, life, style, me.wep);
        }
    } else if (shotgun) {
        emitSpread(aim, sx, sy, dmg, pierce, speed, life, style, me.wep);
    } else {
        emitShot(aim, sx, sy, dmg, pierce, speed, life, style, me.wep);
    }
    if (up[kUpMesh] > 0) meshPulse((88 + 18 * up[kUpMesh]) * kU, 2 + up[kUpMesh]);
}

void Sim::fireFrom(Node& n) {
    if (n.out()) return;
    if (n.fireIn > 0) { n.fireIn--; return; }
    n.fireIn = firePeriodOf(n);
    const int aim = n.aim & 255;
    int wi = n.wep;
    if (wi < 0 || wi >= kWeapons) wi = 0;
    int lv = wepLv[wi];
    if (lv < 1) lv = 1;
    int64_t dmg = kWepDmg[wi] + (lv - 1) + up[kUpRelay];
    int64_t pierce = up[kUpOnion];
    int style = kPingBullet;
    int64_t speed = kPingSpeed;
    int64_t life = kPingLife;
    const bool laser = wepFamily(n.wep) == kWepLaser;
    if (laser) {
        style = kPingLaser;
        speed = kLaserSpeed;
        life = kLaserLife;
        if (pierce < 2) pierce = 2;
    }
    const bool shotgun = wepFamily(n.wep) == kWepShotgun || up[kUpOnion] >= 2;
    const bool dual = wepIsDual(n.wep);
    const int64_t fx = (int64_t)C256[aim] * kMuzzle / 1024;
    const int64_t fy = (int64_t)S256[aim] * kMuzzle / 1024;
    const int64_t screenRight = kHandRight;
    const int64_t rx = clampW(n.x + screenRight + fx);
    const int64_t ry = clampW(n.y + kHandY + fy);
    const int64_t lx = clampW(n.x - kHandLeft + fx);
    const int64_t ly = clampW(n.y + kHandY + fy);
    const int64_t sx = clampW(n.x + screenRight + fx);
    const int64_t sy = clampW(n.y + kHandY + fy);
    if (dual) {
        if (shotgun && !laser) {
            emitSpread(aim, rx, ry, dmg, pierce, speed, life, style, n.wep);
            emitSpread(aim, lx, ly, dmg, pierce, speed, life, style, n.wep);
        } else {
            emitShot(aim, rx, ry, dmg, pierce, speed, life, style, n.wep);
            emitShot(aim, lx, ly, dmg, pierce, speed, life, style, n.wep);
        }
    } else if (shotgun) {
        emitSpread(aim, sx, sy, dmg, pierce, speed, life, style, n.wep);
    } else {
        emitShot(aim, sx, sy, dmg, pierce, speed, life, style, n.wep);
    }
    if (up[kUpMesh] > 0) {
        const int64_t radius = (88 + 18 * up[kUpMesh]) * kU;
        const int64_t dmgM = 2 + up[kUpMesh];
        meshWave = {n.x, n.y, radius, 20, 20};
        const int64_t rr = radius * radius;
        for (Enemy& e : enemies) {
            if (!e.alive) continue;
            if (dist2(n.x, n.y, e.x, e.y) <= rr) hurtEnemy(e, dmgM);
        }
    }
}

void Sim::movePings() {
    for (Ping& p : pings) {
        if (!p.alive) continue;
        p.x += p.vx;
        p.y += p.vy;
        p.life--;
        if (p.life <= 0 || p.x < 0 || p.y < 0 || p.x > kWorld || p.y > kWorld) {
            p.alive = false;
            continue;
        }
        const int64_t pr = p.r;
        for (Enemy& e : enemies) {
            if (!e.alive) continue;
            const int64_t hitR = e.r + pr + 2 * kU;
            if (dist2(p.x, p.y, e.x, e.y) <= hitR * hitR) {
                int64_t dmg = p.dmg;
                if (e.kind == kKindRiot) {   // a shot into the shield, which faces the way the unit walks
                    int64_t fx = 0, fy = 0;
                    dirVec(e.dir, fx, fy);
                    if (p.vx * fx + p.vy * fy < 0) {
                        e.blocked++;
                        dmg = dmg * kRiotFrontPct / 100;
                        if (dmg == 0 && (e.blocked & 1)) dmg = 1;   // a light gun still gets every other point through
                        Spark& s = sparks[sparkI];
                        s.x = p.x; s.y = p.y; s.t = t;
                        sparkI = (sparkI + 1) % 8;
                    }
                }
                hurtEnemy(e, dmg);
                if (p.pierce > 0) p.pierce--;
                else { p.alive = false; break; }
            }
        }
    }
}

void Sim::movePackets() {
    const int64_t mag2 = kMagnet * kMagnet;
    const int64_t grab = (kNodeR + 6 * kU) * (kNodeR + 6 * kU);
    for (Packet& p : packets) {
        if (!p.alive) continue;
        int64_t tx = 0, ty = 0;
        chaseToward(tx, ty, p.x, p.y);
        const int64_t d = dist2(p.x, p.y, tx, ty);
        if (d <= grab) continue;
        if (d < mag2) {
            const int dir = dir8(tx - p.x, ty - p.y);
            moveDir(p.x, p.y, dir, 240);
        }
    }
}

void Sim::collect() {
    const int64_t grab = (kNodeR + 8 * kU) * (kNodeR + 8 * kU);
    for (Packet& p : packets) {
        if (!p.alive) continue;
        const bool meNear = !me.out() && dist2(p.x, p.y, me.x, me.y) <= grab;
        const bool mateNear = duo && !mate.out() && dist2(p.x, p.y, mate.x, mate.y) <= grab;
        if (!meNear && !mateNear) continue;
        p.alive = false;
        packetsGot++;
        const Node& who = meNear ? me : mate;
        int wi = who.wep;
        if (wi < 0 || wi >= kWeapons) wi = 0;
        int lv = wepLv[wi];
        if (lv < 1) lv = 1;
        xp += kWepXp[wi] + (lv - 1);
    }
}

void Sim::heal(Node& n, int64_t hp) {
    if (n.out()) return;
    n.hp += hp;
    if (n.hp > n.maxHp) n.hp = n.maxHp;
}

void Sim::applyBoost(int id, Node& who) {
    if (id == kBoostSpeed) {
        speedBoost += 24;
        if (speedBoost > 120) speedBoost = 120;
    } else if (id == kBoostShield) {
        pulse(168 * kU, 8 + up[kUpRelay], who);
        heal(who, 1);
        who.shield = kShieldTicks;
    } else if (id == kBoostDash) {
        if (up[kUpBand] < kUpMax) up[kUpBand]++;
    } else if (id == kBoostTrigger) {
        triggerBoost += 2;
        if (triggerBoost > 10) triggerBoost = 10;
    }
}

void Sim::applyWeapon(int id) { applyWeaponTo(me, id); }

void Sim::applyWeaponTo(Node& n, int id) {
    if (id < 0 || id >= kWeapons) return;
    bumpWepLv(wepLv[id]);
    const int cur = n.wep;
    if (id == cur) return;
    if (wepFamily(id) == wepFamily(cur)) {
        if (wepIsDual(id) && !wepIsDual(cur)) {
            if (wepLv[id] < wepLv[cur]) wepLv[id] = wepLv[cur];
            n.wep = id;
        }
        return;
    }
    n.wep = id;
}

void Sim::collectLoot() {
    const int64_t grab = kLootGrab * kLootGrab;
    for (Pickup& p : pickups) {
        if (!p.alive) continue;
        Node* who = nullptr;
        if (!me.out() && dist2(p.x, p.y, me.x, me.y) <= grab) who = &me;
        else if (duo && !mate.out() && dist2(p.x, p.y, mate.x, mate.y) <= grab) who = &mate;
        if (!who) continue;
        p.alive = false;
        if (p.kind == kPickWeapon) applyWeaponTo(*who, p.id);
        else if (p.kind == kPickHeal) heal(*who, kHealHp);
        else if (p.kind == kPickLife) { if (who->lives < kMaxLives) who->lives++; }
        else if (p.kind == kPickWepUp) {
            int w = who->wep;
            if (w < 0 || w >= kWeapons) w = 0;
            bumpWepLv(wepLv[w]);
        } else {
            applyBoost(p.id, *who);
        }
    }
}

void Sim::contactNode(Node& n) {
    if (n.out() || n.dashLeft > 0 || n.hurt > 0 || n.shield > 0) return;
    for (const Enemy& e : enemies) {
        if (!e.alive) continue;
        const int64_t rr = e.r + 9 * kU;
        if (dist2(n.x, n.y, e.x, e.y) <= rr * rr) {
            if (n.hp > 1) {
                n.hp--;
                n.hurt = kHurtIframes;
            } else if (n.lives > 1) {   // a life lost: back up at full HP, untouchable for 5 s
                n.lives--;
                n.hp = n.maxHp;
                n.hurt = kRespawnTicks;
                n.dashLeft = 0;
            } else {
                n.lives = 0;
                n.hp = 0;
                if (duo) {
                    n.down = true;
                    n.moving = false;
                    n.dir = kDirStill;
                    duoSettle();
                } else {
                    dead = true;
                }
            }
            return;
        }
    }
}

void Sim::contact() {
    // A runner reviving their partner (the partner's bar is filling) can't be hurt meanwhile.
    if (!(duo && mate.down && mate.revive > 0)) contactNode(me);
    if (duo && !dead && !(me.down && me.revive > 0)) contactNode(mate);
}

void Sim::rollOffers() {
    int avail[kUpgrades];
    int n = 0;
    for (int i = 0; i < kUpgrades; i++) if (up[i] < kUpMax && !(i == kUpZk && me.maxHp >= kMaxHp)) avail[n++] = i;
    if (n == 0) { choosing = false; nOffer = 0; return; }
    for (int i = n - 1; i > 0; i--) {
        const int j = (int)drawFixed(13, level * 16 + i, i + 1);
        const int tmp = avail[i];
        avail[i] = avail[j];
        avail[j] = tmp;
    }
    nOffer = n < 3 ? n : 3;
    for (int i = 0; i < nOffer; i++) offer[i] = avail[i];
    choosing = true;
}

void Sim::applyUpgrade(int id) {
    if (id < 0 || id >= kUpgrades) return;
    if (up[id] >= kUpMax) return;
    up[id]++;
    if (id == kUpZk) {   // +1 max HP (and that HP) for every runner, up to kMaxHp
        if (me.maxHp < kMaxHp) { me.maxHp++; me.hp++; }
        if (duo && mate.maxHp < kMaxHp) { mate.maxHp++; if (!mate.down) mate.hp++; }
    }
}

void Sim::maybeLevel() {
    if (choosing) return;
    if (xp < need) return;
    int avail = 0;
    for (int i = 0; i < kUpgrades; i++) if (up[i] < kUpMax) avail++;
    if (avail == 0) {
        if (xp > need) xp = need;
        return;
    }
    xp -= need;
    if (xp < 0) xp = 0;
    level++;
    need = levelNeed(level);
    rollOffers();
}

void Sim::steer(Node& n, int dir, bool dash) {
    if (n.out()) return;
    if (n.dashCd > 0) n.dashCd--;
    if (n.hurt > 0) n.hurt--;
    if (n.shield > 0) n.shield--;
    if (dash && n.dashLeft == 0 && n.dashCd == 0 && dir != kDirStill) {
        n.dashLeft = kDashTicks;
        int64_t cd = kDashCd - up[kUpBand] * 6;
        if (cd < 18) cd = 18;
        n.dashCd = cd;
    }
    int64_t sp = nodeSpeed();
    if (n.dashLeft > 0) {
        sp = sp * kDashMul / 100;
        n.dashLeft--;
    }
    n.dir = dir;
    n.moving = dir != kDirStill;
    const int64_t tracers = tracersNear(n);
    if (n.moving) {
        moveDir(n.x, n.y, dir, sp);
        if (n.trace > 0) {
            n.trace -= tracers > 0 ? 2 : 4;   // a Tracer's ring slows the fade; moving never raises it
            if (n.trace < 0) n.trace = 0;
        }
    } else {
        n.trace += 2 + kTracerTrace * (tracers < 2 ? tracers : 2);
        if (n.trace > kTraceMax) n.trace = kTraceMax;
    }
}

void Sim::moveNode(int dir, bool dash) { steer(me, dir, dash); }

bool Sim::reviveNode(int seat, int64_t hp) {
    if (!duo || dead) return false;
    Node& n = seat == 0 ? me : mate;
    if (!n.down) return false;
    n.down = false;
    n.revive = 0;
    if (n.lives < 1) n.lives = 1;
    n.hp = hp < 1 ? 1 : (hp > n.maxHp ? n.maxHp : hp);
    n.hurt = kHurtIframes * 3;
    n.dashLeft = 0;
    return true;
}

void Sim::tick(int dir, bool dash, int pick, int aim) {
    if (dead) return;
    me.aim = aim & 255;
    if (choosing) {
        if (pick >= 1 && pick <= nOffer) {
            applyUpgrade(offer[pick - 1]);
            choosing = false;
            nOffer = 0;
        }
        t++;
        return;
    }
    if (burst.life > 0) burst.life--;
    if (meshWave.life > 0) meshWave.life--;
    moveNode(dir, dash);
    trailPush();
    spawnWave();
    spawnLoot();
    thinkEnemies();
    trailHit();
    fire();
    movePings();
    movePackets();
    collect();
    collectLoot();
    contact();
    maybeLevel();
    if (!dead) aliveTicks++;
    t++;
}

void Sim::tick2(int d0, bool da0, int p0, int a0, int d1, bool da1, int p1, int a1) {
    if (dead) return;
    me.aim = a0 & 255;
    mate.aim = a1 & 255;
    if (resumeIn > 0) {   // the 3-2-1 after a pick: still frozen, on both screens alike
        resumeIn--;
        t++;
        return;
    }
    const int pick = (p0 >= 1 && p0 <= nOffer) ? p0 : p1;
    if (choosing) {
        if (pick >= 1 && pick <= nOffer) {
            lastPick = offer[pick - 1];
            applyUpgrade(lastPick);
            choosing = false;
            nOffer = 0;
            resumeIn = kResumeTicks;
        }
        t++;
        return;
    }
    if (burst.life > 0) burst.life--;
    if (meshWave.life > 0) meshWave.life--;
    steer(me, d0, da0);
    steer(mate, d1, da1);
    trailPush();
    spawnWave();
    spawnLoot();
    thinkEnemies();
    trailHit();
    fireFrom(me);
    fireFrom(mate);
    movePings();
    movePackets();
    collect();
    collectLoot();
    contact();
    reviveTick(me, mate);
    reviveTick(mate, me);
    maybeLevel();
    if (!dead) aliveTicks++;
    t++;
}

void Sim::reviveTick(Node& n, Node& by) {
    if (!n.down || n.away) { n.revive = 0; return; }
    if (by.out() || by.lives < 2 || dist2(n.x, n.y, by.x, by.y) > kReviveR * kReviveR) { n.revive = 0; return; }
    if (++n.revive < kReviveTicks) return;
    n.revive = 0;
    by.lives--;   // a life handed over
    if (by.hurt < kRespawnTicks) by.hurt = kRespawnTicks;   // both get the grace to break out
    n.down = false;
    n.lives = 1;
    n.hp = n.maxHp;
    n.hurt = kRespawnTicks;
    n.dashLeft = 0;
}

}
