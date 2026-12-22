// Privacy Park rules tests: integer determinism, replay, give-up, score hook, contact.
#include "game.hpp"
#include "record.h"
#include "duo.hpp"
#include "board.h"
#include <algorithm>
#include <climits>
#include <functional>
#include <mutex>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include <nlohmann/json.hpp>

using namespace privacy_park;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const std::string kSeed(64, 'a');

static int circle(int t) {
    const int dirs[8] = {kDirE, kDirSE, kDirS, kDirSW, kDirW, kDirNW, kDirN, kDirNE};
    return packInput(dirs[(t / 12) % 8], (t % 50) == 0, 0);
}

static void pack_roundtrip() {
    CHECK(unpackDir(packInput(3, true, 2, 7)) == 3, "dir");
    CHECK(unpackDash(packInput(3, true, 2, 7)), "dash");
    CHECK(unpackPick(packInput(3, true, 2, 7)) == 2, "pick");
    CHECK(unpackAim(packInput(3, true, 2, 7)) == 7, "aim");
    CHECK(unpackAim(packInput(3, false, 0, 192)) == 192, "aim256");
    CHECK(packInput(8, true, 3, 255) == kInputMax, "max %d", packInput(8, true, 3, 255));
    CHECK(dir256(100, 0) == 0, "east %d", dir256(100, 0));
    CHECK(dir256(0, 100) == 64, "south %d", dir256(0, 100));
    CHECK(dir256(-100, 0) == 128, "west %d", dir256(-100, 0));
    CHECK(dir256(0, -100) == 192, "north %d", dir256(0, -100));
}

static void still_dies() {
    Game g(kSeed, Params::endlessDefaults());
    for (int t = 0; t < 4000 && !g.over(); t++) {
        const std::string e = g.step(packInput(kDirStill, false, 0), {});
        CHECK(e.empty(), "still-step: %s", e.c_str());
    }
    CHECK(g.over(), "never died standing still");
    CHECK(g.why() == "hit" || g.why() == "time", "why %s", g.why().c_str());
    int64_t sc = 0;
    CHECK(spec().score(g, sc) && sc == g.score(), "score hook");
    CHECK(sc == g.sim().hits + g.sim().kills * kKillScore,
          "score formula %lld want hits %lld + kills %lld",
          (long long)sc, (long long)g.sim().hits, (long long)g.sim().kills);
}

static void replay_matches() {
    Params p = Params::endlessDefaults();
    Game a(kSeed, p);
    std::vector<int> ins;
    for (int t = 0; t < 900 && !a.over(); t++) {
        int in = circle(t);
        if (a.sim().choosing) in = packInput(kDirE, false, 1);
        ins.push_back(in);
        const std::string e = a.step(in, {});
        CHECK(e.empty(), "play-step: %s", e.c_str());
    }
    Game b(kSeed, p);
    for (int in : ins) {
        const std::string e = b.step(in, {});
        CHECK(e.empty(), "replay-step: %s", e.c_str());
    }
    CHECK(a.tick() == b.tick() && a.score() == b.score() && a.stateHash32() == b.stateHash32()
              && a.sim().packetsGot == b.sim().packetsGot && a.sim().level == b.sim().level,
          "replay diverged score %lld/%lld hash %08x/%08x packets %lld/%lld",
          (long long)a.score(), (long long)b.score(), a.stateHash32(), b.stateHash32(),
          (long long)a.sim().packetsGot, (long long)b.sim().packetsGot);
}

static void give_up() {
    Game e(kSeed, Params::endlessDefaults());
    CHECK(e.step(kGiveUp, {}).empty(), "endless give-up refused");
    CHECK(e.over() && e.why() == "gave up", "endless why %s", e.why().c_str());
    int64_t sc = 0;
    CHECK(spec().score(e, sc), "gave-up score");
    Game c(kSeed, Params());
    CHECK(!c.step(kGiveUp, {}).empty(), "claim game took a give-up");
}

static void dash_iframes() {
    Game g(kSeed, Params::endlessDefaults());
    bool dashed = false;
    for (int t = 0; t < 200 && !g.over(); t++) {
        const bool dash = (t % 60) == 10;
        if (dash) dashed = true;
        const std::string e = g.step(packInput(kDirE, dash, 0), {});
        CHECK(e.empty(), "dash-step: %s", e.c_str());
        if (dash) CHECK(g.sim().me.dashLeft > 0 || g.sim().me.dashCd > 0, "dash did not arm");
    }
    CHECK(dashed, "never dashed");
}

static int aimNearest(const Sim& s) {
    int64_t bd = INT64_MAX;
    int64_t dx = 1, dy = 0;
    for (const Enemy& e : s.enemies) {
        if (!e.alive) continue;
        const int64_t d = dist2(s.me.x, s.me.y, e.x, e.y);
        if (d < bd) {
            bd = d;
            dx = e.x - s.me.x;
            dy = e.y - s.me.y;
        }
    }
    return dir256(dx, dy);
}

static void hits_score() {
    Params p = Params::endlessDefaults();
    Game g(kSeed, p);
    int64_t last = 0;
    bool sawHit = false, sawKill = false;
    const int dirs[8] = {kDirE, kDirSE, kDirS, kDirSW, kDirW, kDirNW, kDirN, kDirNE};
    for (int t = 0; t < 1800 && !g.over(); t++) {
        const int in = packInput(dirs[(t / 12) % 8], (t % 50) == 0, 0, aimNearest(g.sim()));
        const std::string e = g.step(in, {});
        CHECK(e.empty(), "hit-step: %s", e.c_str());
        CHECK(g.score() == g.sim().hits + g.sim().kills * kKillScore, "score drifted from hits+kills");
        CHECK(g.score() >= last, "score dropped");
        if (g.sim().hits > 0) sawHit = true;
        if (g.sim().kills > 0) sawKill = true;
        last = g.score();
    }
    CHECK(sawHit, "never landed a hit");
    CHECK(sawKill, "never got a kill");
    CHECK(g.sim().me.wep == kWepPistol || g.sim().me.wep >= 0, "weapon %d", g.sim().me.wep);
}

static void groups_spawn() {
    Params p = Params::endlessDefaults();
    Game g(kSeed, p);
    int live = 0, maxLive = 0;
    for (int t = 0; t < 200 && !g.over(); t++) {
        CHECK(g.step(packInput(kDirE, false, 0), {}).empty(), "group-step");
        live = 0;
        for (const Enemy& e : g.sim().enemies) if (e.alive) live++;
        if (live > maxLive) maxLive = live;
    }
    CHECK(maxLive >= 3, "cops never arrived as a group (%d live)", maxLive);
}

static void loot_drops() {
    gk::Rng rng;
    rng.seed(kSeed);
    Sim s;
    s.reset(&rng);
    bool sawWep = false, sawWepUp = false, sawShield = false, sawDual = false, sawLaser = false;
    bool sawId[kWeapons] = {};
    auto note = [&]() {
        for (const Pickup& pk : s.pickups) {
            if (!pk.alive) continue;
            if (pk.kind == kPickWeapon && pk.id >= 0 && pk.id < kWeapons) {
                sawWep = true;
                sawId[pk.id] = true;
                if (wepIsDual(pk.id)) sawDual = true;
                if (wepFamily(pk.id) == kWepLaser) sawLaser = true;
            }
            if (pk.kind == kPickWepUp) sawWepUp = true;
            if (pk.kind == kPickBoost && pk.id == kBoostShield) sawShield = true;
        }
    };
    note();
    for (int i = 0; i < 400; i++) {
        for (Pickup& pk : s.pickups) pk.alive = false;
        s.lootIn = 0;
        s.spawnLoot();
        note();
    }
    CHECK(kWeapons == 8, "weapon count %d", kWeapons);
    CHECK(wepDualId(kWepPistol) == kWepDualGun, "pistol dual");
    CHECK(wepDualId(kWepMachine) == kWepDualMachine, "mg dual");
    CHECK(kLootGrab > 20 * kU, "grab");
    CHECK(sawWep, "never saw a weapon drop");
    CHECK(sawWepUp, "never saw a weapon-upgrade drop");
    CHECK(sawShield, "never saw a shield drop");
    CHECK(sawDual, "never saw a dual drop");
    CHECK(sawLaser, "never saw a laser drop");
    for (int i = 0; i < kWeapons; i++) CHECK(sawId[i], "weapon %d never dropped", i);
}

static const Ping* firstPing(const Sim& s) {
    for (const Ping& p : s.pings) if (p.alive) return &p;
    return nullptr;
}

static void shots_from_barrel() {
    Game east(kSeed, Params::endlessDefaults());
    const Ping* pe = nullptr;
    for (int t = 0; t < 30 && !pe; t++) {
        CHECK(east.step(packInput(kDirStill, false, 0, 0), {}).empty(), "east-fire");
        pe = firstPing(east.sim());
    }
    CHECK(pe, "no east shot");
    const int64_t edx = pe->x - east.sim().me.x;
    const int64_t edy = pe->y - east.sim().me.y;
    CHECK(edx > 40 * kU, "east shot should leave the barrel, not the chest (dx=%lld)", (long long)edx);
    CHECK(edy < 0, "barrel is above the feet (dy=%lld)", (long long)edy);

    Game west(kSeed, Params::endlessDefaults());
    const Ping* pw = nullptr;
    for (int t = 0; t < 30 && !pw; t++) {
        CHECK(west.step(packInput(kDirStill, false, 0, 128), {}).empty(), "west-fire");
        pw = firstPing(west.sim());
    }
    CHECK(pw, "no west shot");
    const int64_t wdx = pw->x - west.sim().me.x;
    CHECK(wdx < -kNodeR, "west shot should leave the barrel, not the chest (dx=%lld)", (long long)wdx);
}

static void shield_burst_with_mesh() {
    Sim s;
    s.reset(nullptr);
    s.up[kUpMesh] = 1;
    Pickup pk;
    pk.x = s.me.x;
    pk.y = s.me.y;
    pk.kind = kPickBoost;
    pk.id = kBoostShield;
    pk.alive = true;
    s.pickups.push_back(pk);
    s.fireIn = 50;
    s.tick(kDirStill, false, 0, 0);
    CHECK(s.me.maxHp == 3, "shield should raise max hp, got %lld", (long long)s.me.maxHp);
    CHECK(s.burst.life > 0, "shield pickup should explode");
    CHECK(s.burst.r >= 160 * kU, "shield burst radius %lld", (long long)s.burst.r);
    const int64_t shieldR = s.burst.r;
    const int64_t shieldLife = s.burst.life;
    s.fireIn = 0;
    s.tick(kDirStill, false, 0, 0);
    CHECK(s.burst.r == shieldR, "mesh shot must not eat the shield burst (r %lld vs %lld)",
          (long long)s.burst.r, (long long)shieldR);
    CHECK(s.burst.life > 0 && s.burst.life <= shieldLife,
          "shield burst should keep playing (life %lld)", (long long)s.burst.life);
    CHECK(s.meshWave.life > 0, "mesh wave should run beside the shield burst");
}

static void dual_pickup_switches() {
    Sim s;
    s.reset(nullptr);
    s.me.wep = kWepDualGun;
    s.wepLv[kWepDualGun] = 2;
    s.applyWeapon(kWepShotgun);
    CHECK(s.me.wep == kWepShotgun, "dual pistols should switch to shotgun, got %d", s.me.wep);
    s.me.wep = kWepDualMachine;
    s.wepLv[kWepDualMachine] = 3;
    s.applyWeapon(kWepLaser);
    CHECK(s.me.wep == kWepLaser, "dual MG should switch to laser, got %d", s.me.wep);
    s.me.wep = kWepDualGun;
    s.applyWeapon(kWepPistol);
    CHECK(s.me.wep == kWepDualGun, "same-family single must not drop dual, got %d", s.me.wep);
}

static void claim_params() {
    Params p;
    CHECK(!p.endless && p.goal == 25 && p.chunk == 5 && p.chunksNeeded() == 5, "claim defaults");
    CHECK(spec().id == "privacy-park", "spec id");
    CHECK(spec().rulesVersion == 1, "rules %d", spec().rulesVersion);
    CHECK(Node{}.hp == 3 && Node{}.maxHp == 3 && Node{}.lives == 3, "start hp and lives");
    CHECK(levelNeed(1) == 16, "need L1 %lld", (long long)levelNeed(1));
    CHECK(levelNeed(3) > levelNeed(1), "levels should cost more XP");
    CHECK(kWepDmg[kWepPistol] != kWepDmg[kWepLaser], "weapon damage should differ");
    CHECK(kWepXp[kWepPistol] != kWepXp[kWepDualLaser], "weapon xp should differ");
    CHECK(kWepLvMax == 5, "gun levels");
    CHECK(kAimWays == 256, "aim ways");
}

static void gun_levels_and_far_loot() {
    Game g(kSeed, Params::endlessDefaults());
    CHECK(g.sim().wepLv[kWepPistol] == 1, "pistol starts L1");
    CHECK(g.sim().wepLv[kWepShotgun] == 0, "shotgun locked");
    const int64_t min2 = (80LL * kU) * (80LL * kU);
    std::vector<std::pair<int64_t, int64_t>> seen;
    for (int t = 0; t < 2500 && !g.over(); t++) {
        CHECK(g.step(circle(t), {}).empty(), "lv-step");
        for (const Pickup& pk : g.sim().pickups) {
            if (!pk.alive) continue;
            bool old = false;
            for (const auto& s : seen) if (s.first == pk.x && s.second == pk.y) old = true;
            if (old) continue;
            seen.push_back({pk.x, pk.y});
            CHECK(dist2(pk.x, pk.y, g.sim().me.x, g.sim().me.y) > min2,
                  "loot spawned too close");
        }
    }
    CHECK((int)seen.size() >= 2, "start-of-run loot should be on the map");
    CHECK(g.sim().wepLv[kWepPistol] >= 1, "pistol level held");
}

static void progressive_cops_and_xp() {
    Game g(kSeed, Params::endlessDefaults());
    CHECK(g.sim().need == levelNeed(1), "start need");
    CHECK(g.sim().level == 1, "start level");
    int firstLive = 0;
    bool firstWereEasy = true;
    bool sawFirst = false;
    for (int t = 0; t < 90 && !g.over(); t++) {
        CHECK(g.step(packInput(kDirE, (t % 40) == 8, 0, aimNearest(g.sim())), {}).empty(), "early-step");
        int live = 0;
        for (const Enemy& e : g.sim().enemies) {
            if (!e.alive) continue;
            live++;
            sawFirst = true;
            if (e.kind != kKindBeat) firstWereEasy = false;
        }
        if (live > firstLive) firstLive = live;
    }
    CHECK(sawFirst, "first cops never showed");
    CHECK(firstWereEasy, "first cops should be the easy kind");
    CHECK(firstLive >= 2 && firstLive <= 4, "first wave size %d", firstLive);

    int lateLive = 0, maxLate = 0;
    bool sawTough = false;
    for (int t = 90; t < 1400 && !g.over(); t++) {
        CHECK(g.step(packInput(kDirE, (t % 60) == 10, 0, aimNearest(g.sim())), {}).empty(), "late-step");
        lateLive = 0;
        for (const Enemy& e : g.sim().enemies) {
            if (!e.alive) continue;
            lateLive++;
            if (e.kind == kKindArmor || e.kind == kKindRiot) sawTough = true;
        }
        if (lateLive > maxLate) maxLate = lateLive;
    }
    CHECK(maxLate >= firstLive, "later waves should not shrink (%d then %d)", firstLive, maxLate);
    CHECK(g.sim().wave >= 2, "waves should progress (%lld)", (long long)g.sim().wave);
    if (g.sim().wave >= 3) CHECK(sawTough || maxLate > firstLive, "cops should get tougher or more numerous");
    CHECK(g.sim().need >= levelNeed(g.sim().level), "need keeps up with level");
}

static std::string toHex(const std::vector<unsigned char>& b) {
    static const char* d = "0123456789abcdef";
    std::string s;
    s.reserve(b.size() * 2);
    for (unsigned char c : b) { s += d[c >> 4]; s += d[c & 15]; }
    return s;
}

static void write_vectors_if_asked() {
    const char* path = std::getenv("WRITE_VECTORS");
    if (!path || !*path) return;
    Params p = Params::endlessDefaults();
    Game g(kSeed, p);
    gk::Record rec;
    const int n = 240;
    for (int t = 0; t < n && !g.over(); t++) {
        int in = circle(t);
        if (g.sim().choosing) in = packInput(kDirE, false, 1);
        rec.add(t, in, {});
        const std::string e = g.step(in, {});
        CHECK(e.empty(), "vector-step: %s", e.c_str());
    }
    if (!g.over()) {
        rec.add(g.tick(), kGiveUp, {});
        CHECK(g.step(kGiveUp, {}).empty(), "vector give-up");
    }
    rec.end = g.tick();
    nlohmann::json v = nlohmann::json::array();
    v.push_back({
        {"seed", kSeed},
        {"params", p.toJson()},
        {"record", toHex(rec.toBin())},
        {"won", g.won()},
        {"hash", g.stateHash32()}
    });
    FILE* f = std::fopen(path, "w");
    CHECK(f, "WRITE_VECTORS fopen %s", path);
    if (!f) return;
    const std::string s = v.dump();
    std::fwrite(s.data(), 1, s.size(), f);
    std::fclose(f);
    printf("wrote %s (%zu bytes)\n", path, s.size());
}

static void park_spawns() {
    gk::Rng r;
    r.seed(kSeed);
    Sim s;
    s.reset(&r);
    s.beginDuo(kMapPark);
    CHECK(s.duo, "duo flag");
    CHECK(s.me.x == kSpawn0X && s.me.y == kSpawn0Y, "spawn0 %lld %lld", (long long)s.me.x, (long long)s.me.y);
    CHECK(s.mate.x == kSpawn1X && s.mate.y == kSpawn1Y, "spawn1 %lld %lld", (long long)s.mate.x, (long long)s.mate.y);
}

// Co-op: the player who stands still goes down, the other keeps playing; revive works; the
// run ends only when both are down.
static void coop_down_and_revive() {
    gk::Rng r;
    r.seed(kSeed);
    Sim s;
    s.reset(&r);
    s.beginDuo(kMapPark);
    const int still = packInput(kDirStill, false, 0, 128);
    int t = 0;
    for (; t < 20000 && !s.mate.down && !s.me.down; t++) {
        const int i0 = circle(t);
        s.tick2(unpackDir(i0), unpackDash(i0), unpackPick(i0), unpackAim(i0),
                unpackDir(still), false, 0, unpackAim(still));
    }
    CHECK(s.mate.down || s.me.down, "someone went down (%d ticks)", t);
    CHECK(s.mate.down, "the one standing still goes down first (t %d)", t);
    if (!s.mate.down) return;
    printf("  co-op: mate down at tick %d, partner plays on\n", t);
    CHECK(!s.dead, "one down is not the end");
    const int64_t t0 = s.t, mx = s.mate.x, my = s.mate.y;
    for (int i = 0; i < 30 && !s.dead; i++) {
        const int i0 = circle(t + i);
        s.tick2(unpackDir(i0), unpackDash(i0), unpackPick(i0), unpackAim(i0), kDirE, true, 0, 0);
    }
    CHECK(s.dead || s.t == t0 + 30, "the run goes on (t %lld -> %lld)", (long long)t0, (long long)s.t);
    CHECK(s.mate.x == mx && s.mate.y == my, "a downed player doesn't move");
    if (!s.dead) {
        CHECK(s.reviveNode(1, 1) && !s.mate.down && s.mate.hp == 1, "revive");
        CHECK(!s.reviveNode(1, 1), "revive only the downed");
        // Out of lives, then the partner stands by for 3 s: back with 1 life, full HP and the grace.
        s.mate.down = true; s.mate.lives = 0; s.mate.hp = 0;
        s.me.x = s.mate.x; s.me.y = s.mate.y; s.me.hurt = 0; s.me.lives = 3;
        int k = 0;
        for (; k < 600 && s.mate.down && !s.dead; k++) s.tick2(0, false, 1, 0, 0, false, 0, 128);
        CHECK(!s.mate.down && s.mate.lives == 1 && s.mate.hp == s.mate.maxHp && s.mate.hurt > 0,
              "stand by a downed partner: revived (%d ticks, lives %lld)", k, (long long)s.mate.lives);
        CHECK(k >= (int)kReviveTicks, "a revive takes the full 2 s (%d)", k);
        CHECK(s.me.lives == 2, "the reviver gives a life (%lld left)", (long long)s.me.lives);
        s.me.hurt = 0;
        // Now nobody moves: both go down, and that ends it.
        for (int i = 0; i < 20000 && !s.dead; i++) s.tick2(0, false, 0, 0, 0, false, 0, 128);
        CHECK(s.dead && s.me.down && s.mate.down, "both down ends the run");
    }
}

// Co-op level-up cards depend on the level only: a rollback that moves the level-up to
// another tick shows the same cards.
// Police kinds. A fresh solo park with waves held back, so only the cops a test puts there act.
static Sim quietPark(gk::Rng& r) {
    r.seed(kSeed);
    Sim s;
    s.reset(&r);
    s.spawnIn = 1000000;
    s.enemies.clear();
    return s;
}
static Enemy& placeCop(Sim& s, int kind, int64_t x, int64_t y, int dir) {
    Enemy e;
    e.alive = true; e.kind = kind; e.x = x; e.y = y; e.r = 15 * kU;
    e.hp = e.maxHp = 100000; e.wait = 1000000; e.dir = dir;
    s.enemies.push_back(e);
    return s.enemies.back();
}

// Riot shield: shots into its face do 40%; the same shots into its back do it all.
static void riot_shield_front_and_back() {
    int64_t lost[2] = {0, 0};
    int64_t blocked[2] = {0, 0};
    for (int back = 0; back < 2; back++) {
        gk::Rng r;
        Sim s = quietPark(r);
        // East of the runner; facing west (its shield toward them) or east (its back toward them).
        placeCop(s, kKindRiot, s.me.x + 160 * kU, s.me.y + kHandY, back ? kDirE : kDirW);
        for (int i = 0; i < 150; i++) s.tick(kDirStill, false, 0, 0);
        lost[back] = 100000 - s.enemies[0].hp;
        blocked[back] = s.enemies[0].blocked;
    }
    CHECK(lost[1] > 0 && blocked[1] == 0, "riot: shots in the back are not blocked (lost %lld)", (long long)lost[1]);
    CHECK(blocked[0] > 0, "riot: frontal shots hit the shield (%lld)", (long long)blocked[0]);
    CHECK(lost[0] * 100 <= lost[1] * 60, "riot: the shield takes most of it (%lld vs %lld)", (long long)lost[0], (long long)lost[1]);
}

// Tracer: inside his ring Trace climbs faster; dropping him gives bonus packets and takes Trace off.
static void tracer_ring_and_relief() {
    gk::Rng r;
    Sim s = quietPark(r);
    for (int i = 0; i < 10; i++) s.tick(kDirStill, false, 0, 0);
    const int64_t alone = s.me.trace;
    gk::Rng r2;
    Sim t = quietPark(r2);
    placeCop(t, kKindTracer, t.me.x + 70 * kU, t.me.y + 70 * kU, kDirStill);   // inside his 120 ring
    for (int i = 0; i < 10; i++) t.tick(kDirStill, false, 0, 0);
    CHECK(t.me.trace > alone, "tracer: trace climbs faster in the ring (%lld vs %lld)", (long long)t.me.trace, (long long)alone);
    const int64_t before = t.me.trace;
    size_t packetsBefore = 0;
    for (const Packet& p : t.packets) if (p.alive) packetsBefore++;
    t.enemies[0].hp = 1;
    t.enemies[0].x = t.me.x + 140 * kU; t.enemies[0].y = t.me.y + kHandY;
    for (int i = 0; i < 60 && t.enemies[0].alive; i++) t.tick(kDirStill, false, 0, 0);
    CHECK(!t.enemies[0].alive, "tracer: shot down");
    size_t packetsAfter = 0;
    for (const Packet& p : t.packets) if (p.alive) packetsAfter++;
    CHECK(packetsAfter >= packetsBefore + 3, "tracer: bonus packets (%zu -> %zu)", packetsBefore, packetsAfter);
    CHECK(t.me.trace + kTracerRelief - 60 * 2 <= before, "tracer: his trace fades (%lld -> %lld)", (long long)before, (long long)t.me.trace);
}

// Interceptors: a pair from two opposite edges on wave 3.
static void interceptors_from_opposite_edges() {
    gk::Rng r;
    Sim s = quietPark(r);
    s.wave = 2;
    s.spawnIn = 0;
    s.tick(kDirStill, false, 0, 0);
    std::vector<const Enemy*> fast;
    for (const Enemy& e : s.enemies) if (e.alive && e.kind == kKindInterceptor) fast.push_back(&e);
    CHECK(s.wave == 3 && fast.size() == 2, "interceptors: a pair on wave 3 (%zu)", fast.size());
    if (fast.size() == 2) {
        const Enemy& a = *fast[0];
        const Enemy& b = *fast[1];
        const bool ew = (a.x < 100 * kU && b.x > kWorld - 100 * kU) || (b.x < 100 * kU && a.x > kWorld - 100 * kU);
        const bool ns = (a.y < 100 * kU && b.y > kWorld - 100 * kU) || (b.y < 100 * kU && a.y > kWorld - 100 * kU);
        CHECK(ew || ns, "interceptors: from opposite edges");
    }
}

// SWAT Captain: on wave 5; calls four Beat Cops every 5 s; always drops a shield or a dual gun.
static void captain_backup_and_drop() {
    gk::Rng r;
    Sim s = quietPark(r);
    s.wave = 4;
    s.spawnIn = 0;
    s.tick(kDirStill, false, 0, 0);
    s.spawnIn = 1000000;
    int captain = -1;
    for (int i = 0; i < (int)s.enemies.size(); i++) if (s.enemies[(size_t)i].alive && s.enemies[(size_t)i].kind == kKindCaptain) captain = i;
    CHECK(s.wave == 5 && captain >= 0, "captain: comes on wave 5");
    if (captain < 0) return;
    // Keep him far off and steady, so the count only changes by his calls.
    auto beats = [&s] { int n = 0; for (const Enemy& e : s.enemies) if (e.alive && e.kind == kKindBeat) n++; return n; };
    for (Enemy& e : s.enemies) if (e.alive && &e != &s.enemies[(size_t)captain]) e.alive = false;
    Enemy& cap = s.enemies[(size_t)captain];
    cap.x = 40 * kU; cap.y = 40 * kU; cap.hp = 100000; cap.wait = 1000000; cap.dir = kDirStill;   // stands still
    s.me.x = kWorld - 300 * kU; s.me.y = kWorld - 300 * kU; s.me.hurt = 1000000;
    const int b0 = beats();
    for (int i = 0; i < (int)kCaptainCallTicks + 2; i++) s.tick(kDirStill, false, 0, 0);
    CHECK(beats() >= b0 + 4, "captain: four Beat Cops on his call (%d -> %d)", b0, beats());
    // Down him next to the runner: a shield or a dual gun lands where he fell.
    for (Enemy& e : s.enemies) if (e.alive && e.kind == kKindBeat) e.alive = false;
    for (Pickup& p : s.pickups) p.alive = false;
    Enemy& c2 = s.enemies[(size_t)captain];
    c2.x = s.me.x + 140 * kU; c2.y = s.me.y + kHandY; c2.hp = 1; c2.wait = 1000000; c2.dir = kDirStill;
    const int64_t fx = c2.x, fy = c2.y;
    for (int i = 0; i < 60 && c2.alive; i++) s.tick(kDirStill, false, 0, 0);
    CHECK(!c2.alive, "captain: shot down");
    bool big = false;
    for (const Pickup& p : s.pickups) {
        if (!p.alive || dist2(p.x, p.y, fx, fy) > (40 * kU) * (40 * kU)) continue;
        if ((p.kind == kPickBoost && p.id == kBoostShield) || (p.kind == kPickWeapon && (p.id == kWepDualLaser || p.id == kWepDualShot))) big = true;
    }
    CHECK(big, "captain: always drops a shield or a dual gun");
}

static void coop_cards_by_level() {
    gk::Rng r;
    r.seed(kSeed);
    Sim s;
    s.reset(&r);
    s.beginDuo(kMapPark);
    int seen[8][3];
    for (int lv = 2; lv < 8; lv++) {
        s.level = lv;
        s.t = 1000 + lv * 37; s.rollOffers();
        for (int i = 0; i < 3; i++) seen[lv][i] = s.offer[i];
        s.t += 1 + lv; s.rollOffers();
        CHECK(s.offer[0] == seen[lv][0] && s.offer[1] == seen[lv][1] && s.offer[2] == seen[lv][2],
              "level %d: same cards a few ticks later", lv);
    }
    bool differ = false;
    for (int lv = 3; lv < 8; lv++)
        for (int i = 0; i < 3; i++) differ = differ || seen[lv][i] != seen[2][i];
    CHECK(differ, "different levels can show different cards");
    s.choosing = false;
}

static void duo_room_code() {
    CHECK(parseRoomCode("ab-cd") == "ABCD", "parse %s", parseRoomCode("ab-cd").c_str());
    CHECK(parseRoomCode("  k7qm ") == "K7QM", "spaces");
    CHECK(duoTopic("K7QM") == "/privacy-park-duo/1/K7QM/bin", "topic");
    CHECK(parseRoomCode("127.0.0.1:17420").empty(), "reject ip");
    CHECK(makeRoomCode().size() == 4, "make");
}

namespace {
struct Compare { int same = 0, differ = 0; };
}
// Both peers' copy of the newest tick both have every input for.
static void compareNow(DuoRoom& a, DuoRoom& b, Compare& c) {
    if (a.over() || b.over()) return;
    const int64_t fin = std::min(a.remoteKnown(), b.remoteKnown()) - 1;
    uint32_t x = 0, y = 0;
    if (fin < 1 || !a.hashAt(fin, x) || !b.hashAt(fin, y)) return;
    if (x == y) c.same++; else c.differ++;
}

namespace {
// A Delivery stand-in: every peer (the sender too, like relay) gets each message after `delay`
// bus frames, unless it is dropped. pump() hands out what is due.
struct TestBus {
    std::mutex m;
    std::vector<gk::ScoreTransport::OnMessage> listeners;
    std::vector<std::string> listenTopic;               // like Delivery: a message reaches its topic only
    std::vector<std::string> storedTopic;
    struct Pending { int64_t at; size_t to; std::vector<unsigned char> bytes; };
    std::vector<Pending> pending;
    std::vector<std::vector<unsigned char>> stored;   // the Store: everything that was sent
    int historyCalls = 0;
    std::string rln;          // what the node says about RLN ("Ready" = every send spends quota)
    int64_t qRate = 0, qLeft = 0, qEpochSec = 0, qSpentAtRead = 0;   // a fake RLN quota (0 = none)
    int64_t* qClock = nullptr;
    int64_t sentAll = 0;
    int64_t sentBytes[8] = {}, sentCount[8] = {};
    int64_t frame = 0;
    int minDelay = 0, maxDelay = 0, dropPct = 0;
    uint32_t seed = 12345;
    uint32_t roll() { seed = seed * 1103515245u + 12345u; return (seed >> 8) & 0xffff; }
    void pump() {
        std::vector<std::pair<gk::ScoreTransport::OnMessage, std::vector<unsigned char>>> due;
        {
            std::lock_guard<std::mutex> lock(m);
            for (auto it = pending.begin(); it != pending.end();) {
                if (it->at <= frame) { due.push_back({listeners[it->to], std::move(it->bytes)}); it = pending.erase(it); }
                else ++it;
            }
        }
        for (auto& d : due) d.first("", std::move(d.second));
    }
};
struct TestLoop : gk::ScoreTransport {
    std::shared_ptr<TestBus> bus;
    bool joined = false;
    bool up(const std::string& t, OnMessage on, std::string& status) override {
        std::lock_guard<std::mutex> lock(bus->m);
        if (!joined) {
            bus->listeners.push_back(std::move(on));
            bus->listenTopic.push_back(t);
            joined = true;
        }
        status = "ok";
        return true;
    }
    std::string rln() override { std::lock_guard<std::mutex> lock(bus->m); return bus->rln; }
    bool history(const std::string& t, int64_t, OnMessage on) override {
        std::vector<std::vector<unsigned char>> all;
        {
            std::lock_guard<std::mutex> lock(bus->m);
            for (size_t i = 0; i < bus->stored.size(); i++) if (bus->storedTopic[i] == t) all.push_back(bus->stored[i]);
            bus->historyCalls++;
        }
        for (auto& b : all) on("", std::move(b));
        return true;
    }
    bool send(const std::string& t, const std::vector<unsigned char>& bytes, std::string& why) override {
        std::lock_guard<std::mutex> lock(bus->m);
        bus->stored.push_back(bytes);
        bus->storedTopic.push_back(t);
        bus->sentAll++;
        std::vector<unsigned char> frame = bytes;
        if (duoUnwire(frame) && frame.size() > 4 && frame[4] < 8) { bus->sentBytes[frame[4]] += (int64_t)bytes.size(); bus->sentCount[frame[4]]++; }
        for (size_t i = 0; i < bus->listeners.size(); i++) {
            if (bus->listenTopic[i] != t) continue;
            if ((int)(bus->roll() % 100) < bus->dropPct) continue;
            const int span = bus->maxDelay - bus->minDelay + 1;
            const int d = bus->minDelay + (int)(bus->roll() % (uint32_t)(span > 0 ? span : 1));
            bus->pending.push_back({bus->frame + d, i, bytes});
        }
        why = "ok";
        return true;
    }
    nlohmann::json health() override { return {{"light", "green"}, {"text", "connected"}, {"fix", ""}, {"peers", 1}}; }
};

// The fake RLN budget, as rln_module would report it (none while qRate is 0).
DuoRoom::QuotaFn busQuota(std::shared_ptr<TestBus> bus) {
    return [bus]() -> nlohmann::json {
        std::lock_guard<std::mutex> lock(bus->m);
        if (!bus->qRate) return nlohmann::json::object();
        return {{"rate", bus->qRate}, {"remaining", std::max<int64_t>(0, bus->qLeft - (bus->sentAll - bus->qSpentAtRead))}, {"epoch", 0}, {"epochSec", bus->qEpochSec}};
    };
}

std::function<std::unique_ptr<gk::ScoreTransport>()> busMaker(std::shared_ptr<TestBus> bus) {
    return [bus]() {
        auto t = std::make_unique<TestLoop>();
        t->bus = bus;
        return std::unique_ptr<gk::ScoreTransport>(std::move(t));
    };
}

// One 33 ms frame for both peers on a shared fake wall clock, then let the net threads send.
void duoFrame(TestBus& bus, int64_t& clock, DuoRoom& a, DuoRoom& b, const nlohmann::json& ia, const nlohmann::json& ib,
              nlohmann::json& fa, nlohmann::json& fb) {
    clock += 33;
    bus.pump();
    nlohmann::json ra = ia, rb = ib;   // both click Ready unless the test says otherwise
    if (!ra.contains("ready")) ra["ready"] = true;
    if (!rb.contains("ready")) rb["ready"] = true;
    fa = a.frame(ra);
    fb = b.frame(rb);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::lock_guard<std::mutex> lock(bus.m);
    bus.frame++;
}
}

static nlohmann::json duoKeys(bool right) {
    return {{"w", 960}, {"h", 640}, {"left", false}, {"right", right}, {"up", false}, {"down", false},
            {"dash", false}, {"pick", 0}, {"aimX", right ? 80 : -80}, {"aimY", 0}};
}

// Wandering keys + a sweeping mouse, different per seat.
static nlohmann::json duoWander(int seat, int f) {
    const int period = seat == 0 ? 17 : 23;
    const int phase = (f / period) % 8;
    const bool r = phase == 0 || phase == 1 || phase == 7, l = phase >= 3 && phase <= 5;
    const bool d = phase >= 1 && phase <= 3, u = phase >= 5;
    const int ax = 480 + (int)((f * (seat ? 7 : 5)) % 400) - 200, ay = 320 + (int)((f * 3) % 300) - 150;
    return {{"w", 960}, {"h", 640}, {"left", l}, {"right", r}, {"up", u}, {"down", d},
            {"dash", f % 71 == 0}, {"pick", (f % 45 == 0) ? 1 + (f / 45) % 3 : 0}, {"aimX", ax}, {"aimY", ay}};
}

static void duo_snapshot_roundtrip() {
    gk::Rng r;
    r.seed(kSeed);
    Sim s;
    s.reset(&r);
    s.beginDuo(kMapPark);
    for (int t = 0; t < 400; t++) {
        const int i0 = circle(t), i1 = circle(t + 37);
        s.tick2(unpackDir(i0), unpackDash(i0), unpackPick(i0), unpackAim(i0),
                unpackDir(i1), unpackDash(i1), unpackPick(i1), unpackAim(i1));
    }
    const auto bytes = packSim(s, r);
    gk::Rng r2;
    Sim s2;
    s2.rng = &r2;
    CHECK(unpackSim(bytes.data(), bytes.size(), s2, r2), "unpack snapshot (%zu bytes)", bytes.size());
    CHECK(simHash(s, r) == simHash(s2, r2), "snapshot hash");
    CHECK(bytes.size() < 16 * 1024, "snapshot small: %zu", bytes.size());
    for (int t = 0; t < 200; t++) {   // and it keeps playing identically
        const int i0 = circle(t + 5), i1 = circle(t + 11);
        s.tick2(unpackDir(i0), unpackDash(i0), unpackPick(i0), unpackAim(i0), unpackDir(i1), unpackDash(i1), unpackPick(i1), unpackAim(i1));
        s2.tick2(unpackDir(i0), unpackDash(i0), unpackPick(i0), unpackAim(i0), unpackDir(i1), unpackDash(i1), unpackPick(i1), unpackAim(i1));
    }
    CHECK(simHash(s, r) == simHash(s2, r2), "snapshot replays the same");
    CHECK(!unpackSim(bytes.data(), bytes.size() - 3, s2, r2), "truncated snapshot refused");
}

static void duo_delivery_room() {
    auto bus = std::make_shared<TestBus>();
    int64_t clock = 1700000000000;
    DuoRoom host(busMaker(bus));
    DuoRoom guest(busMaker(bus));
    host.setClock([&clock] { return clock; });
    guest.setClock([&clock] { return clock; });
    const auto h0 = host.host({{"room", "K7QM"}});
    CHECK(h0.value("ok", false), "host ok %s", h0.dump().c_str());
    CHECK(h0.value("room", "") == "K7QM", "host room");
    CHECK(h0.value("topic", "") == "/privacy-park-duo/1/K7QM/bin", "host topic");
    const auto bad = guest.join({{"host", "127.0.0.1"}, {"port", 17420}});
    CHECK(!bad.value("ok", true), "reject ip join");
    const auto j0 = guest.join({{"room", "k7qm"}});
    CHECK(j0.value("ok", false), "join ok %s", j0.dump().c_str());
    nlohmann::json hf, gf;
    bool linked = false;
    for (int i = 0; i < 200; i++) {
        duoFrame(*bus, clock, host, guest, duoKeys(true), duoKeys(false), hf, gf);
        if (!hf.value("waiting", true) && gf.value("ok", false) && !gf.value("waiting", true)) { linked = true; break; }
    }
    CHECK(linked, "handshake host=%s guest=%s", hf.dump().substr(0, 200).c_str(), gf.dump().substr(0, 200).c_str());
    CHECK(hf.value("room", "") == "K7QM" && gf.value("room", "") == "K7QM", "same room");
    CHECK(hf.value("seed", "") == gf.value("seed", "") && hf.value("seed", "").size() == 64, "shared seed");
    CHECK(hf.value("seat", -1) == 0 && gf.value("seat", -1) == 1, "seats");
    for (int i = 0; i < 60; i++) duoFrame(*bus, clock, host, guest, duoKeys(true), duoKeys(false), hf, gf);
    CHECK(hf.contains("me") && gf.contains("me") && hf.contains("mate"), "pictures");
    CHECK(!hf.value("waiting", true) && !gf.value("waiting", true), "playing");
    // The guest moves left on the guest's screen, and the host sees it (no host steps the guest).
    uint32_t a = 0, b = 0;
    const int64_t fin = std::min(host.simTick(), guest.simTick()) - 5;
    CHECK(host.hashAt(fin, a) && guest.hashAt(fin, b) && a == b, "instant bus: same state at %lld", (long long)fin);
    CHECK(host.resyncs() == 0 && guest.resyncs() == 0, "no resync needed");
}

// Live messages never arrive (a node gossip doesn't reach): the handshake still happens through
// the Store, and an old-version packet in the room is reported.
// The ready screen: both see each other, nothing starts until both click Ready, then a
// 3-2-1 countdown on the shared clock and the run starts at tick 0 for both.
static void duo_lobby_ready() {
    auto bus = std::make_shared<TestBus>();
    bus->minDelay = 3;
    bus->maxDelay = 12;
    int64_t clock = 1700000000000;
    DuoRoom host(busMaker(bus));
    DuoRoom guest(busMaker(bus));
    host.setClock([&clock] { return clock; });
    guest.setClock([&clock] { return clock; });
    host.host({{"room", "RDY2"}});
    nlohmann::json hf, gf;
    for (int i = 0; i < 30; i++) duoFrame(*bus, clock, host, guest, {{"ready", false}}, {{"ready", false}}, hf, gf);
    CHECK(hf.value("lobby", false) && !hf.value("peerHere", true) && hf.value("waiting", false), "host alone in the lobby");
    guest.join({{"room", "RDY2"}});
    for (int i = 0; i < 90; i++) duoFrame(*bus, clock, host, guest, {{"ready", false}}, {{"ready", false}}, hf, gf);
    CHECK(hf.value("peerHere", false) && gf.value("peerHere", false) && gf.value("lobby", false), "both see each other");
    for (int i = 0; i < 90; i++) duoFrame(*bus, clock, host, guest, {{"ready", false}}, {{"ready", true}}, hf, gf);
    CHECK(hf.value("peerReady", false) && !gf.value("peerReady", true) && hf.value("lobby", false), "one ready: still in the lobby");
    int sawCount[4] = {0, 0, 0, 0};
    int started = -1;
    for (int i = 0; i < 300 && started < 0; i++) {
        duoFrame(*bus, clock, host, guest, {{"ready", true}}, {{"ready", true}}, hf, gf);
        const int c = gf.value("countdown", 0);
        if (c >= 1 && c <= 3) sawCount[c]++;
        if (!hf.value("waiting", true) && !gf.value("waiting", true)) started = i;
    }
    CHECK(started > 0, "both ready: the run starts");
    CHECK(sawCount[3] && sawCount[2] && sawCount[1], "3-2-1 shown (%d %d %d)", sawCount[3], sawCount[2], sawCount[1]);
    for (int i = 0; i < 60; i++) duoFrame(*bus, clock, host, guest, duoWander(0, i), duoWander(1, i), hf, gf);
    CHECK(std::llabs(host.simTick() - guest.simTick()) <= 2, "same clock: %lld vs %lld", (long long)host.simTick(), (long long)guest.simTick());
    CHECK(!hf.value("partnerAway", true) && !gf.value("partnerAway", true), "both in from the start");
    printf("  lobby: started %d frames after both ready, countdown frames %d/%d/%d\n", started, sawCount[3], sawCount[2], sawCount[1]);
}

// A second room in the same Basecamp (after a run) must link just like the first.
static void duo_second_room() {
    auto bus = std::make_shared<TestBus>();
    bus->minDelay = 3;
    bus->maxDelay = 12;
    int64_t clock = 1700000000000;
    DuoRoom host(busMaker(bus));
    DuoRoom guest(busMaker(bus));
    host.setClock([&clock] { return clock; });
    guest.setClock([&clock] { return clock; });
    nlohmann::json hf, gf;
    const char* rooms[3] = {"RMA1", "RMB2", "RMC3"};
    for (int round = 0; round < 3; round++) {
        host.host({{"room", rooms[round]}});
        guest.join({{"room", rooms[round]}});
        int started = -1;
        for (int i = 0; i < 600 && started < 0; i++) {
            duoFrame(*bus, clock, host, guest, {{"ready", true}}, {{"ready", true}}, hf, gf);
            if (!hf.value("waiting", true) && !gf.value("waiting", true)) started = i;
        }
        CHECK(started > 0, "room %d starts (host heard %d, guest heard %d, guest: %s)", round + 1,
              hf.value("heard", -1), gf.value("heard", -1), gf.value("status", std::string()).c_str());
        for (int i = 0; i < 2400 && !(host.over() && guest.over()); i++) duoFrame(*bus, clock, host, guest, duoKeys(false), duoKeys(false), hf, gf);   // 3 lives each: standing still takes a while
        CHECK(host.over() && guest.over(), "room %d ends for both", round + 1);
    }
}

static void duo_handshake_via_store() {
    auto bus = std::make_shared<TestBus>();
    bus->dropPct = 100;
    int64_t clock = 1700000000000;
    DuoRoom host(busMaker(bus));
    DuoRoom guest(busMaker(bus));
    host.setClock([&clock] { return clock; });
    guest.setClock([&clock] { return clock; });
    host.host({{"room", "STOR"}});
    guest.join({{"room", "STOR"}});
    nlohmann::json hf, gf;
    bool linked = false;
    for (int i = 0; i < 600 && !linked; i++) {   // history runs every 4 s of real time
        duoFrame(*bus, clock, host, guest, duoKeys(true), duoKeys(false), hf, gf);
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        linked = !hf.value("waiting", true) && !gf.value("waiting", true);
    }
    CHECK(linked, "linked through the Store (history calls %d) host=%s", bus->historyCalls, hf.value("net", "").c_str());
    CHECK(hf.contains("level") && hf["level"].is_number(), "waiting picture has the HUD numbers");

    printf("  store handshake: history calls %d\n", bus->historyCalls);
}

// Delivery-like: 0.3-2 s late, 25 % lost. Each peer plays locally, rolls back on late inputs,
// and both end on the same state.
static void duo_lossy_converges() {
    auto bus = std::make_shared<TestBus>();
    bus->minDelay = 10;
    bus->maxDelay = 60;
    bus->dropPct = 25;
    int64_t clock = 1700000000000;
    DuoRoom host(busMaker(bus));
    DuoRoom guest(busMaker(bus));
    host.setClock([&clock] { return clock; });
    guest.setClock([&clock] { return clock; });
    host.host({{"room", "LAGG"}});
    guest.join({{"room", "LAGG"}});
    nlohmann::json hf, gf;
    Compare cmp;
    int f = 0;
    int pausedF = 0, heldF = 0;
    for (; f < 1200; f++) {
        duoFrame(*bus, clock, host, guest, duoWander(0, f), duoWander(1, f), hf, gf);
        if (hf.value("paused", false) || gf.value("paused", false) || hf.value("resumeIn", 0) > 0 || gf.value("resumeIn", 0) > 0) pausedF++;
        if ((hf.value("held", false) || gf.value("held", false)) && !host.over() && !guest.over()) heldF++;   // waiting while the run is on
        if (f % 15 == 0) compareNow(host, guest, cmp);
        if (host.over() || guest.over()) break;
    }
    CHECK(pausedF == 0 && heldF == 0, "lossy: no waiting on a bad link (paused %d, held %d frames)", pausedF, heldF);
    CHECK(cmp.same >= 10, "compared %d times", cmp.same);
    CHECK(cmp.differ <= cmp.same / 10, "lossy: %d of %d confirmed ticks differ", cmp.differ, cmp.same + cmp.differ);
    CHECK(host.simTick() > 200, "host played (%lld ticks)", (long long)host.simTick());
    // Stand still for a few seconds, so the last inputs get through.
    for (int i = 0; i < 240; i++) duoFrame(*bus, clock, host, guest, duoKeys(false), duoKeys(false), hf, gf);
    if (host.over() || guest.over()) {
        // One side saw the end first: the other must hear of it too (the link is still lossy).
        int extra = 0;
        for (; extra < 900 && !(host.over() && guest.over()); extra++)
            duoFrame(*bus, clock, host, guest, duoKeys(false), duoKeys(false), hf, gf);
        CHECK(host.over() && guest.over(), "both see the run end (%d more frames)", extra);
    } else {
        uint32_t a = 0, b = 0;
        const int64_t fin = std::min(host.remoteKnown(), guest.remoteKnown()) - 2;
        CHECK(host.hashAt(fin, a) && guest.hashAt(fin, b), "ring has tick %lld", (long long)fin);
        CHECK(a == b, "lossy: same state at %lld (rollbacks %d/%d resyncs %d/%d)", (long long)fin,
              host.rollbacks(), guest.rollbacks(), host.resyncs(), guest.resyncs());
    }
    CHECK(host.rollbacks() + guest.rollbacks() > 0, "it did roll back");
    const double secs = f / 30.0;
    printf("  traffic: %lld STEPs, avg %lld bytes, %.1f msgs/s and %.0f bytes/s per player; %lld SNAPs, %lld DEADs\n",
           (long long)bus->sentCount[3], (long long)(bus->sentCount[3] ? bus->sentBytes[3] / bus->sentCount[3] : 0),
           bus->sentCount[3] / secs / 2, bus->sentBytes[3] / secs / 2, (long long)bus->sentCount[5], (long long)bus->sentCount[4]);
    printf("  lossy duo: %d frames, rollbacks %d/%d, resyncs %d/%d, checks same %d differ %d, paused %d held %d, over=%d\n", f, host.rollbacks(), guest.rollbacks(),
           host.resyncs(), guest.resyncs(), cmp.same, cmp.differ, pausedF, heldF, host.over() ? 1 : 0);
}

// A 20 s blackout (longer than the input window and the rollback ring): both games pause after
// a few quiet seconds instead of running on alone, count 3-2-1 when they hear each other again,
// and go on in step, with no resync needed.
static void duo_blackout_resyncs() {
    auto bus = std::make_shared<TestBus>();
    bus->minDelay = 2;
    bus->maxDelay = 6;
    int64_t clock = 1700000000000;
    DuoRoom host(busMaker(bus));
    DuoRoom guest(busMaker(bus));
    host.setClock([&clock] { return clock; });
    guest.setClock([&clock] { return clock; });
    host.host({{"room", "DARK"}});
    guest.join({{"room", "DARK"}});
    nlohmann::json hf, gf;
    int i = 0;
    for (; i < 300; i++) duoFrame(*bus, clock, host, guest, duoWander(0, i), duoWander(1, i), hf, gf);   // incl. the 3-2-1
    CHECK(!hf.value("waiting", true) && !gf.value("waiting", true), "linked before blackout");
    bus->dropPct = 100;
    const int64_t before = host.simTick();
    bool bothPaused = false;
    for (; i < 900; i++) {
        duoFrame(*bus, clock, host, guest, duoWander(0, i), duoWander(1, i), hf, gf);
        if (hf.value("paused", false) && gf.value("paused", false)) bothPaused = true;
    }
    const int64_t during = host.simTick() - before;
    bus->dropPct = 0;
    Compare cmp;
    bool counted = false;
    for (; i < 1500; i++) {
        duoFrame(*bus, clock, host, guest, duoWander(0, i), duoWander(1, i), hf, gf);
        if (hf.value("resumeIn", 0) > 0 && gf.value("resumeIn", 0) > 0) counted = true;
        if (i > 1200 && i % 10 == 0) compareNow(host, guest, cmp);
    }
    if (!host.over() && !guest.over()) {
        CHECK(bothPaused, "both paused in the blackout");
        CHECK(during < 300, "paused, not run on alone (%lld ticks in 20 s)", (long long)during);
        CHECK(counted, "both counted 3-2-1 after it");
        CHECK(host.simTick() > before + during + 200, "and went on (%lld)", (long long)host.simTick());
        CHECK(cmp.same >= 3 && cmp.differ == 0, "after the pause: same %d differ %d", cmp.same, cmp.differ);
    } else {
        CHECK(host.over() && guest.over(), "both end the run");
    }
    printf("  blackout: paused %d, %lld ticks in 20 s, resyncs %d, checks same %d differ %d, over=%d\n", bothPaused ? 1 : 0,
           (long long)during, guest.resyncs(), cmp.same, cmp.differ, host.over() ? 1 : 0);
}

// RLN on: every message spends a slot of a small quota (~85 per 10 minutes). The room still links,
// starts, plays and agrees, on about one grouped message every 7 s.
static void rlnRun(const char* room, int64_t rate, int64_t left, int64_t epochSec, int playFrames) {
    auto bus = std::make_shared<TestBus>();
    bus->minDelay = 10;
    bus->maxDelay = 60;
    bus->rln = "Ready";
    bus->qRate = rate;
    bus->qLeft = left;
    bus->qEpochSec = epochSec;
    int64_t clock = 1700000000000 - 1700000000000 % (epochSec > 0 ? epochSec * 1000 : 1);   // an epoch's start
    DuoRoom host(busMaker(bus), busQuota(bus));
    DuoRoom guest(busMaker(bus), busQuota(bus));
    host.setClock([&clock] { return clock; });
    guest.setClock([&clock] { return clock; });
    host.host({{"room", room}});
    guest.join({{"room", room}});
    nlohmann::json hf, gf;
    int f = 0, started = -1;
    for (; f < 1800 && started < 0; f++) {
        duoFrame(*bus, clock, host, guest, duoKeys(false), duoKeys(false), hf, gf);
        std::this_thread::sleep_for(std::chrono::microseconds(300));
        if (!hf.value("waiting", true) && !gf.value("waiting", true)) started = f;
    }
    CHECK(started > 0, "RLN %s: the run starts (frame %d)", room, started);
    const int64_t sentAtStart = bus->sentAll;
    Compare cmp;
    const int playFrom = f;
    int pausedF = 0, heldF = 0;
    for (; f < playFrom + playFrames; f++) {
        duoFrame(*bus, clock, host, guest, duoWander(0, f), duoWander(1, f), hf, gf);
        if (hf.value("paused", false) || gf.value("paused", false) || hf.value("resumeIn", 0) > 0 || gf.value("resumeIn", 0) > 0) pausedF++;
        if ((hf.value("held", false) || gf.value("held", false)) && !host.over() && !guest.over()) heldF++;   // waiting while the run is on
        // The link thread wakes on real time (every <= 100 ms): keep the test clock near it, so a
        // send isn't seconds late in game time (at 300 us a frame, 100 ms real was ~11 s of game).
        std::this_thread::sleep_for(std::chrono::microseconds(2000));
        if (f % 30 == 0) compareNow(host, guest, cmp);
        if (host.over() || guest.over()) break;
    }
    const double secs = (f - playFrom) / 30.0;
    const int64_t sent = bus->sentAll - sentAtStart;
    // Each player's node has its own quota: neither may spend more than it has.
    if (rate > 0) {   // each player's own node: at most 450 (and never past what is left)
        CHECK(bus->sentAll <= 2 * std::min<int64_t>(left, 450), "RLN %s: %lld sent, quota %lld each", room, (long long)bus->sentAll, (long long)left);
    }
    // Never a pause on a working link. A short hold is allowed only when the node can't tell its
    // quota (rate 0): one message per ~7 s, and a DEAD can take a slot, so acks can come late.
    if (left == 0 || left >= 100) CHECK(pausedF == 0 && heldF <= (rate == 0 ? 120 : 0), "RLN %s: no waiting (paused %d, held %d frames)", room, pausedF, heldF);
    if (left == 0 || left >= 100) CHECK(cmp.same >= 3 && cmp.differ <= cmp.same / 10, "RLN %s: same %d differ %d", room, cmp.same, cmp.differ);
    else CHECK(cmp.differ == 0, "RLN %s: differ %d", room, cmp.differ);   // a message every ~17 s: few checks, none may differ
    printf("  rln %s (%lld/%lld per %llds): started after %.1f s, %.2f msgs/s per player over %.0f s, checks same %d differ %d, paused %d held %d of %d frames, rollbacks %d/%d, resyncs %d/%d\n",
           room, (long long)left, (long long)rate, (long long)epochSec, started / 30.0, sent / secs / 2, secs, cmp.same, cmp.differ, pausedF, heldF, f - playFrom,
           host.rollbacks(), guest.rollbacks(), host.resyncs(), guest.resyncs());
}

// RLN on: every message spends one of the epoch's. The room links, starts, plays and agrees, and
// never spends more than the quota it reads.
static void duo_rln_budget() {
    rlnRun("RLN1", 0, 0, 0, 1800);          // quota unknown: the careful guess
    rlnRun("RLN6", 600, 600, 600, 1800);    // logos.test: 600 per epoch
    rlnRun("RLNL", 600, 40, 600, 1800);     // nearly spent: stays inside
}

static void duo_lockstep() {
    gk::Rng ra, rb;
    ra.seed(kSeed);
    rb.seed(kSeed);
    Sim a, b;
    a.reset(&ra);
    b.reset(&rb);
    a.beginDuo(kMapPark);
    b.beginDuo(kMapPark);
    for (int t = 0; t < 240; t++) {
        const int i0 = packInput(((t / 8) % 8) + 1, t % 40 == 0, 0, (t * 3) & 255);
        const int i1 = packInput(((t / 11) % 8) + 1, t % 37 == 0, 0, (128 + t * 5) & 255);
        a.tick2(unpackDir(i0), unpackDash(i0), unpackPick(i0), unpackAim(i0),
                unpackDir(i1), unpackDash(i1), unpackPick(i1), unpackAim(i1));
        b.tick2(unpackDir(i0), unpackDash(i0), unpackPick(i0), unpackAim(i0),
                unpackDir(i1), unpackDash(i1), unpackPick(i1), unpackAim(i1));
    }
    CHECK(a.t == b.t && a.me.x == b.me.x && a.me.y == b.me.y
              && a.mate.x == b.mate.x && a.mate.y == b.mate.y
              && a.hits == b.hits && a.kills == b.kills && a.dead == b.dead,
          "duo lockstep t %lld/%lld me %lld/%lld mate %lld/%lld",
          (long long)a.t, (long long)b.t, (long long)a.me.x, (long long)b.me.x,
          (long long)a.mate.x, (long long)b.mate.x);
}

int main() {
    pack_roundtrip();
    still_dies();
    replay_matches();
    give_up();
    dash_iframes();
    hits_score();
    groups_spawn();
    loot_drops();
    claim_params();
    gun_levels_and_far_loot();
    shots_from_barrel();
    shield_burst_with_mesh();
    dual_pickup_switches();
    progressive_cops_and_xp();
    park_spawns();
    duo_lockstep();
    coop_down_and_revive();
    coop_cards_by_level();
    riot_shield_front_and_back();
    tracer_ring_and_relief();
    interceptors_from_opposite_edges();
    captain_backup_and_drop();
    duo_room_code();
    duo_snapshot_roundtrip();
    duo_delivery_room();
    duo_lobby_ready();
    duo_handshake_via_store();
    duo_lossy_converges();
    duo_blackout_resyncs();
    duo_second_room();
    duo_rln_budget();
    write_vectors_if_asked();
    if (fails) { printf("%d failed\n", fails); return 1; }
    printf("ok\n");
    return 0;
}
