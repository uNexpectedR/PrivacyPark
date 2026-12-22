#include <algorithm>
#include "view.hpp"
#include "game.hpp"

using nlohmann::json;

namespace privacy_park {

int64_t jsonNum(const json& j, const char* k, int64_t fallback) {
    if (!j.contains(k) || !j[k].is_number()) return fallback;
    if (j[k].is_number_integer()) return j[k].get<int64_t>();
    return (int64_t)j[k].get<double>();
}

namespace {

int dirFromKeys(const json& in) {
    const int dx = (in.value("right", false) ? 1 : 0) - (in.value("left", false) ? 1 : 0);
    const int dy = (in.value("down", false) ? 1 : 0) - (in.value("up", false) ? 1 : 0);
    if (dx == 0 && dy == 0) return kDirStill;
    return dir8(dx, dy);
}

int64_t vx(int64_t world, int64_t origin, int64_t w) {
    return (world - origin) * w / kViewW + w / 2;
}
int64_t vy(int64_t world, int64_t origin, int64_t w, int64_t h) {
    return (world - origin) * w / kViewW + h / 2;
}
int64_t vr(int64_t r, int64_t w) {
    int64_t o = r * w / kViewW;
    return o < 1 ? 1 : o;
}

json nodePic(const Node& n, int64_t ox, int64_t oy, int64_t ww, int64_t hh, const Sim& s) {
    json j = {
        // Where the camera puts him: the middle, or toward the side once the camera stops at the edge.
        {"x", vx(n.x, ox, ww)},
        {"y", vy(n.y, oy, ww, hh)},
        {"r", vr(kNodeR, ww)},
        {"hp", n.hp}, {"maxHp", n.maxHp},
        {"dash", n.dashLeft > 0}, {"dashCd", n.dashCd},
        {"iframes", n.hurt > 0 || n.dashLeft > 0},
        {"trace", n.trace}, {"moving", n.moving}, {"dir", n.dir},
        {"aim", n.aim}, {"wep", n.wep}, {"down", n.down}, {"away", n.away}, {"shield", n.shield}, {"lives", n.lives}, {"revive", n.revive}, {"reviveMax", kReviveTicks},
        {"wepLv", (n.wep >= 0 && n.wep < kWeapons && s.wepLv[n.wep] > 0) ? s.wepLv[n.wep] : 1}
    };
    return j;
}

}

int packFromView(const json& in, int& lastAim) {
    const int dir = dirFromKeys(in);
    const bool dash = in.contains("dash") && in["dash"].is_boolean() && in["dash"].get<bool>();
    int pick = 0;
    if (in.contains("pick") && in["pick"].is_number_integer()) {
        pick = (int)in["pick"].get<int64_t>();
        if (pick < 0) pick = 0;
        if (pick > 3) pick = 3;
    }
    int aim = lastAim;
    if (in.contains("aimX") && in.contains("aimY")) {
        const int64_t w = jsonNum(in, "w", 960);
        const int64_t h = jsonNum(in, "h", 640);
        // From the runner's spot on screen (meX/meY; the middle when the view doesn't say).
        const int64_t dx = jsonNum(in, "aimX", w / 2) - jsonNum(in, "meX", w / 2);
        const int64_t dy = jsonNum(in, "aimY", h / 2) - jsonNum(in, "meY", h / 2);
        if (dx * dx + dy * dy >= 16) {
            aim = dir256(dx, dy);
            lastAim = aim;
        }
    }
    return packInput(dir, dash, pick, aim);
}

void fillPicture(const Sim& s, const Node& cam, int64_t ww, int64_t hh, json& out, const Node* focus) {
    const Node& look = focus ? *focus : cam;
    // The camera follows the runner and stops a little past the park's edge, so the hedge
    // shows and a runner up against it stays on screen, clear of the HUD.
    constexpr int64_t kEdgeShow = 100 * kU;
    constexpr int64_t kEdgeTop = 150 * kU;   // more at the top: the runner stands up from his feet, under the HUD
    const int64_t halfW = kViewW / 2;
    const int64_t halfH = ww > 0 ? hh * kViewW / ww / 2 : halfW;
    const int64_t loX = halfW - kEdgeShow, hiX = kWorld - halfW + kEdgeShow;
    const int64_t loY = halfH - kEdgeTop, hiY = kWorld - halfH + kEdgeShow;
    const int64_t ox = loX < hiX ? std::min(std::max(look.x, loX), hiX) : kWorld / 2;
    const int64_t oy = loY < hiY ? std::min(std::max(look.y, loY), hiY) : kWorld / 2;
    json enemies = json::array();
    for (const Enemy& e : s.enemies) {
        if (!e.alive) continue;
        const int64_t x = vx(e.x, ox, ww), y = vy(e.y, oy, ww, hh), r = vr(e.r, ww);
        if (x < -r || y < -r || x > ww + r || y > hh + r) continue;
        // [x, y, r, kind, hp, maxHp, slowed, dir, ring]: ring = a Tracer's radar radius on screen
        enemies.push_back({x, y, r, e.kind, e.hp, e.maxHp, e.slow > 0 ? 1 : 0, e.dir, e.kind == kKindTracer ? vr(kTracerR, ww) : 0});
    }
    json sparks = json::array();   // ricochets off riot shields in the last 8 ticks: [x, y, age]
    for (const Spark& sp : s.sparks) {
        if (s.t - sp.t < 0 || s.t - sp.t > 8) continue;
        sparks.push_back({vx(sp.x, ox, ww), vy(sp.y, oy, ww, hh), s.t - sp.t});
    }
    out["sparks"] = sparks;
    json pings = json::array();
    for (const Ping& p : s.pings) {
        if (!p.alive) continue;
        pings.push_back({vx(p.x, ox, ww), vy(p.y, oy, ww, hh), vr(p.r, ww), p.style, p.dir, p.wep});
    }
    json drops = json::array();
    for (const Packet& p : s.packets) {
        if (!p.alive) continue;
        drops.push_back({vx(p.x, ox, ww), vy(p.y, oy, ww, hh)});
    }
    json loot = json::array();
    for (const Pickup& p : s.pickups) {
        if (!p.alive) continue;
        loot.push_back({vx(p.x, ox, ww), vy(p.y, oy, ww, hh), vr(kLootR, ww), p.kind, p.id});
    }
    json offered = json::array();
    if (s.choosing) {
        for (int i = 0; i < s.nOffer; i++) offered.push_back(s.offer[i]);
    }
    json ups = json::array();
    for (int i = 0; i < kUpgrades; i++) ups.push_back(s.up[i]);
    const bool camIsMe = (&cam == &s.me);
    out["me"] = nodePic(cam, ox, oy, ww, hh, s);
    if (s.duo) {
        const Node& other = camIsMe ? s.mate : s.me;
        out["mate"] = nodePic(other, ox, oy, ww, hh, s);
    }
    out["enemies"] = enemies;
    out["pings"] = pings;
    out["packets"] = drops;
    out["pickups"] = loot;
    out["t"] = s.t;
    out["tick"] = s.t;
    out["burst"] = {
        {"on", s.burst.life > 0},
        {"x", vx(s.burst.x, ox, ww)},
        {"y", vy(s.burst.y, oy, ww, hh)},
        {"r", vr(s.burst.r, ww)},
        {"life", s.burst.life},
        {"max", s.burst.max}
    };
    out["mesh"] = {
        {"on", s.meshWave.life > 0},
        {"x", vx(s.meshWave.x, ox, ww)},
        {"y", vy(s.meshWave.y, oy, ww, hh)},
        {"r", vr(s.meshWave.r, ww)},
        {"life", s.meshWave.life},
        {"max", s.meshWave.max},
        {"stacks", s.up[kUpMesh]}
    };
    out["xp"] = s.xp;
    out["need"] = s.need;
    out["level"] = s.level;
    out["speedBoost"] = s.speedBoost;
    out["triggerBoost"] = s.triggerBoost;
    out["wave"] = s.wave;
    out["packetsGot"] = s.packetsGot;
    out["hits"] = s.hits;
    out["kills"] = s.kills;
    out["score"] = s.score();
    out["choosing"] = s.choosing;
    // Duo: the 3-2-1 after a pick (seconds left, 0 = playing) and what was picked.
    out["resume"] = s.resumeIn > 0 ? (int)((s.resumeIn + kTickHz - 1) / kTickHz) : 0;
    out["picked"] = s.lastPick;
    out["offered"] = offered;
    out["upgrades"] = ups;
    out["seconds"] = s.aliveTicks / kTickHz;
    out["world"] = {
        {"x", vx(0, ox, ww)}, {"y", vy(0, oy, ww, hh)},
        {"s", vr(kWorld, ww)}, {"grid", vr(40 * kU, ww)}
    };
    out["over"] = s.dead;
    out["ok"] = true;
    out["duo"] = s.duo;
}

}
