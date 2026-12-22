# Privacy Park

*The last unmonitored square meter in the city.*

Grab dropped packets, keep moving so you don't get traced, and keep the infidels out of Privacy Park
for as long as you can.

Privacy Park is a top-down action game for [Logos Basecamp](https://docs.logos.co). Play it alone
for a high score, or bring a friend: two runners, one park, over Logos Delivery.

## How to play

| Key | What it does |
| --- | --- |
| **WASD** or arrows | move |
| **Mouse** | aim |
| **Space** or **Shift** | dash (you can't be hit for a moment, then it recharges) |
| **1**, **2**, **3** | pick an upgrade when you level up |
| **P** | pause |
| **R** or **Enter** | start again |

- **You fire on your own.** You start with a pistol; the mouse aims it.
- **Patrols come in waves** from the edges of the park:
  - **Beat Cops** walk straight at you in loose groups.
  - **Armoured cops** are slow and tough, and weave toward you.
  - **Riot Shield Units** are slow and heavy; a shot into the shield does only 40%, so hit them from the side or
    the back, or with a shield blast.
  - **Tracers** carry a radar. Inside the orange ring your Trace fades slower and climbs faster if you stop. Drop
    one for bonus packets and less Trace.
  - **Interceptors** are light and fast, and come in pairs from opposite edges to cut off circling.
  - A **SWAT Captain** leads every 5th wave. He calls Beat Cops in from all four edges, and always drops a shield
    or a dual gun when he goes down.
- **Drops** appear on the grass: a shotgun, a machine gun, dual guns, dual shotguns, a laser, dual lasers,
  and a **shield** that heals you and blasts everyone near you. Picking up the gun you already hold,
  or an **LV+**, makes it stronger.
- **Packets** are what the mesh leaves behind. Collect them to level up. Each level offers three upgrades:
  - **Relay**: faster, harder shots
  - **Onion Routing**: shots pierce, then split
  - **ZK Shield**: survive one more hit
  - **Mesh Burst**: every shot pulses damage around you
  - **Bandwidth Boost**: move faster, dash sooner
- **Trace** fills while you stand still. When it's full the patrols know where you are and speed up. Keep moving.
- **Score** comes from every hit and every takedown.

### Three ways to play

- **Play**: a high score run. When it ends, every Privacy Park that hears your score replays your whole run
  before putting it on the leaderboard, so nobody can fake one.
- **Claim Run**: collect enough packets to earn an RLN membership, the pass that lets you send
  messages on the Logos network. Your run is replayed and checked first.
- **Co-op**: one of you hosts a room and sends the four-letter code to the other, who joins with it. Both press
  **Ready**, and the run starts after a 3-2-1 countdown. If one of you goes down, the other keeps going,
  and can bring you back by standing next to you for 2 seconds (it costs them a life). If one game goes quiet,
  say its window is minimized, both games pause and pick up together after a 3-2-1.

## Install it in Basecamp

1. Open Basecamp, then **Package Manager → Manage Repositories**.
2. Add this link:

   ```
   https://raw.githubusercontent.com/uNexpectedR/PrivacyPark/main/logos-repo.json
   ```

3. In **Package Manager**, install **Privacy Park Core** first, then **Privacy Park**.
   The packages aren't signed yet, so Basecamp asks you to confirm: choose **Install anyway**.
4. Privacy Park appears in the sidebar.

For co-op, both players need the same version of Privacy Park.

## Build it yourself

You need [Nix](https://nixos.org/download) with flakes turned on, and Logos Basecamp 0.4.0 or later.

```bash
nix build './core#lgx-portable' --out-link result-core
nix build './ui#lgx-portable' --out-link result-ui
```

Then in Basecamp open **Package Manager → Install Local Package** and install the core package from
`result-core/` first, then the view package from `result-ui/`.

Nix only sees files that Git tracks, so run `git add` on new files before you build. The flakes are pinned
to `logos-module-builder` 0.4.0, as the
[module build guide](https://docs.logos.co/core/build-modules/build-and-run-a-logos-core-module.md) uses.
A development build of Basecamp installs `-dev` packages instead: build `'.#lgx'` in place of `'.#lgx-portable'`.

### Run the checks

```bash
core/test/run.sh
```

runs the rules and co-op tests without Qt or Basecamp: replays, scores, and two simulated players over a
slow, lossy network and under RLN limits.

```bash
scripts/check-game.sh
```

also builds the score checker for the web (WebAssembly) and confirms that it agrees with the native one.

## How it works

The game is split in two, the way gamekit games are:

- **The core** (`core/`, package `privacy_park_core`) holds the rules. They use whole numbers only and run 30
  times a second, so the same inputs always give the same game, on any computer. That is what lets
  another player replay your run to check a score. The core also keeps the record of your run, posts scores,
  and runs co-op.
- **The view** (`ui/`, package `privacy_park`) draws what the core sends and passes your keys back. It never
  decides anything about the game.

**Co-op** runs over a Logos Delivery room. Each player runs the whole game on their own machine and sends
only their key presses, grouped into small messages. When a partner's input arrives late, your game quietly
rewinds a few steps and replays them with it, so both screens end on the same game. Neither game runs far
ahead of the other: if a partner goes quiet for a few seconds, both wait. The sending rate stays within
Delivery's RLN limits.

| Folder | What's in it |
| --- | --- |
| `core/src/` | rules (`sim.cpp`), game setup and record (`game.cpp`), co-op (`duo.cpp`), what the view sees (`view.cpp`) |
| `core/gk/` | [gamekit](https://github.com/vpavlin/gamekit), the Logos game kit this game is built on (an unedited copy) |
| `core/src/rln_quota.cpp` | reads the RLN send budget so co-op stays under it |
| `core/test/` | rules and co-op tests |
| `ui/qml/` | the view: `Main.qml` plus its parts, and the art in `sprites/` |
| `verifier/`, `sdk/wasm/` | the score checker for the web, and its build |
| `catalog/`, `logos-repo.json` | the Basecamp package repository |

## Licence

MIT, see `LICENSE`. The Logos Arcade and Basecamp maintainers may build, mirror and redistribute the
Privacy Park packages (`privacy_park_core`, `privacy_park`).

The art in `ui/qml/sprites/` (the runner, the cops, the guns, the park) was made for Privacy Park and is
shared under the same licence.

`core/gk/` is an unedited copy of [gamekit](https://github.com/vpavlin/gamekit)'s SDK, Apache-2.0 or MIT
(its licence texts are in `core/gk-licenses/`).
