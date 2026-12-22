#include "duo.hpp"
#include "game.hpp"
#include "view.hpp"
#include "record.h"
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <chrono>
#include <cctype>

using nlohmann::json;

namespace privacy_park {

namespace {

// Wire: "PP1P", kind u8, seat u8 (0 = host, 1..3; 255 = not seated yet), session u32, payload.
// No handshake: the host plays at once, the other seats wait "away" at their spawns. A guest
// takes the clock from the host's STEP, the seed from the session id, and the game from a SNAP.
// Numbers little-endian; "v" = unsigned LEB128 varint. Built for up to 4 seats; the rules hold 2.
constexpr char kMagic[4] = {'P', 'P', '1', 'P'};
constexpr int kHeader = 10;
constexpr uint8_t kStep = 3;    // everyone: time u32, flags u8 (1 down, 2 over, 4 hash, 8 host, 16 paused), [host: startWall i64],
                                //   [paused: u8 0 = waiting for you, n = 3-2-1 with n x 100 ms left],
                                //   gap u8: my next STEP comes within this (x 100 ms) at my send budget,
                                //   joined v = time - the tick this seat stepped in, [final back v, hash u32],
                                //   acks: per other seat in seat order, v = time - (their last tick I have, +1),
                                //   n u8, n x (tick v: back from time, then gap from the previous; input u16)
constexpr uint8_t kDead = 4;    // everyone: tick u32 — "I went down" (co-op: the others play on)
constexpr uint8_t kSnap = 5;    // host -> room: tick u32, packSim bytes
constexpr uint8_t kResync = 6;  // guest -> host: please send a SNAP (also how a guest joins)
constexpr uint8_t kBye = 7;     // "I left"
constexpr uint8_t kLobby = 8;   // before the run: wall ms i64 (stale ones from the Store are ignored),
                                //   flags u8 (1 ready, 2 sees the other player), host: startWall i64 (0 = not yet)
constexpr int kCountdownMs = 4000;   // both ready -> the run starts this much later (3-2-1 on screen)
constexpr int kLobbyEveryMs = 2000;
constexpr int kLobbyEveryRlnMs = 6000;   // RLN quota: the lobby answers changes at once anyway
constexpr int kHostQuietMs = 20000;   // a guest gives up on a silent host (RLN: the host speaks every 6 s)
constexpr int kSendGapMs = 120;        // at most ~8 sends a second, whatever the room does
// Send budget (token bucket). With RLN every message spends one of the membership's messages for
// the epoch. The network thread reads what is left every few seconds and spreads it over the rest
// of the epoch (keeping a few back), so we never run dry and Delivery never refuses one. Until the
// quota is known, a careful guess. Without RLN, 5 a second. The outbox keeps only the newest of
// each kind, so a send always carries everything new; the local simulation covers the gaps.
constexpr double kRlnPerSec = 85.0 / 600.0;   // the careful guess (quota unknown)
constexpr double kRlnBurst = 4;
constexpr int64_t kRlnReserve = 6;            // kept back each epoch: a BYE, a lobby answer
constexpr int64_t kRlnGameMax = 450;          // the most the game spends per epoch (of 600): never all of it
constexpr double kRlnMaxBurst = 3;            // and never in a rush
constexpr int64_t kQuotaEveryMs = 5000;
constexpr double kFreePerSec = 5.0;
constexpr double kFreeBurst = 8;
constexpr size_t kOutboxMax = 8;       // newest-wins kinds keep one each, so this is a hard cap   // gentle on RLN rate limits; changes go out at once

constexpr const char* kAlpha = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
constexpr int kStepMinMs = 150;       // at most ~6 STEPs a second, and only when input changed
constexpr int kStepHeartbeatMs = 700;
constexpr int kRetryMs = 1000;        // a joining guest's RESYNC
constexpr int64_t kQuietMinMs = 6000;   // a partner silent this long pauses both games ...
constexpr int64_t kQuietMaxMs = 13000;  // ... or 2.5 of their usual gaps (slow RLN rates), at most this
constexpr int64_t kLeadTicks = 60;      // never more than 2 s past where the partner can be
constexpr int64_t kMaxAheadTicks = 390; // nor 13 s past their last input: rollback keeps 16 s
constexpr int64_t kResumeMs = 3000;     // 3-2-1 after a pause
constexpr int kResyncGapMs = 1500;
constexpr int kMaxCatchUp = 150;      // ticks simulated per frame at most
constexpr int kMaxChanges = 250;      // input changes per STEP (n is a u8)
constexpr int kInputEvery = 3;        // movement and aim are sampled every 3rd tick (10 Hz); dash/pick on the tick
constexpr int kHistoryEveryMs = 4000; // while waiting, also read the room from Delivery's Store

void put16(std::vector<unsigned char>& b, uint32_t v) { b.push_back((unsigned char)(v & 255)); b.push_back((unsigned char)((v >> 8) & 255)); }
void put32(std::vector<unsigned char>& b, uint32_t v) { put16(b, v & 0xffff); put16(b, (v >> 16) & 0xffff); }
void put64(std::vector<unsigned char>& b, uint64_t v) { put32(b, (uint32_t)v); put32(b, (uint32_t)(v >> 32)); }
uint32_t rd16(const unsigned char* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
uint32_t rd32(const unsigned char* p) { return rd16(p) | (rd16(p + 2) << 16); }
uint64_t rd64(const unsigned char* p) { return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32); }

bool randomBytes(unsigned char* b, size_t n) {
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return false;
    ssize_t got = read(fd, b, n);
    close(fd);
    return got == (ssize_t)n;
}


bool looksLikeIp(const std::string& s) {
    return s.find('.') != std::string::npos || s.find(':') != std::string::npos;
}

int defaultInput(int seat) {
    static const int aims[4] = {0, 128, 64, 192};
    return packInput(kDirStill, false, 0, aims[seat & 3]);
}

void putV(std::vector<unsigned char>& b, uint64_t v) {
    while (v >= 0x80) { b.push_back((unsigned char)(v | 0x80)); v >>= 7; }
    b.push_back((unsigned char)v);
}

// Duo aim is 64-way (bullets off by <3 degrees) so a moving mouse doesn't flood the room.
int coarseAim(int packed) {
    const int aim = ((unpackAim(packed) + 2) & ~3) & 255;
    return packInput(unpackDir(packed), unpackDash(packed), unpackPick(packed), aim);
}

int noPick(int packed) { return packInput(unpackDir(packed), unpackDash(packed), 0, unpackAim(packed)); }

// ── Sim snapshot: zigzag varints, every field ─────────────────────────────────────────────
struct W {
    std::vector<unsigned char> b;
    void v(int64_t x) {
        uint64_t u = ((uint64_t)x << 1) ^ (uint64_t)(x >> 63);
        while (u >= 0x80) { b.push_back((unsigned char)(u | 0x80)); u >>= 7; }
        b.push_back((unsigned char)u);
    }
};
struct R {
    const unsigned char* p; size_t n; size_t i = 0; bool ok = true;
    int64_t v() {
        uint64_t u = 0; int sh = 0;
        while (true) {
            if (i >= n || sh > 63) { ok = false; return 0; }
            const unsigned char c = p[i++];
            u |= (uint64_t)(c & 0x7f) << sh;
            if (!(c & 0x80)) break;
            sh += 7;
        }
        return (int64_t)(u >> 1) ^ -(int64_t)(u & 1);
    }
    uint64_t u() {
        uint64_t x = 0; int sh = 0;
        while (true) {
            if (i >= n || sh > 63) { ok = false; return 0; }
            const unsigned char c = p[i++];
            x |= (uint64_t)(c & 0x7f) << sh;
            if (!(c & 0x80)) return x;
            sh += 7;
        }
    }
    int i32() { return (int)v(); }
    bool b() { return v() != 0; }
};

void wNode(W& w, const Node& n) {
    w.v(n.x); w.v(n.y); w.v(n.dir); w.v(n.aim); w.v(n.wep); w.v(n.hp); w.v(n.maxHp);
    w.v(n.dashLeft); w.v(n.dashCd); w.v(n.hurt); w.v(n.trace); w.v(n.fireIn); w.v(n.moving); w.v(n.down); w.v(n.away); w.v(n.shield); w.v(n.lives); w.v(n.revive);
}
void rNode(R& r, Node& n) {
    n.x = r.v(); n.y = r.v(); n.dir = r.i32(); n.aim = r.i32(); n.wep = r.i32(); n.hp = r.v(); n.maxHp = r.v();
    n.dashLeft = r.v(); n.dashCd = r.v(); n.hurt = r.v(); n.trace = r.v(); n.fireIn = r.v(); n.moving = r.b(); n.down = r.b(); n.away = r.b(); n.shield = r.v(); n.lives = r.v(); n.revive = r.v();
}
void wBurst(W& w, const Burst& b) { w.v(b.x); w.v(b.y); w.v(b.r); w.v(b.life); w.v(b.max); }
void rBurst(R& r, Burst& b) { b.x = r.v(); b.y = r.v(); b.r = r.v(); b.life = r.v(); b.max = r.v(); }

}  // namespace

std::vector<unsigned char> packSim(const Sim& s, const gk::Rng& rng) {
    W w;
    w.b.reserve(4096);
    for (int i = 0; i < 4; i++) w.v(rng.s[i]);
    wNode(w, s.me);
    wNode(w, s.mate);
    w.v(s.duo);
    w.v((int64_t)s.enemies.size());
    for (const Enemy& e : s.enemies) {
        w.v(e.x); w.v(e.y); w.v(e.hp); w.v(e.maxHp); w.v(e.r); w.v(e.kind); w.v(e.slow); w.v(e.wait); w.v(e.dir); w.v(e.alive); w.v(e.call); w.v(e.blocked);
    }
    w.v((int64_t)s.pings.size());
    for (const Ping& p : s.pings) {
        w.v(p.x); w.v(p.y); w.v(p.vx); w.v(p.vy); w.v(p.dmg); w.v(p.life); w.v(p.pierce); w.v(p.r);
        w.v(p.dir); w.v(p.style); w.v(p.wep); w.v(p.alive);
    }
    w.v((int64_t)s.packets.size());
    for (const Packet& p : s.packets) { w.v(p.x); w.v(p.y); w.v(p.alive); }
    w.v((int64_t)s.pickups.size());
    for (const Pickup& p : s.pickups) { w.v(p.x); w.v(p.y); w.v(p.kind); w.v(p.id); w.v(p.alive); }
    w.v(s.trailN); w.v(s.trailI);
    for (int i = 0; i < kTrail; i++) { w.v(s.trail[i].x); w.v(s.trail[i].y); }
    wBurst(w, s.burst);
    wBurst(w, s.meshWave);
    for (int i = 0; i < kUpgrades; i++) w.v(s.up[i]);
    w.v(s.speedBoost); w.v(s.triggerBoost);
    for (int i = 0; i < 3; i++) w.v(s.offer[i]);
    w.v(s.nOffer); w.v(s.choosing);
    w.v(s.t); w.v(s.aliveTicks); w.v(s.packetsGot); w.v(s.hits); w.v(s.kills);
    w.v(s.xp); w.v(s.need); w.v(s.level); w.v(s.wave); w.v(s.spawnIn); w.v(s.lootIn); w.v(s.fireIn);
    for (int i = 0; i < kWeapons; i++) w.v(s.wepLv[i]);
    w.v(s.dead);
    w.v(s.resumeIn); w.v(s.lastPick); w.v((int64_t)s.duoKey);
    return std::move(w.b);
}

bool unpackSim(const unsigned char* p, size_t n, Sim& s, gk::Rng& rng) {
    R r{p, n};
    Sim o;
    o.rng = s.rng;
    gk::Rng g;
    for (int i = 0; i < 4; i++) g.s[i] = (uint32_t)r.v();
    rNode(r, o.me);
    rNode(r, o.mate);
    o.duo = r.b();
    int64_t ne = r.v();
    if (!r.ok || ne < 0 || ne > kMaxEnemies) return false;
    o.enemies.resize((size_t)ne);
    for (Enemy& e : o.enemies) {
        e.x = r.v(); e.y = r.v(); e.hp = r.v(); e.maxHp = r.v(); e.r = r.v(); e.kind = r.i32();
        e.slow = r.v(); e.wait = r.v(); e.dir = r.i32(); e.alive = r.b(); e.call = r.v(); e.blocked = r.v();
        if (e.kind < 0 || e.kind >= kKinds || e.dir < 0 || e.dir >= kDirs) return false;
    }
    int64_t np = r.v();
    if (!r.ok || np < 0 || np > kMaxPings) return false;
    o.pings.resize((size_t)np);
    for (Ping& q : o.pings) {
        q.x = r.v(); q.y = r.v(); q.vx = r.v(); q.vy = r.v(); q.dmg = r.v(); q.life = r.v(); q.pierce = r.v(); q.r = r.v();
        q.dir = r.i32(); q.style = r.i32(); q.wep = r.i32(); q.alive = r.b();
    }
    int64_t nk = r.v();
    if (!r.ok || nk < 0 || nk > kMaxPackets) return false;
    o.packets.resize((size_t)nk);
    for (Packet& q : o.packets) { q.x = r.v(); q.y = r.v(); q.alive = r.b(); }
    int64_t nu = r.v();
    if (!r.ok || nu < 0 || nu > kMaxPickups) return false;
    o.pickups.resize((size_t)nu);
    for (Pickup& q : o.pickups) { q.x = r.v(); q.y = r.v(); q.kind = r.i32(); q.id = r.i32(); q.alive = r.b(); }
    o.trailN = r.i32(); o.trailI = r.i32();
    if (o.trailN < 0 || o.trailN > kTrail || o.trailI < 0 || o.trailI >= kTrail) return false;
    for (int i = 0; i < kTrail; i++) { o.trail[i].x = r.v(); o.trail[i].y = r.v(); }
    rBurst(r, o.burst);
    rBurst(r, o.meshWave);
    for (int i = 0; i < kUpgrades; i++) o.up[i] = r.v();
    o.speedBoost = r.v(); o.triggerBoost = r.v();
    for (int i = 0; i < 3; i++) { o.offer[i] = r.i32(); if (o.offer[i] < 0 || o.offer[i] >= kUpgrades) return false; }
    o.nOffer = r.i32(); o.choosing = r.b();
    if (o.nOffer < 0 || o.nOffer > 3) return false;
    o.t = r.v(); o.aliveTicks = r.v(); o.packetsGot = r.v(); o.hits = r.v(); o.kills = r.v();
    o.xp = r.v(); o.need = r.v(); o.level = r.v(); o.wave = r.v(); o.spawnIn = r.v(); o.lootIn = r.v(); o.fireIn = r.v();
    for (int i = 0; i < kWeapons; i++) o.wepLv[i] = r.i32();
    o.dead = r.b();
    o.resumeIn = r.v(); o.lastPick = r.i32(); o.duoKey = (uint64_t)r.v();
    if (o.resumeIn < 0 || o.resumeIn > kResumeTicks || o.lastPick < -1 || o.lastPick >= kUpgrades) return false;
    if (!r.ok || r.i != n) return false;
    if (o.me.wep < 0 || o.me.wep >= kWeapons || o.mate.wep < 0 || o.mate.wep >= kWeapons) return false;
    o.enemies.reserve(kMaxEnemies);
    o.pings.reserve(kMaxPings);
    o.packets.reserve(kMaxPackets);
    o.pickups.reserve(kMaxPickups);
    s = std::move(o);
    rng = g;
    return true;
}

uint32_t simHash(const Sim& s, const gk::Rng& rng) {
    const std::vector<unsigned char> b = packSim(s, rng);
    uint32_t h = 0x811c9dc5u;
    for (unsigned char c : b) h = (h ^ c) * 16777619u;
    return h;
}

std::string parseRoomCode(const std::string& raw) {
    if (looksLikeIp(raw)) return {};
    std::string out;
    out.reserve(4);
    for (unsigned char c : raw) {
        if (std::isspace(c)) continue;
        char u = (char)std::toupper(c);
        if (u == '0') u = 'O';
        if (u == '1') u = 'I';
        if (std::strchr(kAlpha, u) || u == 'O' || u == 'I') {
            if (u == 'O') u = 'A';
            if (u == 'I') u = 'L';
            if (std::strchr(kAlpha, u)) out.push_back(u);
        }
        if (out.size() == 4) break;
    }
    return out.size() == 4 ? out : std::string();
}

std::string makeRoomCode() {
    unsigned char b[4];
    if (randomBytes(b, 4)) {
        std::string s(4, 'A');
        const int nAlpha = (int)std::strlen(kAlpha);
        for (int i = 0; i < 4; i++) s[i] = kAlpha[b[i] % nAlpha];
        return s;
    }
    return "PARK";
}

std::string duoTopic(const std::string& room) {
    // 4 parts: /app/version/name/encoding (5 parts would mean a numeric generation first). The
    // version is the rules version: players on different rules never meet in a room (they would split).
    return "/privacy-park-duo/" + std::to_string(kRulesVersion) + "/" + room + "/bin";
}

DuoRoom::DuoRoom(std::function<std::unique_ptr<gk::ScoreTransport>()> makeNet, QuotaFn quota)
    : makeNet_(std::move(makeNet)), quota_(std::move(quota)) {
    for (int i = 0; i < kRing; i++) ringTick_[i] = -1;
    resetSeats();
}

DuoRoom::~DuoRoom() { stop(); }

// Wall clock, not steady: the two machines agree on the run's start time (NTP keeps them
// within a tick or two; a peer seen ahead pushes our clock forward to match).
int64_t DuoRoom::nowMs() const {
    if (clock_) return clock_();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

// ── network thread ────────────────────────────────────────────────────────────────────────

static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

std::vector<unsigned char> duoWire(const std::vector<unsigned char>& f) {
    std::vector<unsigned char> o = {'P', '6'};
    uint32_t acc = 0;
    int bits = 0;
    for (unsigned char c : f) {
        acc = (acc << 8) | c;
        bits += 8;
        while (bits >= 6) { bits -= 6; o.push_back((unsigned char)kB64[(acc >> bits) & 63]); }
    }
    if (bits > 0) o.push_back((unsigned char)kB64[(acc << (6 - bits)) & 63]);
    return o;
}

bool duoUnwire(std::vector<unsigned char>& b) {
    if (b.size() < 3 || b[0] != 'P' || b[1] != '6') return false;
    std::vector<unsigned char> o;
    o.reserve(b.size() * 3 / 4);
    uint32_t acc = 0;
    int bits = 0;
    for (size_t i = 2; i < b.size(); i++) {
        const unsigned char ch = b[i];
        int v = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= 'a' && ch <= 'z' ? ch - 'a' + 26 : ch >= '0' && ch <= '9' ? ch - '0' + 52
              : ch == '-' ? 62 : ch == '_' ? 63 : -1;
        if (v < 0) return false;
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; o.push_back((unsigned char)((acc >> bits) & 0xff)); }
    }
    b.swap(o);
    return true;
}

// Newest-wins kinds: a newer one carries everything an older one did, so only one waits.
static bool coalesces(uint8_t kind) { return kind == kStep || kind == kLobby || kind == kResync || kind == kSnap || kind == kDead; }

void DuoRoom::queue(uint8_t kind, std::vector<unsigned char> bytes) {
    const std::shared_ptr<Link> L = link_;
    if (!L) return;
    {
        std::lock_guard<std::mutex> lock(L->mu);
        if (coalesces(kind))
            for (auto it = L->outbox.begin(); it != L->outbox.end();) it = it->kind == kind ? L->outbox.erase(it) : it + 1;
        if (L->outbox.size() >= kOutboxMax) L->outbox.pop_front();
        L->outbox.push_back({kind, std::move(bytes)});
    }
    L->cv.notify_all();
}

void DuoRoom::startNet() {
    if (link_) {   // let the old one go (never wait for it)
        { std::lock_guard<std::mutex> lock(link_->mu); link_->stop = true; }
        link_->cv.notify_all();
        link_.reset();
    }
    if (!makeNet_) return;
    std::unique_ptr<gk::ScoreTransport> net = makeNet_();
    if (!net) return;
    auto L = std::make_shared<Link>();
    L->net = std::move(net);
    L->quota = quota_;
    L->topic = topic_;
    L->since = createdWall_ - 10000;
    L->clock = clock_;
    link_ = L;
    std::thread([L] { runLink(L); }).detach();
}

// The network thread: sends (paced, newest-wins), receives into the inbox, reads the Store off to
// the side, and keeps the status line's numbers. It owns nothing of the room; when the room lets go
// (stop) it sends what is queued (a BYE) and ends on its own.
void DuoRoom::runLink(std::shared_ptr<Link> L) {
    bool up = false;
    int64_t nextHealth = 0, nextHistory = 0, lastSend = 0, lastFill = 0;
    double tokens = kRlnBurst;
    int64_t nextQuota = 0;
    // What we may spend per second and at once now: the quota left over the epoch's remaining time.
    auto budget = [&L](int64_t unixMs, double& perSec, double& burst) {
        if (!L->rlnOn) { perSec = kFreePerSec; burst = kFreeBurst; return; }
        if (!L->quotaAt || L->qEpochSec <= 0) { perSec = kRlnPerSec; burst = kRlnBurst; return; }
        const int64_t ep = L->qEpochSec * 1000;
        const int64_t readEpoch = L->quotaAt / ep, nowEpoch = unixMs / ep;
        if (L->ourEpoch != nowEpoch) { L->ourEpoch = nowEpoch; L->ourSent = 0; }
        const int64_t nodeLeft = (nowEpoch == readEpoch ? L->qLeft - L->sentSinceQuota : L->qRate) - kRlnReserve;
        const int64_t cap = std::min<int64_t>(kRlnGameMax, L->qRate * 3 / 4) - L->ourSent;
        const int64_t left = std::min(nodeLeft, cap);
        const double secsLeft = std::max<double>(1.0, (double)(ep - unixMs % ep) / 1000.0);
        perSec = left > 0 ? std::min(kFreePerSec, (double)left / secsLeft) : 0.0;   // spread evenly over the epoch
        burst = left > 0 ? std::min<double>(kRlnMaxBurst, std::max<double>(1.0, (double)left / 8)) : 0.0;
    };
    auto unixNow = [&L]() -> int64_t { return L->clock ? L->clock() : std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); };
    std::deque<std::string> pending;   // accepted sends whose outcome we don't know yet
    std::weak_ptr<Link> weak = L;
    auto into = [weak](const std::string&, std::vector<unsigned char> bytes) {
        const std::shared_ptr<Link> l = weak.lock();
        if (!l) return;
        std::lock_guard<std::mutex> lock(l->mu);
        if (l->stop) return;
        if (bytes.size() > 64 * 1024 || !duoUnwire(bytes)) return;
        l->got++;
        if (l->inbox.size() < 256) l->inbox.push_back(std::move(bytes));
    };
    auto fromStore = [weak](const std::string&, std::vector<unsigned char> bytes) {
        const std::shared_ptr<Link> l = weak.lock();
        if (!l) return;
        std::lock_guard<std::mutex> lock(l->mu);
        if (l->stop) return;
        if (bytes.size() > 64 * 1024 || !duoUnwire(bytes)) return;
        l->gotStore++;
        if (l->inbox.size() < 256) l->inbox.push_back(std::move(bytes));
    };
    auto steady = [] { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    auto paceNow = [&L, &steady]() -> int64_t { return L->clock ? L->clock() : steady(); };
    for (;;) {
        Out o;
        bool have = false, stopping;
        {
            std::unique_lock<std::mutex> lock(L->mu);
            // A test clock runs many times faster than real time: look in more often there, so a
            // send isn't seconds late in game time. Real games: every 100 ms (or at once on news).
            L->cv.wait_for(lock, std::chrono::milliseconds(L->clock ? 5 : 100), [&] { return L->stop || !L->outbox.empty(); });
            stopping = L->stop;
            const int64_t t = paceNow();
            double perSec, burst;
            budget(unixNow(), perSec, burst);
            L->perSec = perSec;
            if (lastFill) tokens = std::min(burst, tokens + (t - lastFill) / 1000.0 * perSec);
            if (tokens > burst) tokens = burst;
            lastFill = t;
            if (up && !L->outbox.empty() && (stopping || (t - lastSend >= kSendGapMs && tokens >= 1))) {
                tokens -= 1;
                o = std::move(L->outbox.front());
                L->outbox.pop_front();
                have = true;
            }
        }
        std::string status;
        if (!up) up = L->net->up(L->topic, into, status);
        if (have) {
            std::string why;
            const bool ok = L->net->send(L->topic, duoWire(o.bytes), why);
            lastSend = paceNow();
            std::lock_guard<std::mutex> lock(L->mu);
            L->tried++;
            L->sentSinceQuota++;
            L->ourSent++;
            if (!ok) { L->failed++; L->err = why.empty() ? "refused" : why; }
            else if (!why.empty()) { pending.push_back(why); if (pending.size() > 16) pending.pop_front(); }
        }
        for (auto it = pending.begin(); it != pending.end();) {
            const std::string r = L->net->outcome(*it);
            if (r.empty()) { ++it; continue; }
            std::lock_guard<std::mutex> lock(L->mu);
            if (r == "sent") L->confirmed++;
            else { L->failed++; L->err = r; }
            it = pending.erase(it);
        }
        if (stopping) {   // what's queued (a BYE) goes out, then we end
            std::lock_guard<std::mutex> lock(L->mu);
            if (!up || L->outbox.empty()) break;
            continue;
        }
        const int64_t now = steady();
        // Live Delivery messages can miss a node: while someone is missing, also read the room
        // from the Store, on a thread of its own (a Store query takes seconds and must not hold
        // up sends). One at a time.
        if (up && L->wantHistory && now >= nextHistory && !L->historyBusy.exchange(true)) {
            nextHistory = now + kHistoryEveryMs;
            std::thread([L, fromStore] {
                L->net->history(L->topic, L->since, fromStore);
                L->historyBusy = false;
            }).detach();
        }
        // The RLN quota, read off to the side (rln_module calls can take seconds). One at a time.
        if (up && L->rlnOn && L->quota && now >= nextQuota && !L->quotaBusy.exchange(true)) {
            nextQuota = now + kQuotaEveryMs;
            std::thread([L, unixNow] {
                const int64_t at = unixNow();
                const json q = L->quota();
                {
                    std::lock_guard<std::mutex> lock(L->mu);
                    if (q.is_object() && q.value("rate", (int64_t)0) > 0) {
                        L->qRate = q.value("rate", (int64_t)0);
                        L->qLeft = q.value("remaining", (int64_t)0);
                        L->qEpochSec = q.value("epochSec", (int64_t)0);
                        L->quotaAt = at;
                        L->sentSinceQuota = 0;
                    }
                }
                L->quotaBusy = false;
            }).detach();
        }
        if (now >= nextHealth || !status.empty()) {
            nextHealth = now + 500;
            const json hh = L->net->health();
            const std::string rln = L->net->rln();
            std::lock_guard<std::mutex> lock(L->mu);
            L->up = up;
            if (!status.empty()) L->status = status;
            L->text = hh.value("text", L->status);
            L->rln = rln;
            L->rlnOn = !rln.empty() && rln.rfind("Disabled", 0) != 0;
            if (hh.contains("peers") && hh["peers"].is_number_integer()) L->peers = hh["peers"].get<int>();
            L->adopted = hh.value("node", "") == "another app's";
        }
    }
}

void DuoRoom::resetSeats() {
    for (int s = 0; s < kMaxSeats; s++) {
        changes_[s].clear();
        known_[s] = -1;
        left_[s] = false;
        saysDown_[s] = false;
        downTime_[s] = -1;
        ackFrom_[s] = -1;
        seenMs_[s] = 0;
        joinTick_[s] = -1;
    }
}

void DuoRoom::stop() {
    if (link_ && linked_) sendBye();
    if (link_) {   // the thread sends the BYE and ends by itself: never wait for it here
        { std::lock_guard<std::mutex> lock(link_->mu); link_->stop = true; }
        link_->cv.notify_all();
        link_.reset();
    }
    hosting_ = false;
    linked_ = false;
    running_ = false;
    room_.clear();
    topic_.clear();
    sid_ = 0;
    awaitingSnap_ = false;
    inLobby_ = false;
    ready_ = false;
    peerHere_ = false;
    peerReady_ = false;
    peerName_.clear();
    seat_ = 0;
    players_ = kSimSeats;
    clockShiftMs_ = 0;
    over_ = false;
    downTick_ = -1;
    why_.clear();
    resetSeats();
    localHigh_ = -1;
    lastSentIn_ = -1;
    deadSends_ = 0;
    resyncs_ = 0;
    rollbacks_ = 0;
    visDX_ = visDY_ = 0;
    for (int i = 0; i < kMaxEnemies; i++) copDX_[i] = copDY_[i] = 0;
    corrN_ = corrBig_ = 0;
    corrMax_ = 0;
    lagSum_ = lagN_ = lagMax_ = 0;
    syncText_ = "ok";
    for (int i = 0; i < kRing; i++) ringTick_[i] = -1;
}

// ── messages ──────────────────────────────────────────────────────────────────────────────

std::vector<unsigned char> DuoRoom::header(uint8_t kind) const {
    std::vector<unsigned char> b(kMagic, kMagic + 4);
    b.push_back(kind);
    b.push_back((unsigned char)seat_);
    put32(b, sid_);
    return b;
}

void DuoRoom::sendStep() {
    std::vector<unsigned char> b = header(kStep);
    const Node& mine = nodeOf(seat_);
    const int64_t fin = finalTick();
    const bool hasHash = fin >= 0 && ringTick_[fin % kRing] == fin;
    const bool host = seat_ == 0;
    put32(b, (uint32_t)cur_);
    b.push_back((unsigned char)((mine.down ? 1 : 0) | (over_ ? 2 : 0) | (hasHash ? 4 : 0) | (host ? 8 : 0) | (pausedSince_ || resumeAt_ ? 16 : 0)));
    if (host) put64(b, (uint64_t)startWall_);   // the run's clock: all a guest needs to find us
    if (pausedSince_ || resumeAt_) {
        const int64_t left = resumeAt_ ? (resumeAt_ - nowMs() + 99) / 100 : 0;
        b.push_back((unsigned char)(resumeAt_ ? std::min<int64_t>(255, std::max<int64_t>(1, left)) : 0));
    }
    {   // how often I can send now: the partner waits this long (and more) before calling me quiet
        const double perSec = [&] { if (!link_) return 5.0; std::lock_guard<std::mutex> lock(link_->mu); return link_->perSec; }();
        const int64_t gap = std::max<int64_t>(kStepHeartbeatMs, perSec > 0.04 ? (int64_t)(1000.0 / perSec) : 25500);
        b.push_back((unsigned char)std::min<int64_t>(255, (gap + 99) / 100));
    }
    putV(b, (uint64_t)(joinTick_[seat_] >= 0 && joinTick_[seat_] <= cur_ ? cur_ - joinTick_[seat_] : 0));
    if (hasHash) {
        putV(b, (uint64_t)(cur_ - fin));
        put32(b, simHash(ring_[fin % kRing], ringRng_[fin % kRing]));
    }
    // Acks: how far I have each other player's inputs. They trim what they repeat to me.
    for (int s = 0; s < players_; s++) {
        if (s == seat_) continue;
        const int64_t k = known_[s] < 0 ? -1 : known_[s];
        putV(b, (uint64_t)(cur_ - k > 0 ? cur_ - k : 0));
    }
    // My changes nobody has confirmed yet (at most the last kWindow ticks, newest kMaxChanges),
    // plus the one in force where that starts, so a receiver can rebuild every tick of it.
    int64_t from = cur_ - kWindow;
    int64_t acked = INT64_MAX;
    for (int s = 0; s < players_; s++) if (s != seat_ && !left_[s] && ackFrom_[s] < acked) acked = ackFrom_[s];
    if (acked != INT64_MAX && acked + 1 > from) from = acked + 1;
    const std::map<int64_t, int>& mineCh = changes_[seat_];
    std::vector<std::pair<int64_t, int>> list;
    auto it = mineCh.upper_bound(from);
    if (it != mineCh.begin()) --it;
    for (; it != mineCh.end() && it->first < cur_; ++it) list.push_back(*it);
    if (list.size() > (size_t)kMaxChanges) list.erase(list.begin(), list.end() - kMaxChanges);
    b.push_back((unsigned char)list.size());
    int64_t prev = -1;
    for (const auto& c : list) {
        putV(b, (uint64_t)(prev < 0 ? cur_ - c.first : c.first - prev));
        put16(b, (uint32_t)c.second);
        prev = c.first;
    }
    queue(kStep, std::move(b));
    lastStepMs_ = nowMs();
}

void DuoRoom::sendDead() {
    std::vector<unsigned char> b = header(kDead);
    put32(b, (uint32_t)(downTick_ < 0 ? 0 : downTick_));
    queue(kDead, std::move(b));
    lastDeadMs_ = nowMs();
    deadSends_++;
}

void DuoRoom::sendSnap() {
    const int64_t fin = finalTick();
    if (fin < 0 || ringTick_[fin % kRing] != fin) return;
    std::vector<unsigned char> b = header(kSnap);
    put32(b, (uint32_t)fin);
    const std::vector<unsigned char> s = packSim(ring_[fin % kRing], ringRng_[fin % kRing]);
    b.insert(b.end(), s.begin(), s.end());
    queue(kSnap, std::move(b));
    lastSnapMs_ = nowMs();
    sendStep();
}

// A runner name as shown to the partner: printable, single spaces, no ends, at most 24 bytes cut on
// a UTF-8 boundary. (Leaderboard names are cleaned by gamekit; this one only travels the lobby.)
static std::string runnerName(const std::string& raw) {
    std::string out;
    for (unsigned char c : raw) {
        if (c < 0x20 || c == 0x7f) c = ' ';
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += (char)c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > 24) {
        size_t n = 24;
        while (n > 0 && ((unsigned char)out[n] & 0xC0) == 0x80) n--;
        out.resize(n);
        while (!out.empty() && out.back() == ' ') out.pop_back();
    }
    return out;
}

void DuoRoom::lobbyName(const unsigned char* p, int n, int at) {
    if (n <= at) return;
    const int len = p[at];
    if (len > 24 || at + 1 + len > n) return;
    peerName_ = runnerName(std::string((const char*)p + at + 1, (size_t)len));
}

void DuoRoom::sendLobby() {
    std::vector<unsigned char> b = header(kLobby);
    put64(b, (uint64_t)nowMs());
    b.push_back((unsigned char)((ready_ ? 1 : 0) | (peerHere_ ? 2 : 0)));
    if (hosting_) put64(b, (uint64_t)(running_ ? startWall_ : 0));
    const size_t nl = myName_.size() < 24 ? myName_.size() : 24;   // then the runner name: u8 length + UTF-8
    b.push_back((unsigned char)nl);
    b.insert(b.end(), myName_.begin(), myName_.begin() + (long)nl);
    queue(kLobby, std::move(b));
    lastLobbyMs_ = nowMs();
}

// Both ready: everyone is in from tick 0, which starts at startWall (after the 3-2-1).
void DuoRoom::startTogether(int64_t startWall) {
    beginRun(startWall);
    for (int s = 0; s < players_; s++) joinTick_[s] = 0;
    inLobby_ = false;
}

void DuoRoom::sendResync() {
    queue(kResync, header(kResync));
    lastResyncMs_ = nowMs();
}

void DuoRoom::sendBye() {
    queue(kBye, header(kBye));
}

// ── room setup ────────────────────────────────────────────────────────────────────────────

nlohmann::json DuoRoom::host(const nlohmann::json& bind) {
    stop();
    if (bind.contains("room") && bind["room"].is_string()) room_ = parseRoomCode(bind["room"].get<std::string>());
    if (room_.empty()) room_ = makeRoomCode();
    topic_ = duoTopic(room_);
    hosting_ = true;
    seat_ = 0;
    myName_ = bind.contains("name") && bind["name"].is_string() ? runnerName(bind["name"].get<std::string>()) : "";
    players_ = kSimSeats;
    if (bind.contains("players") && bind["players"].is_number_integer()) {
        const int64_t p = bind["players"].get<int64_t>();
        players_ = (int)(p < 2 ? 2 : (p > kSimSeats ? kSimSeats : p));
    }
    mapId_ = kMapPark;
    unsigned char r[4] = {0, 0, 0, 0};
    if (!randomBytes(r, 4)) { const int64_t w = nowMs(); std::memcpy(r, &w, 4); }
    sid_ = rd32(r) | 1u;
    seedHex_ = seedFor(sid_);
    createdWall_ = nowMs();
    heard_ = 0;
    // The ready screen first. (A guest who missed it can still step in later, from a SNAP.)
    idleSim();
    inLobby_ = true;
    startNet();
    if (!link_) {
        stop();
        return json{{"ok", false}, {"error", "no Delivery"}};
    }
    return json{{"ok", true}, {"hosting", true}, {"room", room_}, {"topic", topic_}, {"map", "park"}, {"seed", seedHex_},
                {"players", players_}, {"waiting", true}};
}

// The seed comes from the session id, which every packet header carries.
std::string DuoRoom::seedFor(uint32_t sid) {
    uint64_t x = 0x5045455253574152ull ^ sid;
    unsigned char b[32];
    for (int i = 0; i < 4; i++) {
        x += 0x9e3779b97f4a7c15ull;
        uint64_t z = x;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        z ^= z >> 31;
        for (int k = 0; k < 8; k++) b[i * 8 + k] = (unsigned char)(z >> (8 * k));
    }
    return gk::toHex(b, 32);
}

nlohmann::json DuoRoom::join(const nlohmann::json& addr) {
    stop();
    std::string raw;
    if (addr.contains("room") && addr["room"].is_string()) raw = addr["room"].get<std::string>();
    else if (addr.contains("host") && addr["host"].is_string()) raw = addr["host"].get<std::string>();
    else if (addr.contains("code") && addr["code"].is_string()) raw = addr["code"].get<std::string>();
    if (looksLikeIp(raw)) {
        return json{{"ok", false}, {"error", "type the 4-letter room code from Host duo"}};
    }
    room_ = parseRoomCode(raw);
    if (room_.empty()) return json{{"ok", false}, {"error", "need a 4-letter room code"}};
    topic_ = duoTopic(room_);
    hosting_ = false;
    myName_ = addr.contains("name") && addr["name"].is_string() ? runnerName(addr["name"].get<std::string>()) : "";
    seat_ = kNoSeat;
    sid_ = 0;
    createdWall_ = nowMs();
    seedHex_ = std::string(64, '0');
    idleSim();
    seedHex_.clear();
    startNet();
    if (!link_) {
        stop();
        return json{{"ok", false}, {"error", "no Delivery"}};
    }
    return json{{"ok", true}, {"joining", true}, {"room", room_}, {"topic", topic_}, {"waiting", true}};
}

// The park before the run: a fresh sim to draw while waiting (not ticked).
void DuoRoom::idleSim() {
    rng_.seed(seedHex_);
    sim_.reset(&rng_);
    sim_.beginDuo(mapId_);
    cur_ = 0;
    heard_ = 0;
}

void DuoRoom::beginRun(int64_t startWall) {
    startWall_ = startWall;
    visDX_ = visDY_ = 0;
    rng_.seed(seedHex_);
    sim_.reset(&rng_);
    sim_.beginDuo(mapId_);
    cur_ = 0;
    for (int i = 0; i < kRing; i++) ringTick_[i] = -1;
    store(0);
    for (int s = 0; s < kMaxSeats; s++) {
        changes_[s].clear();
        known_[s] = -1;
        saysDown_[s] = false;
        downTime_[s] = -1;
        ackFrom_[s] = -1;
        joinTick_[s] = -1;
        left_[s] = s >= players_;
        heardMs_[s] = 0;
        stepMs_[s] = 0;
        theirTime_[s] = -1;
        theirTimeMs_[s] = 0;
        gapMs_[s] = 1000;
        theirHold_[s] = -1;
        theirGapMs_[s] = 0;
    }
    pausedSince_ = resumeAt_ = heldSince_ = 0;
    pendingPick_ = 0;
    localHigh_ = -1;
    lastSentIn_ = -1;
    liveIn_ = defaultInput(seat_);
    over_ = false;
    downTick_ = -1;
    deadSends_ = 0;
    running_ = true;
    linked_ = true;
}

// ── simulation ────────────────────────────────────────────────────────────────────────────

const Node& DuoRoom::nodeOf(int seat) const { return seat == 0 ? sim_.me : sim_.mate; }
Node& DuoRoom::nodeOf(int seat) { return seat == 0 ? sim_.me : sim_.mate; }

int64_t DuoRoom::targetTick() const {
    const int64_t ms = nowMs() + clockShiftMs_ - startWall_;
    if (ms < 0) return -1;
    return ms * kTickHz / 1000;
}

// How far we may simulate now. A partner quiet for kQuietMinMs (or 2.5 of their usual gaps)
// pauses us; heard again, we count 3-2-1. Otherwise we stay within kLeadTicks of where they can
// be, stop where they paused, and never get kMaxAheadTicks past their last input. Held back, our
// clock is pulled back with us, so nothing is fast-forwarded afterwards: the game just waited.
int64_t DuoRoom::holdBack(int64_t target, int64_t now) {
    if (target < 0 || over_ || !running_) { pausedSince_ = resumeAt_ = heldSince_ = 0; return target; }
    int64_t cap = INT64_MAX;
    bool quiet = false;
    for (int s = 0; s < players_; s++) {
        if (s == seat_ || left_[s] || joinTick_[s] < 0 || heardMs_[s] == 0) continue;
        const int64_t usual = std::max<int64_t>(theirGapMs_[s], (int64_t)gapMs_[s]);   // what they say, or what we see
        const int64_t quietMs = std::min<int64_t>(kQuietMaxMs, std::max<int64_t>(kQuietMinMs, usual * 5 / 2));
        if (now - heardMs_[s] > quietMs) quiet = true;
        int64_t c = theirHold_[s] >= 0 ? theirTime_[s]
            : theirTime_[s] + (now - theirTimeMs_[s]) * kTickHz / 1000 + kLeadTicks;
        if (known_[s] + 1 + kMaxAheadTicks < c) c = known_[s] + 1 + kMaxAheadTicks;
        // Nor so far that my own inputs they haven't confirmed slide out of what a STEP repeats.
        if (ackFrom_[s] + kWindow - 30 < c) c = ackFrom_[s] + kWindow - 30;
        {   // and never more unconfirmed changes than one STEP holds
            const std::map<int64_t, int>& mine = changes_[seat_];
            int n = 0;
            for (auto it = mine.upper_bound(ackFrom_[s]); it != mine.end(); ++it) n++;
            if (n >= kMaxChanges - 10 && cur_ < c) c = cur_;
        }
        if (c < cap) cap = c;
    }
    if (quiet) {
        if (!pausedSince_) pausedSince_ = now;
        resumeAt_ = 0;
        cap = cur_;
    } else if (pausedSince_) {
        pausedSince_ = 0;
        resumeAt_ = now + kResumeMs;
    }
    if (resumeAt_ && now >= resumeAt_) resumeAt_ = 0;
    if (resumeAt_) cap = cur_;
    if (target <= cap) { heldSince_ = 0; return target; }
    const int64_t keep = cap > cur_ ? cap : cur_;
    if (target > keep) clockShiftMs_ -= (target - keep) * 1000 / kTickHz;
    if (!heldSince_) heldSince_ = now;
    return keep;
}

void DuoRoom::store(int64_t t) {
    const int i = (int)(t % kRing);
    ring_[i] = sim_;
    ringRng_[i] = rng_;
    ringTick_[i] = t;
}

void DuoRoom::restore(int64_t t) {
    const int i = (int)(t % kRing);
    sim_ = ring_[i];
    rng_ = ringRng_[i];
    sim_.rng = &rng_;
    cur_ = t;
}

// A seat's input at tick t: its last change at or before t. Another player's input past what
// they told us is a prediction (the last one, without picks).
int DuoRoom::inputAt(int seat, int64_t t) const {
    int in = defaultInput(seat);
    const std::map<int64_t, int>& ch = changes_[seat];
    auto it = ch.upper_bound(t);
    if (it != ch.begin()) in = std::prev(it)->second;
    if (seat != seat_ && t > known_[seat]) in = noPick(in);
    return in;
}

// One tick at cur_. Our input: what we decided for that tick before (a re-simulation), or the
// live input (a new tick, recorded only when it changes). Everyone else's: known or predicted.
void DuoRoom::stepOnce() {
    const int64_t t = cur_;
    if (t > localHigh_) {
        std::map<int64_t, int>& mine = changes_[seat_];
        int last = defaultInput(seat_);
        if (!mine.empty()) last = mine.rbegin()->second;
        // Movement and aim at 10 Hz (fewer changes to send); a dash or a pick on its own tick.
        const int want = t % kInputEvery == 0 ? liveIn_
            : packInput(unpackDir(last), unpackDash(liveIn_), unpackPick(liveIn_), unpackAim(last));
        if (want != last) mine[t] = want;
        localHigh_ = t;
        pendingPick_ = 0;   // the pick is in this tick now
    }
    for (int s = 0; s < players_; s++)   // who is in play from which tick: the same on every peer
        nodeOf(s).away = !left_[s] && !(joinTick_[s] >= 0 && t >= joinTick_[s]);
    int in[kMaxSeats];
    for (int s = 0; s < players_; s++) {
        in[s] = inputAt(s, t);
        used_[t % kRing][s] = (uint16_t)in[s];
    }
    // The rules hold kSimSeats players today (me + mate).
    sim_.tick2(unpackDir(in[0]), unpackDash(in[0]), unpackPick(in[0]), unpackAim(in[0]),
               unpackDir(in[1]), unpackDash(in[1]), unpackPick(in[1]), unpackAim(in[1]));
    cur_ = t + 1;
    store(cur_);
}

void DuoRoom::simulateTo(int64_t target) {
    if (over_) return;
    int n = 0;
    while (cur_ < target && n < kMaxCatchUp) {
        stepOnce();
        n++;
    }
}

void DuoRoom::resimFrom(int64_t from) {
    const int64_t until = cur_;
    seenBefore();
    restore(from);
    while (cur_ < until) stepOnce();
    rollbacks_++;
    glideAfter();
}

void DuoRoom::seenBefore() {
    seenN_ = sim_.enemies.size() < (size_t)kMaxEnemies ? sim_.enemies.size() : (size_t)kMaxEnemies;
    for (size_t i = 0; i < seenN_; i++) {
        const Enemy& e = sim_.enemies[i];
        seenAlive_[i] = e.alive; seenX_[i] = e.x; seenY_[i] = e.y; seenKind_[i] = e.kind; seenHp_[i] = e.maxHp;
    }
    const bool track = seat_ != kNoSeat && players_ > 1;
    const int other = seat_ == 0 ? 1 : 0;
    seenMateX_ = track ? nodeOf(other).x : 0;
    seenMateY_ = track ? nodeOf(other).y : 0;
}

void DuoRoom::glideAfter() {
    const bool track = seat_ != kNoSeat && players_ > 1;
    const int other = seat_ == 0 ? 1 : 0;
    const int64_t bx = seenMateX_, by = seenMateY_;
    for (size_t i = 0; i < (size_t)kMaxEnemies; i++) {
        if (i >= seenN_ || i >= sim_.enemies.size()) { copDX_[i] = copDY_[i] = 0; continue; }
        const Enemy& e = sim_.enemies[i];
        // Spawned, gone, or another cop in this slot: shown as it is.
        if (!seenAlive_[i] || !e.alive || e.kind != seenKind_[i] || e.maxHp != seenHp_[i]) { copDX_[i] = copDY_[i] = 0; continue; }
        copDX_[i] += (double)(seenX_[i] - e.x);
        copDY_[i] += (double)(seenY_[i] - e.y);
        const double far = 240.0 * kU;   // farther than that is another cop in this slot
        if (copDX_[i] > far || copDX_[i] < -far || copDY_[i] > far || copDY_[i] < -far) copDX_[i] = copDY_[i] = 0;
    }
    if (track) {
        const int64_t dx = bx - nodeOf(other).x, dy = by - nodeOf(other).y;
        const int64_t d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (d > 0) { corrN_++; if (d > 24 * kU) corrBig_++; if (d > corrMax_) corrMax_ = d; }
        visDX_ += (double)(bx - nodeOf(other).x);
        visDY_ += (double)(by - nodeOf(other).y);
        const double far = 720.0 * kU;   // a teleport (respawn, resync) is shown as it is
        if (visDX_ > far || visDX_ < -far || visDY_ > far || visDY_ < -far) visDX_ = visDY_ = 0;
    }
}

bool DuoRoom::hashAt(int64_t tick, uint32_t& out) const {
    if (tick < 0 || ringTick_[tick % kRing] != tick) return false;
    out = simHash(ring_[tick % kRing], ringRng_[tick % kRing]);
    return true;
}

// The newest tick whose state is final: every other seat's inputs are known before it.
int64_t DuoRoom::finalTick() const {
    int64_t f = cur_;
    for (int s = 0; s < players_; s++) {
        if (s == seat_ || left_[s] || joinTick_[s] < 0) continue;   // nobody there yet: nothing to wait for
        if (known_[s] + 1 < f) f = known_[s] + 1;
    }
    return f;
}

int64_t DuoRoom::remoteKnown() const { return finalTick() - 1; }

void DuoRoom::mergeRemote(int seat, int64_t nowTick, int64_t joinTick, const std::vector<std::pair<int64_t, int>>& changes) {
    if (joinTick >= 0 && joinTick != joinTick_[seat]) {   // they stepped in at joinTick: replay from there
        joinTick_[seat] = joinTick;
        int64_t from = cur_ - kRing + 1;
        if (from < joinTick) from = joinTick;
        if (from < 0) from = 0;
        while (from < cur_ && ringTick_[from % kRing] != from) from++;
        if (from < cur_) resimFrom(from);
    }
    std::map<int64_t, int>& ch = changes_[seat];
    int64_t lo = cur_ - kRing + 1;
    if (lo < 0) lo = 0;
    bool lost = false;   // a change older than any rollback can reach: our copy can't be fixed here
    for (const auto& c : changes) {
        if (c.first < 0 || c.second < 0 || c.second > kInputMax) continue;
        if (c.first < lo && c.first >= joinTick_[seat] && inputAt(seat, c.first) != c.second) lost = true;
        ch[c.first] = c.second;
    }
    if (nowTick > known_[seat]) known_[seat] = nowTick;
    // Forget what no rollback can reach (keep the change in force there).
    const int64_t keepFrom = cur_ - kRing - kWindow;
    for (int s = 0; s < kMaxSeats; s++) {
        std::map<int64_t, int>& m = changes_[s];
        while (m.size() > 1 && std::next(m.begin())->first <= keepFrom) m.erase(m.begin());
    }
    if (lost) {   // the host's copy wins: it sends one, or we ask for one (rate-limited like a hash split)
        syncText_ = "resyncing";
        const int64_t now = nowMs();
        if (hosting_) { if (now - lastSnapMs_ >= kResyncGapMs) sendSnap(); }
        else if (now - lastResyncMs_ >= kResyncGapMs) sendResync();
    }
    // Roll back to the first tick simulated with this seat's input wrong.
    for (int64_t t = lo; t < cur_; t++) {
        if (ringTick_[t % kRing] != t) continue;
        if ((int)used_[t % kRing][seat] != inputAt(seat, t)) {
            resimFrom(t);
            break;
        }
    }
}

// Hashes are checked against the host's (the host checks everyone's): on a split the host's
// copy wins, sent whole in a SNAP.
void DuoRoom::checkRemote(int fromSeat, int64_t fin, uint32_t hash) {
    if (!hosting_ && fromSeat != 0) return;
    if (!hosting_ && ackFrom_[0] < joinTick_[seat_]) return;   // the host doesn't know we're in yet
    if (fin < 0 || fin > cur_ || ringTick_[fin % kRing] != fin) return;
    if (finalTick() < fin) return;   // our copy of that tick isn't final yet
    if (simHash(ring_[fin % kRing], ringRng_[fin % kRing]) == hash) {
        syncText_ = "ok";
        return;
    }
    syncText_ = "resyncing";
    const int64_t now = nowMs();
    if (hosting_) {
        if (now - lastSnapMs_ >= kResyncGapMs) sendSnap();
    } else if (now - lastResyncMs_ >= kResyncGapMs) {
        sendResync();
    }
}

void DuoRoom::applySnap(int64_t tick, const unsigned char* p, size_t n) {
    Sim s;
    s.rng = &rng_;
    gk::Rng g;
    if (!unpackSim(p, n, s, g)) return;
    if (awaitingSnap_) {   // joining: we step in at this tick
        const int64_t target = targetTick();
        if (target >= 0 && tick + kRing / 2 < target) return;   // an old one (from the Store)
        awaitingSnap_ = false;
        sim_ = std::move(s);
        sim_.rng = &rng_;
        rng_ = g;
        cur_ = tick;
        for (int i = 0; i < kRing; i++) ringTick_[i] = -1;
        joinTick_[seat_] = tick;
        localHigh_ = tick - 1;
        lastSentIn_ = -1;
        store(tick);
        syncText_ = "ok";
        sendStep();
        return;
    }
    // Already identical (another guest asked for it): nothing to do.
    if (tick <= cur_ && ringTick_[tick % kRing] == tick && finalTick() >= tick
        && simHash(ring_[tick % kRing], ringRng_[tick % kRing]) == simHash(s, g)) return;
    resyncs_++;
    syncText_ = "resynced";
    const int64_t until = cur_;
    seenBefore();
    const bool inRing = tick <= cur_ && tick > cur_ - kRing && ringTick_[tick % kRing] == tick;
    sim_ = std::move(s);
    sim_.rng = &rng_;
    rng_ = g;
    cur_ = tick;
    if (!inRing) for (int i = 0; i < kRing; i++) ringTick_[i] = -1;
    store(tick);
    while (cur_ < until) stepOnce();
    glideAfter();   // the corrected picture glides in like a rollback's
}

void DuoRoom::endRun(const char* why) {
    if (over_) return;
    over_ = true;
    why_ = why;
}

// A player closed the room: nobody will send their inputs again, so their ticks are final,
// and their player is out of the run (the rest play on).
void DuoRoom::seatLeft(int seat) {
    if (seat < 0 || seat >= players_ || seat == seat_ || left_[seat]) return;
    left_[seat] = true;
    known_[seat] = INT64_MAX / 4;
    Node& gone = nodeOf(seat);
    gone.down = true;
    gone.hp = 0;
    gone.moving = false;
    sim_.duoSettle();
    store(cur_);
    if (sim_.dead) endRun("caught");
}

// Co-op deaths. Your own "down" is announced at once (DEAD, then every STEP); the others play
// on. The run is over when everyone is down in a final tick, or sooner when each said so.
void DuoRoom::checkDowns() {
    if (over_) return;
    const Node& mine = nodeOf(seat_);
    const int64_t now = nowMs();
    if (mine.down) {
        if (downTick_ < 0) {
            downTick_ = cur_;
            deadSends_ = 0;
            sendDead();
        } else if (deadSends_ < 3 && now - lastDeadMs_ >= 300) {
            sendDead();
        }
    } else {
        downTick_ = -1;   // revived, or a rollback undid it
    }
    const int64_t fin = finalTick();
    if (fin >= 0 && ringTick_[fin % kRing] == fin && ring_[fin % kRing].dead) { endRun("caught"); return; }
    bool all = mine.down;
    for (int s = 0; s < players_ && all; s++) if (s != seat_ && joinTick_[s] >= 0 && !saysDown_[s] && !left_[s]) all = false;
    if (all) endRun("caught");
}

// ── receive ───────────────────────────────────────────────────────────────────────────────

void DuoRoom::drainInbox() {
    std::deque<std::vector<unsigned char>> got;
    if (link_) {
        std::lock_guard<std::mutex> lock(link_->mu);
        got.swap(link_->inbox);
    }
    for (const auto& b : got) {
        if (!b.empty()) handlePacket(b.data(), (int)b.size());
    }
}

void DuoRoom::handlePacket(const unsigned char* buf, int got) {
    if (got < kHeader || std::memcmp(buf, kMagic, 4) != 0) return;
    const uint8_t kind = buf[4];
    const int seat = buf[5];
    const uint32_t sid = rd32(buf + 6);
    const unsigned char* p = buf + kHeader;
    const int n = got - kHeader;

    // Any message of this run from the partner says their game is alive, not only a STEP: on a slow
    // RLN rate a DEAD can take the one send slot, and the STEP comes a whole gap later.
    if (running_ && sid == sid_ && seat >= 0 && seat < kMaxSeats && seat != seat_ && heardMs_[seat] > 0)
        heardMs_[seat] = nowMs();

    if (kind == kLobby) {
        if (n < 9 || (seat == seat_ && seat != kNoSeat)) return;
        if (!hosting_ && seat == kNoSeat) return;   // another guest looking
        const int64_t wall = (int64_t)rd64(p);
        const int flags = p[8];
        if (hosting_) {
            const bool fresh = (seat == kNoSeat && sid == 0) || (seat == 1 && sid == sid_);   // looking for us, or seated
            if (!fresh || wall < createdWall_ - 10000) return;   // another room, or an old one
            heard_++;
            seenMs_[1] = nowMs();
            lobbyName(p, n, 9);
            const bool same = peerHere_ && peerReady_ == ((flags & 1) != 0);
            peerHere_ = true;
            if (!running_) peerReady_ = (flags & 1) != 0;
            if (!running_ && ready_ && peerReady_) startTogether(nowMs() + kCountdownMs);
            if (!same || running_ || !(flags & 2)) sendLobby();   // answer at once (and again if they missed the start)
            return;
        }
        if (seat != 0 || n < 17) return;
        // Adopt only a live host (the Store keeps old rooms' too). Generous: a slow Delivery hop or a
        // few seconds of clock skew must not keep a guest out of a room that is really there.
        if (!inLobby_ && wall < nowMs() - 30000) return;
        const int64_t start = (int64_t)rd64(p + 9);
        if (!linked_ && !inLobby_) {   // found the room
            sid_ = sid;
            seedHex_ = seedFor(sid);
            seat_ = 1;
            players_ = kSimSeats;
            mapId_ = kMapPark;
            inLobby_ = true;
        }
        if (sid != sid_ || !inLobby_) return;
        heard_++;
        seenMs_[0] = nowMs();
        lobbyName(p, n, 17);
        const bool same = peerHere_ && peerReady_ == ((flags & 1) != 0) && (flags & 2);
        peerHere_ = true;
        peerReady_ = (flags & 1) != 0;
        if (start > 0) { startTogether(start); return; }
        if (!same) sendLobby();
        return;
    }
    if (!linked_ && inLobby_ && !hosting_ && kind == kStep && seat == 0 && sid == sid_ && n >= 13 && (p[4] & 8)) {
        // We missed the start: the host's STEP has the clock, and we were in from tick 0.
        startTogether((int64_t)rd64(p + 5));
        heard_++;
        seenMs_[0] = nowMs();
        return;
    }
    if (!linked_) {
        // Joining: the host's STEP carries the run's clock; its session id gives the seed. A STEP
        // read from the Store may be an old session's: only a live run's clock is taken.
        if (hosting_ || inLobby_ || kind != kStep || seat != 0 || sid == 0 || n < 13 || !(p[4] & 8)) return;
        const int64_t time = rd32(p);
        const int64_t start = (int64_t)rd64(p + 5);
        if (start + time * 1000 / kTickHz < nowMs() - 20000) return;
        heard_++;
        sid_ = sid;
        seedHex_ = seedFor(sid);
        seat_ = 1;
        players_ = kSimSeats;
        mapId_ = kMapPark;
        beginRun(start);
        joinTick_[0] = 0;
        awaitingSnap_ = true;
        seenMs_[0] = nowMs();
        sendResync();
        return;
    }
    if (sid != sid_ || seat == seat_ || seat >= players_) return;   // another room, or our echo
    heard_++;
    seenMs_[seat] = nowMs();
    if (awaitingSnap_) {   // nothing but the SNAP matters until we're in
        if (kind == kSnap && seat == 0 && n >= 4) applySnap((int64_t)rd32(p), p + 4, (size_t)(n - 4));
        else if (kind == kStep && seat == 0 && nowMs() - lastResyncMs_ >= kRetryMs) sendResync();
        return;
    }

    if (kind == kStep) {
        R r{p, (size_t)n};
        if (n < 6) return;
        const int64_t time = rd32(p);
        const int flags = p[4];
        r.i = 5;
        if (flags & 8) {   // the host's clock: we have it
            if (n < 13) return;
            r.i = 13;
        }
        int hold = -1;
        if (flags & 16) {
            if (r.i >= r.n) return;
            hold = p[r.i++];
        }
        if (r.i >= r.n) return;
        theirGapMs_[seat] = (int64_t)p[r.i++] * 100;
        {
            const int64_t now = nowMs();
            if (stepMs_[seat] > 0) gapMs_[seat] = gapMs_[seat] * 0.8 + 0.2 * (double)std::min<int64_t>(8000, now - stepMs_[seat]);
            stepMs_[seat] = now;
            heardMs_[seat] = now;
            if (time >= theirTime_[seat]) {
                if (time > theirTime_[seat]) theirTimeMs_[seat] = now;
                theirTime_[seat] = time;
                theirHold_[seat] = hold;
            }
        }
        const int64_t joinBack = (int64_t)r.u();
        int64_t fin = -1;
        uint32_t hash = 0;
        if (flags & 4) {
            fin = time - (int64_t)r.u();
            if (r.i + 4 > r.n) return;
            hash = rd32(p + r.i);
            r.i += 4;
        }
        for (int s = 0; s < players_; s++) {   // their acks: how far they have each seat's inputs
            if (s == seat) continue;
            const int64_t k = time - (int64_t)r.u();
            if (!r.ok) return;
            if (s == seat_ && k > ackFrom_[seat] && k < cur_ + kWindow) ackFrom_[seat] = k;
        }
        if (r.i >= r.n) return;
        const int cnt = p[r.i++];
        std::vector<std::pair<int64_t, int>> changes;
        changes.reserve((size_t)cnt);
        int64_t prev = -1;
        for (int i = 0; i < cnt; i++) {
            const int64_t d = (int64_t)r.u();
            if (!r.ok || r.i + 2 > r.n) return;
            const int in = (int)rd16(p + r.i);
            r.i += 2;
            prev = prev < 0 ? time - d : prev + d;
            changes.push_back({prev, in});
        }
        // A player ahead of where our clock says they can be: our clock is behind, catch up.
        const int64_t target = targetTick();
        if (running_ && target >= 0 && time <= target) { const int64_t lag = target - time; lagSum_ += lag; lagN_++; if (lag > lagMax_) lagMax_ = lag; }
        if (running_ && target >= 0 && time > target + 3) clockShiftMs_ += (time - target) * 1000 / kTickHz;
        if (!over_ && !left_[seat]) {
            mergeRemote(seat, time - 1, joinBack <= time ? time - joinBack : -1, changes);
            if (fin >= 0) checkRemote(seat, fin, hash);
        }
        if (time >= downTime_[seat]) {   // the newest word on whether they're down (a revive clears it)
            downTime_[seat] = time;
            saysDown_[seat] = (flags & 1) != 0;
        }
        if ((flags & 2) && nodeOf(seat_).down) endRun("caught");
    } else if (kind == kDead) {
        if (n < 4) return;
        const int64_t at = rd32(p);
        if (at >= downTime_[seat]) {
            downTime_[seat] = at;
            saysDown_[seat] = true;
        }
    } else if (kind == kSnap) {
        if (hosting_ || seat != 0 || n < 4 || over_) return;
        applySnap((int64_t)rd32(p), p + 4, (size_t)(n - 4));
    } else if (kind == kResync) {
        if (hosting_ && nowMs() - lastSnapMs_ >= 300) sendSnap();
    } else if (kind == kBye) {
        seatLeft(seat);
    }
}

// ── frame ─────────────────────────────────────────────────────────────────────────────────

nlohmann::json DuoRoom::picture(const nlohmann::json& input) {
    const int64_t w = jsonNum(input, "w", 960);
    const int64_t h = jsonNum(input, "h", 640);
    const int64_t ww = w > 0 ? w : 960;
    const int64_t hh = h > 0 ? h : 640;
    const int me = seat_ == kNoSeat ? 1 : seat_;
    const Node& cam = nodeOf(me);
    // Down: the camera follows a standing partner (spectate) until a revive or the end.
    const Node* follow = nullptr;
    bool othersDown = true, anyLeft = false;
    bool othersAway = true;
    for (int s = 0; s < players_; s++) {
        if (s == me) continue;
        const Node& o = nodeOf(s);
        if (!o.out()) { othersDown = false; if (!follow) follow = &o; }
        if (!o.away) othersAway = false;
        if (o.away && !o.down) othersDown = false;
        if (left_[s]) anyLeft = true;
    }
    json out;
    // Draw each cop where it was plus what is left of its last correction (fading out like the
    // partner's), then put the simulation back exactly as it was.
    int64_t keepX[kMaxEnemies], keepY[kMaxEnemies];
    const size_t ne = sim_.enemies.size() < (size_t)kMaxEnemies ? sim_.enemies.size() : (size_t)kMaxEnemies;
    for (size_t i = 0; i < ne; i++) {
        Enemy& e = sim_.enemies[i];
        keepX[i] = e.x; keepY[i] = e.y;
        copDX_[i] *= 0.8; copDY_[i] *= 0.8;
        if (copDX_[i] < 0.5 * kU && copDX_[i] > -0.5 * kU) copDX_[i] = 0;
        if (copDY_[i] < 0.5 * kU && copDY_[i] > -0.5 * kU) copDY_[i] = 0;
        if (!e.alive) { copDX_[i] = copDY_[i] = 0; continue; }   // a later cop in this slot starts clean
        e.x += (int64_t)copDX_[i]; e.y += (int64_t)copDY_[i];
    }
    fillPicture(sim_, cam, ww, hh, out, cam.down ? follow : nullptr);
    for (size_t i = 0; i < ne; i++) { sim_.enemies[i].x = keepX[i]; sim_.enemies[i].y = keepY[i]; }
    // Fade out the partner's last correction (about 85% gone in 10 frames).
    visDX_ *= 0.82;
    visDY_ *= 0.82;
    if (visDX_ < 0.5 * kU && visDX_ > -0.5 * kU) visDX_ = 0;
    if (visDY_ < 0.5 * kU && visDY_ > -0.5 * kU) visDY_ = 0;
    if (!cam.down && out.contains("mate") && out["mate"].is_object() && (visDX_ != 0 || visDY_ != 0)) {
        json& m = out["mate"];
        if (m.contains("x") && m["x"].is_number_integer()) m["x"] = m["x"].get<int64_t>() + (int64_t)(visDX_ * ww / kViewW);
        if (m.contains("y") && m["y"].is_number_integer()) m["y"] = m["y"].get<int64_t>() + (int64_t)(visDY_ * ww / kViewW);
    }
    const int64_t target = targetTick();
    out["waiting"] = !linked_ || awaitingSnap_ || target < 0;
    out["starting"] = linked_ && !awaitingSnap_ && target < 0;
    out["hosting"] = hosting_;
    out["corr"] = {{"n", corrN_}, {"big", corrBig_}, {"max", corrMax_ / kU}, {"rollbacks", rollbacks_},
                    {"lagMs", lagN_ ? lagSum_ * 1000 / kTickHz / lagN_ : 0}, {"lagMaxMs", lagMax_ * 1000 / kTickHz}, {"steps", lagN_}};
    out["seat"] = me;
    out["players"] = players_;
    out["map"] = "park";
    out["room"] = room_;
    out["seed"] = seedHex_;
    out["endless"] = true;
    out["over"] = over_;
    out["why"] = over_ ? why_ : "";
    out["down"] = cam.down;
    out["partnerDown"] = othersDown;
    out["partnerLeft"] = anyLeft;
    out["partnerAway"] = linked_ && !awaitingSnap_ && othersAway && !anyLeft;
    out["sync"] = syncText_;
    out["resyncs"] = resyncs_;
    out["lagTicks"] = linked_ ? cur_ - finalTick() : -1;
    {   // Waiting for each other: ours, or theirs (they wait for us, or count 3-2-1).
        const int64_t now = nowMs();
        int theirs = -1;
        if (running_ && linked_)   // only a running game waits; the lobby never shows it
            for (int s = 0; s < players_; s++) if (s != me && !left_[s] && theirHold_[s] >= 0) theirs = theirHold_[s];
        out["paused"] = pausedSince_ > 0;
        out["pausedMs"] = pausedSince_ ? now - pausedSince_ : 0;
        out["resumeIn"] = resumeAt_ ? (int)((resumeAt_ - now + 999) / 1000) : theirs > 0 ? (theirs + 9) / 10 : 0;
        out["partnerPaused"] = theirs == 0;
        out["held"] = heldSince_ > 0 && now - heldSince_ > 2000;
    }
    std::string net;
    bool up;
    int peers;
    {
        up = false; peers = 0;
        if (link_) {
            std::lock_guard<std::mutex> lock(link_->mu);
            up = link_->up;
            net = link_->text;
            peers = link_->peers;
        }
    }
    out["netUp"] = up;
    out["heard"] = heard_;
    // Say what we know, so a stuck room can be told apart: no Delivery yet, or nobody heard.
    std::string diag = net.empty() ? "starting Delivery" : net;
    if (!up) diag = "Delivery " + diag + ", not in the room yet";
    else diag += " · " + std::to_string(peers) + " peers · heard " + std::to_string(heard_);
    {
        static Link none;
        Link& K = link_ ? *link_ : none;
        std::lock_guard<std::mutex> lock(K.mu);
        diag += " · in " + std::to_string(K.got) + "+" + std::to_string(K.gotStore) + " stored";
        diag += " · out " + std::to_string(K.tried) + " (" + std::to_string(K.confirmed) + " ok";
        if (K.failed) diag += ", " + std::to_string(K.failed) + " failed: " + K.err.substr(0, 160);
        diag += ")";
        if (!K.rln.empty()) diag += " · RLN " + K.rln;
        if (K.quotaAt) diag += " (" + std::to_string(std::max<int64_t>(0, K.qLeft - K.sentSinceQuota)) + "/" + std::to_string(K.qRate) + " left, epoch " + std::to_string(K.qEpochSec) + " s)";
        if (K.adopted) diag += " · Delivery started by another app";
    }
    std::string status;
    out["lobby"] = inLobby_ || (!hosting_ && !linked_);
    out["ready"] = ready_;
    out["peerHere"] = peerHere_;
    out["peerReady"] = peerReady_;
    out["myName"] = myName_;
    out["peerName"] = peerName_;
    out["countdown"] = linked_ && !awaitingSnap_ && target < 0
        ? (int)((startWall_ - clockShiftMs_ - nowMs() + 999) / 1000) : 0;
    if (inLobby_) status = (peerHere_ ? "Room " + room_ + ": you are both here" : hosting_ ? "Room " + room_ + ": waiting for your partner" : "Joining room " + room_) + " · " + diag;
    else if (!linked_) status = "Joining room " + room_ + ": looking for the host · " + diag;
    else if (awaitingSnap_) status = "Joining room " + room_ + ": found the host, loading the park · " + diag;
    else if (hosting_ && othersAway && !anyLeft) status = "Room " + room_ + ": your partner can join any time · " + diag;
    if (!linked_ || awaitingSnap_ || inLobby_) net = diag;
    out["status"] = status;
    out["net"] = net;
    return out;
}

nlohmann::json DuoRoom::frame(const nlohmann::json& input) {
    if (!link_ && topic_.empty()) return json{{"ok", false}, {"error", "no room"}};
    drainInbox();
    const int64_t now = nowMs();
    bool missing = !linked_ || awaitingSnap_;   // read the Store too while someone is missing
    for (int s = 0; s < players_; s++) if (s != seat_ && !left_[s] && joinTick_[s] < 0) missing = true;
    if (link_) link_->wantHistory = missing || inLobby_;
    if (input.contains("ready") && input["ready"].is_boolean() && inLobby_ && !running_) {
        const bool r = input["ready"].get<bool>();
        if (r != ready_) {
            ready_ = r;
            if (hosting_ && ready_ && peerReady_) startTogether(now + kCountdownMs);
            sendLobby();
        }
    }
    // A guest whose host went quiet (closed, or an old session read from the Store) looks again.
    if (!hosting_ && inLobby_ && !running_ && !linked_ && seenMs_[0] > 0 && now - seenMs_[0] > kHostQuietMs) {
        inLobby_ = false;
        sid_ = 0;
        seat_ = kNoSeat;
        peerHere_ = false;
        peerReady_ = false;
        seenMs_[0] = 0;
    }
    const bool rlnOn = [&] { if (!link_) return false; std::lock_guard<std::mutex> lock(link_->mu); return link_->rlnOn; }();
    const int lobbyEvery = rlnOn ? kLobbyEveryRlnMs : kLobbyEveryMs;
    if ((inLobby_ || (!hosting_ && !linked_)) && now - lastLobbyMs_ >= lobbyEvery) sendLobby();   // guests too: either way finds the other
    if (hosting_ && running_ && targetTick() < 0 && now - lastLobbyMs_ >= 1500) sendLobby();   // the start time, again
    if (!linked_ || awaitingSnap_) {
        if (awaitingSnap_ && now - lastResyncMs_ >= kRetryMs) sendResync();
        json out = picture(input);   // the park, so the HUD has numbers
        out["waiting"] = true;
        out["joining"] = true;
        return out;
    }
    liveIn_ = coarseAim(packFromView(input, lastAim_));
    // The view sends a pick for one frame. Paused or held, that frame steps no tick: keep it.
    if (unpackPick(liveIn_)) pendingPick_ = unpackPick(liveIn_);
    else if (pendingPick_) liveIn_ = packInput(unpackDir(liveIn_), unpackDash(liveIn_), pendingPick_, unpackAim(liveIn_));
    simulateTo(holdBack(targetTick(), now));
    checkDowns();
    const bool changed = liveIn_ != lastSentIn_;
    if (targetTick() >= 0 && ((changed && now - lastStepMs_ >= kStepMinMs) || now - lastStepMs_ >= kStepHeartbeatMs)) {
        lastSentIn_ = liveIn_;
        sendStep();
    }
    return picture(input);
}

}
