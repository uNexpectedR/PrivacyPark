#pragma once
#include "sim.hpp"
#include "board.h"
#include <nlohmann/json.hpp>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace privacy_park {

// Four-letter room, no 0/O/1/I. Topic is /privacy-park-duo/<rules version>/<ROOM>/bin (4 parts, like gamekit's score topic).
std::string makeRoomCode();
std::string parseRoomCode(const std::string& raw);
std::string duoTopic(const std::string& room);

// Whole-Sim snapshot (every field, dead slots included, so slot reuse stays deterministic) plus
// the rng. Used for the resync message and for the state hash both peers compare.
std::vector<unsigned char> packSim(const Sim& s, const gk::Rng& r);
bool unpackSim(const unsigned char* p, size_t n, Sim& s, gk::Rng& r);
uint32_t simHash(const Sim& s, const gk::Rng& r);

// Co-op on one park map over a Logos Delivery room topic (Basecamp multiplayer). The room is
// built for up to kMaxSeats players; the rules hold kSimSeats (2) today.
//
// Every peer runs the WHOLE game locally: spawns, cop AI, auto-fire, loot, levels. It is the
// same deterministic integer Sim, seeded once by the host, ticking on a shared wall clock
// (30 Hz from an agreed start time), so it never waits on the network.
//
// Each player broadcasts only their own small messages straight to the room (no relay):
//   STEP  — my input changes of the last few seconds (redundant, so lost packets don't matter),
//           whether I'm down, and a hash of a tick everyone has all inputs for. ~30 bytes, on
//           change (max ~6/s) plus a slow heartbeat, so traffic grows only with who plays.
//   DEAD  — "I went down at tick T". Co-op: the others play on; the run ends when everyone is
//           down. Sim::reviveNode stands a downed player back up.
//   SNAP  — the host's full state at a final tick, only when a hash check fails.
//
// Other players are predicted from their last input. When their real inputs arrive the room
// rolls back to that tick and re-simulates to now (rollback netcode), so every peer converges
// on the same state. Delivery can be 0.4–3 s late, so the rollback window is ~6 s.
// Frames travel as text: Delivery can hand a payload back as a string, and bytes that are not
// UTF-8 get mangled on the way (0xff lost, others changed), which broke rooms whose random
// session id had such bytes. So a frame goes out as "P6" + base64url (no padding).
std::vector<unsigned char> duoWire(const std::vector<unsigned char>& frame);
bool duoUnwire(std::vector<unsigned char>& bytes);   // in place; false if not one of ours

class DuoRoom {
public:
    static constexpr int kMaxSeats = 2;     // co-op duo: wire and room
    static constexpr int kSimSeats = 2;     // players the rules hold (Sim::me, Sim::mate)
    static constexpr int kNoSeat = 255;
    static constexpr int kRing = 480;       // ticks kept for rollback (16 s: RLN allows a message every ~7 s)
    static constexpr int kWindow = 600;     // input history a STEP can repeat (20 s; only what is unacked)

    // The RLN send budget: {"rate", "remaining", "epoch", "epochSec"}, {} if unknown. May block: it is
    // only called off the network thread's own helper threads.
    using QuotaFn = std::function<nlohmann::json()>;
    explicit DuoRoom(std::function<std::unique_ptr<gk::ScoreTransport>()> makeNet, QuotaFn quota = {});
    ~DuoRoom();
    DuoRoom(const DuoRoom&) = delete;
    DuoRoom& operator=(const DuoRoom&) = delete;

    // bind: {"room"?: code, "players"?: 2..kSimSeats}
    nlohmann::json host(const nlohmann::json& bind);
    nlohmann::json join(const nlohmann::json& addr);
    nlohmann::json frame(const nlohmann::json& input);
    void stop();

    // Tests: a fake wall clock (ms), and peeks at the simulation.
    void setClock(std::function<int64_t()> clock) { clock_ = std::move(clock); }
    int64_t simTick() const { return cur_; }
    bool hashAt(int64_t tick, uint32_t& out) const;
    bool over() const { return over_; }
    int64_t remoteKnown() const;            // every other player's inputs are known up to here
    int resyncs() const { return resyncs_; }
    int rollbacks() const { return rollbacks_; }

private:
    struct Out { uint8_t kind; std::vector<unsigned char> bytes; };

    // Everything the network thread touches, shared with it: the room lets go of it at stop() and
    // never waits for the thread (a module call must return at once; a Delivery call can take seconds).
    struct Link {
        std::mutex mu;
        std::condition_variable cv;
        std::deque<std::vector<unsigned char>> inbox;
        std::deque<Out> outbox;
        bool stop = false;
        std::unique_ptr<gk::ScoreTransport> net;
        QuotaFn quota;
        std::string topic;
        int64_t since = 0;                   // Store reads go back to here (unix ms)
        std::atomic<bool> wantHistory{false};
        std::atomic<bool> historyBusy{false};
        // For the status line.
        bool up = false;
        std::string status = "starting", text = "starting Delivery";
        int peers = 0;
        int tried = 0, confirmed = 0, failed = 0;   // sends: tried, confirmed on the network, failed
        int got = 0, gotStore = 0;           // raw messages in on the room topic: live, from the Store
        std::string err, rln;
        bool adopted = false;                // another app started the node (its network, not ours)
        bool rlnOn = false;                  // sends carry RLN proofs: a small quota per epoch
        double perSec = 5.0;                 // what the send budget allows now (told to the partner)
        // The live RLN budget (read off the thread every few seconds): messages per epoch, left when
        // read, the epoch's length and when it was read (unix ms). quotaAt 0 = not known yet.
        int64_t qRate = 0, qLeft = 0, qEpochSec = 0, quotaAt = 0, sentSinceQuota = 0;
        int64_t ourEpoch = -1, ourSent = 0;   // our own sends in the current epoch (the 450 cap)
        std::atomic<bool> quotaBusy{false};
        std::function<int64_t()> clock;      // pacing clock (the room's: tests run on a fake one)
    };
    static void runLink(std::shared_ptr<Link> L);
    void startNet();
    void queue(uint8_t kind, std::vector<unsigned char> bytes);
    void drainInbox();
    void handlePacket(const unsigned char* p, int n);

    static std::string seedFor(uint32_t sid);
    void sendStep();
    void sendDead();
    void sendSnap();
    void sendResync();
    void sendBye();
    std::vector<unsigned char> header(uint8_t kind) const;

    void resetSeats();
    void idleSim();
    void beginRun(int64_t startWall);
    int64_t targetTick() const;
    int64_t holdBack(int64_t target, int64_t now);   // pause for a quiet partner, never run far ahead
    void simulateTo(int64_t target);
    void stepOnce();
    void store(int64_t t);
    void restore(int64_t t);
    void resimFrom(int64_t from);
    void seenBefore();   // where everyone is drawn now, before a correction (rollback or resync)
    void glideAfter();   // after it: cops and partner glide from there instead of jumping
    int inputAt(int seat, int64_t t) const;
    void mergeRemote(int seat, int64_t nowTick, int64_t joinTick, const std::vector<std::pair<int64_t, int>>& changes);
    void checkRemote(int fromSeat, int64_t finalTick, uint32_t hash);
    void sendLobby();
    void lobbyName(const unsigned char* p, int n, int at);
    void startTogether(int64_t startWall);
    void endRun(const char* why);
    void seatLeft(int seat);
    void checkDowns();
    void applySnap(int64_t tick, const unsigned char* p, size_t n);
    int64_t finalTick() const;
    const Node& nodeOf(int seat) const;
    Node& nodeOf(int seat);

    nlohmann::json picture(const nlohmann::json& input);
    int64_t nowMs() const;

    std::function<std::unique_ptr<gk::ScoreTransport>()> makeNet_;
    QuotaFn quota_;
    std::function<int64_t()> clock_;
    std::shared_ptr<Link> link_;
    // Where the partner was drawn minus where a late message put them (world units): faded out
    // over a few frames, so a correction glides instead of jumping. Drawing only, never the sim.
    double visDX_ = 0, visDY_ = 0;
    // The same for each cop (by slot): a rollback that moves a cop is shown as a glide, not a jump.
    double copDX_[kMaxEnemies] = {}, copDY_[kMaxEnemies] = {};
    int64_t seenX_[kMaxEnemies] = {}, seenY_[kMaxEnemies] = {}, seenHp_[kMaxEnemies] = {};
    int seenKind_[kMaxEnemies] = {};
    bool seenAlive_[kMaxEnemies] = {};
    size_t seenN_ = 0;
    int64_t seenMateX_ = 0, seenMateY_ = 0;
    int corrN_ = 0, corrBig_ = 0;   // partner corrections this run, and those over 24 world units
    int64_t corrMax_ = 0;
    int64_t lagSum_ = 0, lagN_ = 0, lagMax_ = 0;   // how old a partner's STEP is when it lands (ticks)
    std::string room_, topic_, seedHex_;
    bool hosting_ = false;
    bool linked_ = false;           // seated in a run (host: every seat filled; guest: HELLO)
    bool running_ = false;
    int seat_ = 0;
    int players_ = kSimSeats;
    int mapId_ = kMapPark;
    uint32_t sid_ = 0;              // session id (host's), on every packet after JOIN
    bool awaitingSnap_ = false;     // guest: found the host, waiting for the SNAP to step in at
    bool inLobby_ = false;          // both in the room, before the run (ready screen)
    bool ready_ = false;            // we clicked Ready
    bool peerHere_ = false;         // the other player is in the lobby
    bool peerReady_ = false;
    std::string myName_, peerName_;   // runner names, swapped in the lobby ("" = none given)
    int64_t lastLobbyMs_ = -100000;
    int64_t startWall_ = 0;
    int64_t createdWall_ = 0;       // when this room was hosted / joined
    int64_t clockShiftMs_ = 0;      // moved forward when a player is seen ahead of us
    int heard_ = 0;                 // packets from other players

    gk::Rng rng_;
    Sim sim_;                       // state at time cur_ (before tick cur_ runs)
    int64_t cur_ = 0;
    Sim ring_[kRing];
    gk::Rng ringRng_[kRing];
    int64_t ringTick_[kRing];
    uint16_t used_[kRing][kMaxSeats];   // the input each seat was simulated with

    // Per seat. changes_[seat_] is our own (authoritative); the rest come from STEPs.
    std::map<int64_t, int> changes_[kMaxSeats];
    int64_t known_[kMaxSeats];      // that seat's inputs are known for every tick <= this
    bool left_[kMaxSeats];
    bool saysDown_[kMaxSeats];      // that player says they're down (DEAD / STEP flag)
    int64_t downTime_[kMaxSeats];
    int64_t ackFrom_[kMaxSeats];    // that player has our inputs up to here (from their STEP)
    int64_t seenMs_[kMaxSeats];
    // Waiting for each other. A partner quiet for a while (minimized, lost link) pauses both games;
    // when they are heard again both count 3-2-1 and go on from the same tick.
    int64_t heardMs_[kMaxSeats] = {};      // when anything of theirs last arrived, once a STEP has (0: never)
    int64_t stepMs_[kMaxSeats] = {};       // when their last STEP arrived (for the usual gap)
    int64_t theirTime_[kMaxSeats] = {-1, -1};    // the newest time a STEP of theirs carried
    int64_t theirTimeMs_[kMaxSeats] = {};  // when it arrived
    double gapMs_[kMaxSeats] = {1000, 1000};         // how far apart their STEPs arrive (average)
    int theirHold_[kMaxSeats] = {-1, -1};   // -1 playing, 0 waiting for us, n > 0 counting down (n x 100 ms)
    int64_t theirGapMs_[kMaxSeats] = {};   // how often they say they can send now
    int64_t pausedSince_ = 0;         // we wait for a quiet partner since
    int64_t resumeAt_ = 0;            // 3-2-1 until
    int64_t heldSince_ = 0;           // held back (any reason) since
    int pendingPick_ = 0;             // a card picked in a frame that stepped no tick: kept for the next one
    int64_t joinTick_[kMaxSeats];   // the tick each seat stepped in (-1: away, not in yet)

    int lastAim_ = 0;
    int liveIn_ = 0;
    int64_t localHigh_ = -1;        // our inputs are decided for every tick <= this
    int64_t lastSentIn_ = -1;
    int64_t lastStepMs_ = 0;
    int64_t lastSnapMs_ = -100000;
    int64_t lastResyncMs_ = -100000;
    int deadSends_ = 0;
    int64_t lastDeadMs_ = 0;

    bool over_ = false;
    int64_t downTick_ = -1;         // when we went down (-1: standing)
    std::string why_;
    int resyncs_ = 0;
    int rollbacks_ = 0;
    std::string syncText_ = "ok";

};

}
