#pragma once
// Privacy Park arena: integer rules for the runner, the patrols, shots, drops and packets.
// Integers only (gamekit WASM verifier). Positions are in 1/16 px. 30 Hz.
// Score is hits plus a bonus per kill. Cops spawn in groups. Start with a pistol.

#include <cstdint>
#include <vector>
#include "game.h"

namespace privacy_park {

constexpr int kTickHz = 30;
constexpr int64_t kU = 16;
constexpr int64_t kWorld = 1800 * kU;
constexpr int64_t kViewW = 960 * kU;
constexpr int64_t kViewH = 640 * kU;

constexpr int kDirStill = 0;
constexpr int kDirN = 1, kDirNE = 2, kDirE = 3, kDirSE = 4;
constexpr int kDirS = 5, kDirSW = 6, kDirW = 7, kDirNW = 8;
constexpr int kDirs = 9;

// Police. The first three are the original waves, unchanged; the last three come on top of them.
constexpr int kKindBeat = 0;         // Beat Cop: walks straight at you in loose groups
constexpr int kKindArmor = 1;        // armoured cop: slow, tough, weaves toward you
constexpr int kKindRiot = 2;         // Riot Shield Unit: slow, heavy, the shield takes most of a frontal hit
constexpr int kKindTracer = 3;       // Tracer: an antenna and a radar ring; near him your Trace climbs
constexpr int kKindInterceptor = 4;  // Interceptor: light and fast, in pairs or trios from opposite edges
constexpr int kKindCaptain = 5;      // SWAT Captain: every 5th wave; calls Beat Cops in; always drops big
constexpr int kKinds = 6;
constexpr int64_t kTracerR = 120 * 16;       // radar ring radius (world units)
constexpr int64_t kTracerTrace = 1;          // inside a ring: standing still adds this per Tracer (two at most);
                                             // moving still lowers Trace, by 2 a tick instead of 4
constexpr int64_t kTracerRelief = 25;        // Trace taken off when a Tracer drops
constexpr int64_t kRiotFrontPct = 40;        // a frontal hit on a riot shield does 40% (rounded down)
constexpr int64_t kCaptainCallTicks = 150;   // the Captain calls a ring of Beat Cops every 5 s

constexpr int kWepPistol = 0;
constexpr int kWepMachine = 1;
constexpr int kWepShotgun = 2;
constexpr int kWepDualGun = 3;
constexpr int kWepDualShot = 4;
constexpr int kWepLaser = 5;
constexpr int kWepDualLaser = 6;
constexpr int kWepDualMachine = 7;
constexpr int kWeapons = 8;
constexpr int64_t kWepDmg[kWeapons] = {2, 1, 3, 2, 3, 4, 3, 1};
constexpr int64_t kWepXp[kWeapons] = {1, 1, 2, 2, 2, 2, 3, 2};
constexpr int kWepLvMax = 5;
constexpr int kAimWays = 256;
constexpr int kPingBullet = 0;
constexpr int kPingLaser = 1;

constexpr int kBoostSpeed = 0;
constexpr int kBoostShield = 1;
constexpr int kBoostDash = 2;
constexpr int kBoostTrigger = 3;
constexpr int kBoosts = 4;

constexpr int kPickWeapon = 0;
constexpr int kPickBoost = 1;
constexpr int kPickWepUp = 2;
constexpr int kPickHeal = 3;   // med kit: +kHealHp, up to max
constexpr int kPickLife = 4;   // +1 life, up to kMaxLives

// Health: start at kStartHp; only the ZK Shield upgrade raises max HP, up to kMaxHp. A shield pickup
// blasts the cops around you, heals 1 and makes you untouchable for kShieldTicks.
constexpr int64_t kStartHp = 3;
constexpr int64_t kMaxHp = 8;
constexpr int64_t kHealHp = 2;
constexpr int64_t kShieldTicks = 60;
// Lives: losing the last HP costs a life; you stand back up at full HP and nothing can hurt you
// for kRespawnTicks (2 s). Out of lives: caught.
constexpr int64_t kStartLives = 3;
constexpr int64_t kMaxLives = 5;
constexpr int64_t kRespawnTicks = 60;
// Co-op revive: a runner out of lives comes back if their partner stands next to them for
// kReviveTicks (2 s) without a break, and gives them one of their own lives (only while they have
// 2 or more). Cops can't hurt the reviver while they revive. Both then get the 2 s grace.
constexpr int64_t kReviveTicks = 60;
constexpr int64_t kReviveR = 60 * kU;

inline bool wepIsDual(int w) {
    return w == kWepDualGun || w == kWepDualShot || w == kWepDualLaser || w == kWepDualMachine;
}
inline int wepFamily(int w) {
    if (w == kWepDualGun) return kWepPistol;
    if (w == kWepDualMachine) return kWepMachine;
    if (w == kWepDualShot) return kWepShotgun;
    if (w == kWepDualLaser) return kWepLaser;
    return w;
}
inline int wepDualId(int w) {
    const int f = wepFamily(w);
    if (f == kWepPistol) return kWepDualGun;
    if (f == kWepMachine) return kWepDualMachine;
    if (f == kWepShotgun) return kWepDualShot;
    if (f == kWepLaser) return kWepDualLaser;
    return w;
}
inline void bumpWepLv(int& lv) {
    if (lv < 1) lv = 1;
    else if (lv < kWepLvMax) lv++;
}

constexpr int kUpRelay = 0;
constexpr int kUpOnion = 1;
constexpr int kUpZk = 2;
constexpr int kUpMesh = 3;
constexpr int kUpBand = 4;
constexpr int kUpgrades = 5;
constexpr int kUpMax = 8;

constexpr int kMaxEnemies = 64;
constexpr int kMaxPings = 72;
constexpr int kMaxPackets = 48;
constexpr int kMaxPickups = 12;
constexpr int kKillDropPct = 12;   // a cop taken down drops loot where it fell, this often
constexpr int kTrail = 96;
constexpr int64_t kKillScore = 8;
// Duo: after an upgrade is picked, play resumes this many ticks later (3-2-1), the same tick for
// both players, so a pick that reaches the partner late still lands inside the pause.
constexpr int64_t kResumeTicks = 90;

constexpr int64_t kNodeR = 16 * kU;
constexpr int64_t kBaseSpeed = 140;
constexpr int64_t kDashTicks = 8;
constexpr int64_t kDashCd = 48;
constexpr int64_t kDashMul = 280;
constexpr int64_t kHurtIframes = 22;
constexpr int64_t kPingSpeed = 340;
constexpr int64_t kPingLife = 40;
constexpr int64_t kLaserSpeed = 560;
constexpr int64_t kLaserLife = 26;
constexpr int64_t kPingR = 6 * kU;
constexpr int64_t kLaserR = 5 * kU;
constexpr int64_t kMuzzle = 54 * kU;
constexpr int64_t kHandRight = 16 * kU;
constexpr int64_t kHandLeft = 12 * kU;
constexpr int64_t kHandY = -33 * kU;
constexpr int64_t kMagnet = 90 * kU;
constexpr int64_t kTraceMax = 80;
constexpr int64_t kLootR = 18 * kU;
constexpr int64_t kLootGrab = 36 * kU;

// Park duo map: two exact spawns, west and east of centre. Map id 0.
constexpr int kMapPark = 0;
constexpr int64_t kSpawn0X = kWorld / 2 - 30 * kU;   // duo: side by side, a small gap (radius 16)
constexpr int64_t kSpawn0Y = kWorld / 2;
constexpr int64_t kSpawn1X = kWorld / 2 + 30 * kU;
constexpr int64_t kSpawn1Y = kWorld / 2;

inline int64_t levelNeed(int64_t lv) {
    if (lv < 1) lv = 1;
    return 10 + lv * 6;
}

struct Node {
    int64_t x = kWorld / 2, y = kWorld / 2;
    int dir = kDirStill;
    int aim = 0;
    int wep = kWepPistol;
    int64_t hp = kStartHp, maxHp = kStartHp;
    int64_t shield = 0;   // ticks of shield left (untouchable, the dome shows)
    int64_t lives = kStartLives;
    int64_t revive = 0;   // co-op, while down: ticks the partner has stood by
    int64_t dashLeft = 0, dashCd = 0, hurt = 0;
    int64_t trace = 0;
    int64_t fireIn = 6;
    bool moving = false;
    bool down = false;   // duo only: caught; the partner plays on, the run ends when both are
    bool away = false;   // duo only: not joined yet: stands at the spawn, out of play
    bool out() const { return down || away; }
};

struct Enemy {
    int64_t x = 0, y = 0, hp = 0, maxHp = 0, r = 0;
    int kind = 0;
    int64_t slow = 0, wait = 0;
    int dir = kDirStill;
    bool alive = false;
    int64_t call = 0;      // Captain: ticks to his next call for backup
    int64_t blocked = 0;   // Riot: frontal hits taken on the shield
};

// A ricochet off a riot shield, for the view only (not part of the rules or the snapshot).
struct Spark {
    int64_t x = 0, y = 0, t = -100;
};

struct Ping {
    int64_t x = 0, y = 0, vx = 0, vy = 0;
    int64_t dmg = 0, life = 0, pierce = 0, r = kPingR;
    int dir = kDirE;
    int style = kPingBullet;
    int wep = 0;
    bool alive = false;
};

struct Packet {
    int64_t x = 0, y = 0;
    bool alive = false;
};

struct Pickup {
    int64_t x = 0, y = 0;
    int kind = 0;
    int id = 0;
    bool alive = false;
};

struct TrailPt {
    int64_t x = 0, y = 0;
};

struct Burst {
    int64_t x = 0, y = 0, r = 0, life = 0, max = 0;
};

struct Sim {
    gk::Rng* rng = nullptr;
    Node me;
    Node mate;
    bool duo = false;
    std::vector<Enemy> enemies;
    Spark sparks[8];   // the view's ricochets; not hashed or sent
    int sparkI = 0;
    std::vector<Ping> pings;
    std::vector<Packet> packets;
    std::vector<Pickup> pickups;
    TrailPt trail[kTrail];
    int trailN = 0, trailI = 0;
    Burst burst;
    Burst meshWave;
    int64_t up[kUpgrades] = {};
    int64_t speedBoost = 0;
    int64_t triggerBoost = 0;
    int offer[3] = {0, 1, 2};
    int nOffer = 0;
    bool choosing = false;
    int64_t resumeIn = 0;   // duo: ticks left of the 3-2-1 after a pick (frozen meanwhile)
    int lastPick = -1;      // duo: the upgrade just picked, shown during the 3-2-1
    // Duo: every random choice is a hash of this key, the tick and what is being decided, never a
    // shared draw sequence, so a partner's move that has not arrived yet cannot shift later spawns.
    uint64_t duoKey = 0;
    int64_t t = 0;
    int64_t aliveTicks = 0;
    int64_t packetsGot = 0;
    int64_t hits = 0;
    int64_t kills = 0;
    int64_t xp = 0, need = 4, level = 1;
    int64_t wave = 0, spawnIn = 24;
    int64_t lootIn = 18;
    int64_t fireIn = 6;
    int wepLv[kWeapons] = {};
    bool dead = false;

    void reset(gk::Rng* r);
    void beginDuo(int mapId);
    void tick(int dir, bool dash, int pick, int aim);
    void tick2(int d0, bool da0, int p0, int a0, int d1, bool da1, int p1, int a1);
    int64_t score() const { return hits + kills * kKillScore; }
    void applyWeapon(int id);
    void spawnLoot();
    void rollLoot(Pickup& p, int64_t idx, bool fromCop);
    Pickup* freePickup();
    // Duo: stand a downed player back up (seat 0 = me, 1 = mate) with `hp` and a moment of
    // i-frames. Deterministic, so a revive is just one more thing both peers simulate; the
    // trigger for it (an input, a pickup, standing next to the body) is up to the game.
    bool reviveNode(int seat, int64_t hp);
    void reviveTick(Node& n, Node& by);
    // Duo: the run is over when nobody is left in play and someone was caught.
    void duoSettle() { if (duo) dead = me.out() && mate.out() && (me.down || mate.down); }

    void rollOffers();   // public for the rule tests

    static void dirVec(int d, int64_t& dx, int64_t& dy);   // a direction as a unit step

private:
    void moveNode(int dir, bool dash);
    void steer(Node& n, int dir, bool dash);
    void fireFrom(Node& n);
    void contactNode(Node& n);
    void applyWeaponTo(Node& n, int id);
    void chaseToward(int64_t& tx, int64_t& ty, int64_t x, int64_t y) const;
    void trailPush();
    void trailHit();
    void spawnWave();
    void spawnGroup(int n, int g);
    void spawnInterceptors();
    void spawnTracers();
    void spawnCaptain();
    void captainCalls(int64_t tx, int64_t ty);
    void dropPacket(int64_t x, int64_t y);
    int64_t tracersNear(const Node& n) const;
    void spawnEnemyAt(int kind, int64_t x, int64_t y);
    void thinkEnemies();
    void fire();
    void emitShot(int dir, int64_t x, int64_t y, int64_t dmg, int64_t pierce, int64_t speed, int64_t life, int style, int wep);
    void emitSpread(int dir, int64_t x, int64_t y, int64_t dmg, int64_t pierce, int64_t speed, int64_t life, int style, int wep);
    void pulse(int64_t radius, int64_t dmg, const Node& at);
    void heal(Node& n, int64_t hp);
    void meshPulse(int64_t radius, int64_t dmg);
    void movePings();
    void movePackets();
    void contact();
    void hurtEnemy(Enemy& e, int64_t dmg);
    void killEnemy(Enemy& e);
    void collect();
    void collectLoot();
    void applyBoost(int id, Node& who);
    void maybeLevel();
    void applyUpgrade(int id);
    int nearest(int64_t x, int64_t y) const;
    // A number in [0, n): solo, the next draw of rng (as always); duo, a hash of (duoKey, t, what, idx).
    int64_t draw(int what, int64_t idx, int64_t n);
    // Like draw, but not tied to the tick: the same (what, idx) always gives the same number.
    // Level-up cards use it with the level, so a rollback that moves the level-up by a tick
    // can't swap the cards on screen.
    int64_t drawFixed(int what, int64_t idx, int64_t n);
    int64_t drawAt(uint64_t when, int what, int64_t idx, int64_t n);
    int64_t speedOf(const Enemy& e) const;
    int64_t nodeSpeed() const;
    int64_t firePeriod() const;
    int64_t firePeriodOf(const Node& n) const;
};

int dir8(int64_t dx, int64_t dy);
int dir256(int64_t dx, int64_t dy);
void moveDir(int64_t& x, int64_t& y, int dir, int64_t speed);
int64_t dist2(int64_t ax, int64_t ay, int64_t bx, int64_t by);
int64_t clampW(int64_t v);

}
