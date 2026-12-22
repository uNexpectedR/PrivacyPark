// Privacy Park view. The core (privacy_park_core) runs the rules, the record, the check and the claim;
// this file draws what the core sends about 30 times a second and sends the keys back.
//
// WASD / arrows move, the mouse aims, Space or Shift dashes. R / Enter restarts.

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Logos.Theme
import Logos.Controls

Item {
    id: root
    objectName: "privacyPark"   // lets test tools (basecamp-headless-kit) find the game
    width: 960
    height: 640
    focus: true

    function tok(v, fb) { return (v === undefined || v === null) ? fb : v }
    readonly property var pal: (typeof Theme !== "undefined" && Theme.palette) ? Theme.palette : ({})
    readonly property color cBg: tok(pal.background, "#143018")
    readonly property color cSurface: tok(pal.surface, "#101820")
    readonly property color cRaised: tok(pal.surfaceRaised, "#18222c")
    readonly property color cText: tok(pal.text, "#e8f4f2")
    readonly property color cSub: tok(pal.textSecondary, "#8aa4a8")
    readonly property color cFaint: tok(pal.textTertiary, "#5a7074")
    readonly property color cLine: tok(pal.borderHairline, "#1a2a38")
    readonly property color cAccent: tok(pal.primary, "#3ee0c0")
    readonly property color cOk: tok(pal.success, "#5fbf7f")
    readonly property color cBad: tok(pal.error, "#ef6f6c")
    readonly property color cPing: "#f2d36b"
    readonly property color cGrass: "#3d9a4a"
    readonly property color cGrassDark: "#2e7a38"
    readonly property color cGrassLite: "#54b05a"
    readonly property color cPacket: "#8cff6a"
    readonly property color cTrace: "#ff6b4a"
    readonly property color cSkin: "#c9a07a"
    readonly property color cGold: "#c9a227"
    readonly property color cHud: "#ffffff"
    // Tactical "privacy park" palette: muted turf, slate glass, signal accents.
    readonly property color cTurf: "#1e3322"
    readonly property color cVoid: "#203a1f"   // past the park's hedge: darker turf, still daylight
    readonly property color cCyan: "#3fe0d0"
    readonly property color cEmerald: "#34d399"
    readonly property color cAmber: "#ffb547"
    readonly property color cCrimson: "#ff4d5e"
    readonly property color cPolice: "#4d8bff"
    readonly property int kTraceMax: 80
    readonly property var upTint: ["#3fe0d0", "#ffb547", "#34d399", "#a3e635", "#4d8bff"]
    readonly property var upTag: ["FIRE RATE", "PIERCE", "+1 HIT", "AOE PULSE", "SPEED"]
    // What to tell a player mid-run (co-op room, partner down…); empty when nothing.
    readonly property string playNotice: {
        var f = root.fr
        if (!f || root.screen !== "play") return ""
        if (f.waiting) return f.status ? f.status : (f.hosting ? ("Room " + (f.room || root.duoRoom)) : ("Joining room " + (f.room || root.duoRoom) + "…"))
        return root.duoMode ? root.message : ""
    }
    readonly property var upName: ["Relay", "Onion Routing", "ZK Shield", "Mesh Burst", "Bandwidth Boost"]
    readonly property var upBlurb: [
        "Shots fire faster and hit harder.",
        "Shots pierce. At two stacks they split.",
        "Another hit before you drop.",
        "Each shot pulses damage around you.",
        "Move quicker. Dash comes back sooner."
    ]
    readonly property var wepName: ["Pistol", "Machine gun", "Shotgun", "Dual guns", "Dual shotguns", "Laser", "Dual lasers", "Dual MG"]
    readonly property var boostName: ["Speed", "Shield", "Dash", "Trigger"]
    readonly property var boostShort: ["Relay", "Onion", "ZK", "Mesh", "Band"]
    function gunCell(id) {
        if (id === 3) return 0
        if (id === 4) return 2
        if (id === 7) return 1
        if (id < 0 || id > 7) return 0
        return id
    }
    function gunDual(id) { return id === 3 || id === 4 || id === 6 || id === 7 }
    function gunArt(cell) {
        // Each gun's box in its 280x144 cell of guns.png, and the middle of its handle (gx, gy), which
        // sits in the fist.
        var base = cell * 280
        if (cell === 0) return { sx: base + 67, sy: 21, sw: 145, sh: 101, gx: 0.2, gy: 0.68 }
        if (cell === 1) return { sx: base + 28, sy: 17, sw: 224, sh: 110, gx: 0.46, gy: 0.7 }
        if (cell === 2) return { sx: base + 11, sy: 37, sw: 258, sh: 69, gx: 0.36, gy: 0.8 }
        if (cell === 3) return { sx: base + 63, sy: 10, sw: 154, sh: 124, gx: 0.16, gy: 0.75 }
        if (cell === 4) return { sx: base + 14, sy: 12, sw: 251, sh: 119, gx: 0.35, gy: 0.62 }
        if (cell === 5) return { sx: base + 13, sy: 22, sw: 254, sh: 100, gx: 0.3, gy: 0.72 }
        return { sx: base + 65, sy: 32, sw: 149, sh: 80, gx: 0.18, gy: 0.78 }
    }
    readonly property var dirX: [0, 0, 0.7, 1, 0.7, 0, -0.7, -1, -0.7]
    readonly property var dirY: [0, -1, -0.7, 0, 0.7, 1, 0.7, 0, -0.7]

    readonly property string coreName: "privacy_park_core"
    function _deliver(cb, raw) { if (cb) { try { cb(raw === undefined || raw === null ? "" : raw) } catch (e) { console.warn("privacy park view: " + e) } } }
    function callVia(method, args, cb) {
        if (typeof logos === "undefined" || logos === null || typeof logos.callModuleAsync !== "function") { Qt.callLater(function () { root._deliver(cb, "") }); return }
        try { logos.callModuleAsync(root.coreName, method, args || [], function (res) { root._deliver(cb, res) }, 30000) }
        catch (e) { Qt.callLater(function () { root._deliver(cb, "") }) }
    }
    function parse(raw) {
        var v = raw
        for (var i = 0; i < 3 && typeof v === "string"; i++) {
            var s = v.trim(); if (s === "") return null
            try { v = JSON.parse(s) } catch (e) { return null }
        }
        return (v && typeof v === "object") ? v : null
    }

    property string screen: "start"
    property string message: ""
    property var info: null
    property var fr: null
    property int inFlight: 0
    property var keys: ({})
    property bool dashKey: false
    property int pick: 0
    property var claim: ({ state: "", result: null })
    property bool claimable: false
    property bool paused: false
    property var scores: ({})
    property string nickname: ""
    property bool nameLoaded: false
    property var posted: ({ state: "", result: null })
    property bool endless: true
    property bool duoMode: false
    property bool duoReady: false   // we clicked Ready on the duo lobby screen
    readonly property bool duoLobby: root.screen === "play" && root.duoMode && root.fr !== null
                                     && (!!root.fr.lobby || (root.fr.countdown || 0) > 0)
    function toggleReady() { if (root.duoMode && root.fr && root.fr.lobby) root.duoReady = !root.duoReady }
    property string duoRoom: ""
    property bool onlineOpen: false   // the Online popup: host a room or type a code to join
    property bool afterDuo: false     // the end screen of a co-op run: back to the menu, not a solo game
    function mainMenu() { root.afterDuo = false; root.duoMode = false; root.screen = "start"; root.message = ""; root.fr = null; root.info = null }
    readonly property bool playing: root.screen === "play" || root.screen === "checking"
    readonly property bool activeNow: Qt.application.state === Qt.ApplicationActive && root.visible
    readonly property real xpFrac: {
        if (!root.fr || !root.fr.need) return 0
        var x = root.fr.xp || 0
        var n = root.fr.need
        if (x < 0) x = 0
        if (x > n) x = n
        return n > 0 ? x / n : 0
    }
    readonly property var boostChips: {
        var out = []
        if (!root.fr) return out
        var ups = root.fr.upgrades || []
        for (var i = 0; i < ups.length && i < root.boostShort.length; i++) {
            if (ups[i] > 0) out.push({ icon: i, name: root.boostShort[i] + " ×" + ups[i] })
        }
        if (root.fr.me && root.fr.me.shield > 0) out.push({ icon: 6, name: "Shield" })
        if ((root.fr.speedBoost || 0) > 0) out.push({ icon: 5, name: "Speed" })
        if ((root.fr.triggerBoost || 0) > 0) out.push({ icon: 7, name: "Trigger" })
        return out
    }
    readonly property int heldWep: (root.fr && root.fr.me && root.fr.me.wep) ? root.fr.me.wep : 0
    readonly property int heldWepLv: (root.fr && root.fr.me && root.fr.me.wepLv) ? root.fr.me.wepLv : 1

    // ---- View-only juice. Worked out by comparing one frame with the next; the core is untouched.
    // Positions are kept relative to the world origin so they stay put while the camera moves.
    property var fx: ({ pops: [], flashes: [], ghosts: [], lag: 1, mateLag: 1, edge: 0, dashMax: 1 })
    property real shake: 0
    property int fxRev: 0
    // Shared stand-ins for empty pool slots: the same object every frame, so hidden slots see
    // no change and their bindings stay asleep.
    readonly property var noEnemy: [0, 0, 10, 0, 0, 0, 0, 0, 0]
    readonly property var noShot: [0, 0, 4, 0, 0, 0]
    readonly property var noDrop: [0, 0, 0, 0, 0]
    readonly property var noBody: ({ x: 0, y: 0, r: 10, hp: 1, maxHp: 1, trace: 0 })   // bumped each frame: the board's effect pools re-read root.fx
    property real shakeX: 0
    property real shakeY: 0
    function fxStep(prev, f) {
        var fx = root.fx
        var wx = f.world ? f.world.x : 0, wy = f.world ? f.world.y : 0
        var pwx = prev && prev.world ? prev.world.x : wx, pwy = prev && prev.world ? prev.world.y : wy
        var i
        for (i = fx.pops.length - 1; i >= 0; i--) { fx.pops[i].life--; if (fx.pops[i].life <= 0) fx.pops.splice(i, 1) }
        for (i = fx.flashes.length - 1; i >= 0; i--) { fx.flashes[i].life--; if (fx.flashes[i].life <= 0) fx.flashes.splice(i, 1) }
        for (i = fx.ghosts.length - 1; i >= 0; i--) { fx.ghosts[i].life--; if (fx.ghosts[i].life <= 0) fx.ghosts.splice(i, 1) }
        if (fx.edge > 0) fx.edge = Math.max(0, fx.edge - 0.03)
        if (!prev || f.over) root.copD = []
        if (prev && !f.over) {
            // Cops: match each by index and nearness (and carry each one's glide); a drop in hp is a hit.
            var pe = prev.enemies || [], ne = f.enemies || [], matched = {}
            var sameTick = prev.t === f.t, oldD = root.copD, k = root.easeK, nd = []
            for (i = 0; i < ne.length; i++) {
                var e = ne[i], best = -1, bd = 1e9
                for (var j = 0; j < pe.length; j++) {
                    if (matched[j] || pe[j][3] !== e[3]) continue
                    var dx = (pe[j][0] - pwx) - (e[0] - wx), dy = (pe[j][1] - pwy) - (e[1] - wy), d = dx * dx + dy * dy
                    if (d < bd) { bd = d; best = j }
                }
                if (sameTick) nd.push(best >= 0 && bd === 0 && oldD[best] ? oldD[best] : null)
                else if (best >= 0 && bd < 40 * 40) {
                    var od = oldD[best]
                    nd.push([(pe[best][0] - pwx) - (e[0] - wx) + (od ? od[0] * k : 0), (pe[best][1] - pwy) - (e[1] - wy) + (od ? od[1] * k : 0)])
                } else nd.push(null)
                if (best >= 0 && bd < 40 * 40) {
                    matched[best] = true
                    var lost = pe[best][4] - e[4]
                    if (lost > 0) {
                        // one popup per cop: fresh hits add to it instead of stacking a trail
                        var ex = e[0] - wx, ey = e[1] - wy - e[2] * 4, merged = false
                        for (var q = 0; q < fx.pops.length; q++) {
                            var o = fx.pops[q]
                            if (o.big || root.fxRev - o.born > 8) continue
                            if (Math.abs(o.x - ex) < 18 && Math.abs(o.y - ey) < 18) {
                                o.sum += lost; o.text = "-" + o.sum; o.x = ex; o.y = ey; merged = true; break
                            }
                        }
                        if (!merged) fx.pops.push({ x: ex, y: ey, sum: lost, text: "-" + lost, col: "#f2f5f3", life: 18, max: 18, big: false, born: root.fxRev })
                    }
                }
            }
            root.copD = nd
            var kills = (f.kills || 0) - (prev.kills || 0)
            for (j = 0; j < pe.length && kills > 0; j++) {
                if (matched[j]) continue
                kills--
                fx.pops.push({ x: pe[j][0] - pwx, y: pe[j][1] - pwy - pe[j][2] * 4, text: "+" + Math.max(1, (f.score || 0) - (prev.score || 0)), col: root.cAmber, life: 26, max: 26, big: true })
            }
            // You: damage shakes the screen; the health bar drains with a short white lag.
            if (f.me && prev.me && (f.me.hp || 0) < (prev.me.hp || 0)) root.shake = Math.max(root.shake, 7)
            if (f.burst && f.burst.on && !(prev.burst && prev.burst.on)) root.shake = Math.max(root.shake, 9)
            if ((f.wave || 0) > (prev.wave || 0)) fx.edge = 1
            if (f.me && f.me.dash) fx.ghosts.push({ x: f.me.x - wx, y: f.me.y - wy, dir: f.me.dir || 0, aim: f.me.aim || 0, life: 7, max: 7 })
        }
        if (f.me) {
            var hf = Math.min(1, Math.max(0, (f.me.hp || 0) / Math.max(1, f.me.maxHp || 1)))
            fx.lag = hf > fx.lag ? hf : Math.max(hf, fx.lag - 0.04)
            if ((f.me.dashCd || 0) > fx.dashMax || !f.me.dashCd) fx.dashMax = Math.max(1, f.me.dashCd || fx.dashMax)
        }
        if (f.mate) {
            var mf = Math.min(1, Math.max(0, (f.mate.hp || 0) / Math.max(1, f.mate.maxHp || 1)))
            fx.mateLag = mf > fx.mateLag ? mf : Math.max(mf, fx.mateLag - 0.04)
        }
        if (root.shake > 0.3) {
            root.shakeX = (Math.random() - 0.5) * root.shake
            root.shakeY = (Math.random() - 0.5) * root.shake
            root.shake *= 0.72
        } else { root.shake = 0; root.shakeX = 0; root.shakeY = 0 }
        root.fxRev++
    }
    // Movement easing (view only): each new tick, the camera, the runners and the cops glide from
    // where they are drawn to where the tick puts them over one tick, refreshed with the screen.
    // ease holds what is still to glide in screen pixels (camera wx/wy, you mx/my, partner ax/ay);
    // copD[i] is the same for cop slot i. easeK runs 1 -> 0 across the tick.
    property var ease: ({ wx: 0, wy: 0, mx: 0, my: 0, ax: 0, ay: 0 })
    property var copD: []
    property real easeStart: 0
    property real easeK: 0
    readonly property real easeX: root.ease.wx * root.easeK
    readonly property real easeY: root.ease.wy * root.easeK
    function easeTo(prev, f) {
        const k = root.easeK
        const near = function (v) { return Math.abs(v) <= 120 ? v : 0 }   // a jump (new game, resize) snaps
        if (!prev || f.over || !f.world || !prev.world || (f.t !== undefined && prev.t !== undefined && f.t < prev.t)) {   // an ended game stands still
            root.ease = { wx: 0, wy: 0, mx: 0, my: 0, ax: 0, ay: 0 }; root.easeK = 0; return
        }
        if (f.t === prev.t) return   // the same tick again: keep gliding
        const e = root.ease
        const n = { wx: near(prev.world.x - f.world.x + e.wx * k), wy: near(prev.world.y - f.world.y + e.wy * k), mx: 0, my: 0, ax: 0, ay: 0 }
        if (prev.me && f.me) { n.mx = near(prev.me.x - f.me.x + e.mx * k); n.my = near(prev.me.y - f.me.y + e.my * k) }
        if (prev.mate && f.mate) { n.ax = near(prev.mate.x - f.mate.x + e.ax * k); n.ay = near(prev.mate.y - f.mate.y + e.ay * k) }
        root.ease = n
        root.easeStart = Date.now()
        root.easeK = 1
    }
    function fxReset() { root.fx = { pops: [], flashes: [], ghosts: [], lag: 1, mateLag: 1, edge: 0, dashMax: 1 }; root.ease = { wx: 0, wy: 0, mx: 0, my: 0, ax: 0, ay: 0 }; root.copD = []; root.easeK = 0; root.shake = 0; root.shakeX = 0; root.shakeY = 0 }

    function startGame(scored) {
        root.saveName()
        root.fxReset()
        root.afterDuo = false
        root.forceActiveFocus()
        if (root.duoMode) callVia("duoStop", [], null)
        if (root.info && !root.duoMode) callVia("abandon", [root.info.gameId], null)
        root.duoMode = false
        root.screen = "starting"; root.message = ""; root.fr = null
        root.claim = { state: "", result: null }
        root.endless = scored !== false
        root.posted = { state: "", result: null }; root.paused = false
        root.pick = 0; root.dashKey = false
        const opt = root.endless ? "{\"scored\":true}" : "{}"
        callVia("newGame", [opt], function (raw) {
            var r = root.parse(raw)
            if (!r || !r.ok) { root.screen = "start"; root.message = (r && r.error) || "privacy_park_core did not answer."; return }
            root.info = r
            root.endless = !!r.scored
            root.claimable = !!r.claimable
            root.screen = "play"
            root.forceActiveFocus()
        })
    }

    function startDuoHost() {
        root.saveName()
        root.fxReset()
        root.afterDuo = false
        root.forceActiveFocus()
        if (root.info && !root.duoMode) callVia("abandon", [root.info.gameId], null)
        callVia("duoStop", [], null)
        root.duoMode = true
        root.endless = true
        root.claimable = false
        root.screen = "starting"; root.message = ""; root.fr = null
        root.posted = { state: "", result: null }; root.paused = false
        root.pick = 0; root.dashKey = false
        root.duoReady = false
        root.duoRoom = ""
        callVia("duoHost", [JSON.stringify({ name: root.runnerName() })], function (raw) {
            var r = root.parse(raw)
            if (!r || !r.ok) { root.duoMode = false; root.screen = "start"; root.message = (r && r.error) || "could not host duo"; return }
            root.info = { gameId: "duo" }
            root.duoRoom = r.room || ""
            root.screen = "play"
            root.message = root.duoRoom ? ("Room " + root.duoRoom + ": waiting for your partner") : "Waiting for your partner"
            root.forceActiveFocus()
        })
    }

    function startDuoJoin() {
        root.saveName()
        root.fxReset()
        root.afterDuo = false
        root.forceActiveFocus()
        if (root.info && !root.duoMode) callVia("abandon", [root.info.gameId], null)
        callVia("duoStop", [], null)
        var room = (joinRoomField.text || "").trim().toUpperCase()
        root.duoRoom = room
        root.duoMode = true
        root.endless = true
        root.claimable = false
        root.screen = "starting"; root.message = ""; root.fr = null
        root.posted = { state: "", result: null }; root.paused = false
        root.pick = 0; root.dashKey = false
        root.duoReady = false
        callVia("duoJoin", [JSON.stringify({ room: room, name: root.runnerName() })], function (raw) {
            var r = root.parse(raw)
            if (!r || !r.ok) { root.duoMode = false; root.screen = "start"; root.message = (r && r.error) || "could not join duo"; return }
            root.info = { gameId: "duo" }
            root.duoRoom = r.room || room
            root.screen = "play"
            root.message = "Joining room " + root.duoRoom
            root.forceActiveFocus()
        })
    }

    function restartNow() {
        if (root.duoMode) { root.duoMode = false; callVia("duoStop", [], null); root.screen = "start"; root.message = ""; return }
        if (root.afterDuo) { root.mainMenu(); return }
        root.startGame(root.endless)
    }

    function giveUp() {
        if (!root.info || root.screen !== "play") return
        if (root.duoMode) {
            callVia("duoStop", [], null)
            root.duoMode = false
            root.afterDuo = true
            root.screen = "over"
            root.message = "You dropped the packets and ran."
            return
        }
        if (root.endless) {
            callVia("frame", [root.info.gameId, JSON.stringify({ giveUp: true })], null)
            return
        }
        callVia("abandon", [root.info.gameId], null)
        root.screen = "over"; root.message = "You dropped the packets and ran."
    }

    // The runner name typed on the start screen: saved (it is also the leaderboard name) and sent to
    // a co-op partner in the lobby.
    function runnerName() { return (titleName.text || "").trim() }
    function saveName() {
        const typed = root.runnerName()
        if (typed === root.nickname) return
        callVia("setNickname", [typed], function (rawName) {
            const n = root.parse(rawName)
            if (n && n.ok) { root.nickname = n.name; titleName.text = n.name; nameField.text = n.name }
        })
    }

    function publishScore() {
        if (!root.info) return
        root.posted = { state: "posting", result: null }
        root.forceActiveFocus()
        const gameId = root.info.gameId
        callVia("setNickname", [nameField.text], function (rawName) {
            const n = root.parse(rawName)
            if (n && n.ok) { root.nickname = n.name; nameField.text = n.name; titleName.text = n.name }
            callVia("postScore", [gameId], function (raw) {
                const r = root.parse(raw)
                root.posted = r && r.ok ? { state: "done", result: r } : { state: "failed", result: { error: r && r.error ? r.error : "privacy_park_core did not answer" } }
                root.pollBoard()
            })
        })
    }
    function pollBoard() {
        callVia("leaderboard", [], function (raw) {
            const r = root.parse(raw)
            if (r && r.ok) {
                root.scores = r
                if (r.nickname !== undefined && !root.nameLoaded) {
                    // The saved name, once: only into empty fields, never over what was typed meanwhile.
                    root.nameLoaded = true
                    if (titleName.text === "" && r.nickname) { root.nickname = r.nickname; titleName.text = r.nickname }
                    else if (titleName.text !== "") root.saveName()
                    if (nameField.text === "") nameField.text = titleName.text
                }
            }
        })
    }
    Timer {
        interval: 5000
        repeat: true
        triggeredOnStart: true
        onTriggered: root.pollBoard()
        running: root.activeNow && root.screen !== "play" && root.screen !== "checking"
    }

    property real aimX: 480
    property real aimY: 320

    function inputObj() {
        return {
            up: !!root.keys.up, down: !!root.keys.down, left: !!root.keys.left, right: !!root.keys.right,
            dash: root.dashKey, pick: root.pick, ready: root.duoReady,
            // the mouse in the tick's own screen coordinates (the drawn park may still be gliding)
            aimX: Math.round(root.aimX - root.easeX), aimY: Math.round(root.aimY - root.easeY),
            // where the runner stands on screen (the camera stops at the park's edge, so not always the middle)
            meX: (root.fr && root.fr.me) ? Math.round(root.fr.me.x) : Math.round(board.width / 2),
            meY: (root.fr && root.fr.me) ? Math.round(root.fr.me.y) : Math.round(board.height / 2),
            gameId: root.info ? root.info.gameId : "",
            w: Math.round(board.width), h: Math.round(board.height)
        }
    }

    function pump() {
        if (root.inFlight >= 1 || !root.info) return
        root.inFlight++
        const sentPick = root.pick
        const duo = root.duoMode
        const args = duo ? [JSON.stringify(root.inputObj())] : [root.info.gameId, JSON.stringify(root.inputObj())]
        callVia(duo ? "duoFrame" : "frame", args, function (raw) {
            root.inFlight = Math.max(0, root.inFlight - 1)
            if (sentPick && root.pick === sentPick) root.pick = 0
            var f = root.parse(raw)
            if (!f || !f.ok) return
            if (!duo && root.fr && f.tick <= root.fr.tick && !f.over) return
            if (f.tick !== undefined && f.tick !== root.tickSeen) root.seeTick(f.tick)
            const prev = root.fr
            const cont = prev && prev.t !== undefined && f.t !== undefined && f.t < prev.t ? null : prev
            root.fxStep(cont, f)
            root.easeTo(cont, f)
            root.fr = f
            if (duo && f.waiting) {
                var room = f.room || root.duoRoom
                root.message = f.status ? f.status : (f.starting ? ("Room " + room + " — starting…") : ("Room " + room))
            } else if (duo && f.down && !f.over) {
                root.message = ""   // the "You're out" banner says it
            } else if (duo && f.partnerLeft && !f.over) {
                root.message = "Your partner left the park. You're on your own."
            } else if (duo && f.partnerDown && !f.over) {
                root.message = (f.me && f.me.lives >= 2) ? "Your partner is down. Stand next to them for 2 s to bring them back."
                                                         : "Your partner is down. Get a second life to bring them back."
            } else if (duo && (root.message.indexOf("Room ") === 0 || root.message.indexOf("Joining") === 0
                               || root.message.indexOf("You're down") === 0 || root.message.indexOf("Your partner") === 0)) root.message = ""
            if (f.over && root.screen === "play") {
                if (duo) {
                    root.screen = "over"
                    root.message = "The patrol caught you both."
                    callVia("duoStop", [], null)
                    root.duoMode = false
                    root.afterDuo = true
                } else if (f.won || root.endless) root.screen = "checking"
                else { root.screen = "over"; root.message = f.why === "time" ? "The mesh went quiet: out of time." : "The patrol boxed you in." }
            }
            if (root.screen === "checking" && f.check && f.check.state === "done") {
                root.screen = f.check.result && f.check.result.ok ? (root.endless ? "scored" : "won") : "over"
                if (!(f.check.result && f.check.result.ok)) root.message = "The replay check refused this run: " + ((f.check.result && f.check.result.reason) || "no reason given")
            }
        })
    }
    // Frames follow the screen's refresh and the game's own tick rhythm: ask when the next tick is due
    // (and again each refresh until it has come), so every tick shows as soon as it exists and none is
    // skipped, with about one call per tick. tickBase is when tick 0 would have been, learned from the
    // earliest arrivals (a reply is never earlier than its tick); it creeps later slowly to follow clock
    // drift, and jumps when the game stood still (a pause, a level-up pick).
    property int tickSeen: -1
    property real tickBase: -1
    readonly property real tickMs: 1000 / ((root.info && root.info.tickHz) ? root.info.tickHz : 30)
    function seeTick(t) {
        const b = Date.now() - t * root.tickMs
        if (root.tickBase < 0 || t < root.tickSeen || b < root.tickBase || b - root.tickBase > root.tickMs) root.tickBase = b
        else root.tickBase += 0.1
        root.tickSeen = t
    }
    FrameAnimation {
        running: root.playing && root.activeNow && !root.paused
        onTriggered: {
            const now = Date.now()
            if (root.easeK > 0) root.easeK = Math.max(0, 1 - (now - root.easeStart) / root.tickMs)
            if (root.tickBase < 0 || now >= root.tickBase + (root.tickSeen + 1) * root.tickMs) root.pump()
        }
    }

    function setKey(k, down) {
        var n = null
        if (k === Qt.Key_Left || k === Qt.Key_A) n = "left"
        else if (k === Qt.Key_Right || k === Qt.Key_D) n = "right"
        else if (k === Qt.Key_Up || k === Qt.Key_W) n = "up"
        else if (k === Qt.Key_Down || k === Qt.Key_S) n = "down"
        if (!n) return false
        var c = Object.assign({}, root.keys); c[n] = down; root.keys = c
        return true
    }

    Keys.onPressed: function (e) {
        if (e.isAutoRepeat) { e.accepted = true; return }
        const k = e.key
        if (k === Qt.Key_Escape && root.onlineOpen) { root.onlineOpen = false; e.accepted = true; return }
        if (k === Qt.Key_Escape) { if (root.paused) root.paused = false; root.giveUp(); e.accepted = true; return }
        if ((k === Qt.Key_R || k === Qt.Key_Return || k === Qt.Key_Enter) && root.duoLobby) { root.toggleReady(); e.accepted = true; return }
        if (k === Qt.Key_P && root.screen === "play") { root.paused = !root.paused; e.accepted = true; return }
        if ((k === Qt.Key_R || k === Qt.Key_Return || k === Qt.Key_Enter) && (root.screen === "start" || root.screen === "over" || root.screen === "scored" || root.screen === "won" || root.screen === "checking")) {
            root.restartNow(); e.accepted = true; return
        }
        if (k === Qt.Key_1) { root.pick = 1; e.accepted = true; return }
        if (k === Qt.Key_2) { root.pick = 2; e.accepted = true; return }
        if (k === Qt.Key_3) { root.pick = 3; e.accepted = true; return }
        if (k === Qt.Key_Space || k === Qt.Key_Shift) { root.dashKey = true; e.accepted = true; return }
        if (root.setKey(k, true)) e.accepted = true
    }
    Keys.onReleased: function (e) {
        if (e.isAutoRepeat) return
        if (e.key === Qt.Key_Space || e.key === Qt.Key_Shift) { root.dashKey = false; return }
        root.setKey(e.key, false)
    }

    Rectangle { anchors.fill: parent; color: root.fr !== null ? root.cVoid : root.cBg }

    Item {
        id: playField
        anchors.fill: parent
        visible: root.fr !== null
        clip: true
        // The window stays put (and clips); only what is inside it shakes and glides, so no strip of
        // background opens at the far edge while you move.
        Item {
        id: glide
        anchors.fill: parent
        transform: [Translate { x: root.shakeX; y: root.shakeY }, Translate { x: root.easeX; y: root.easeY }]
        Image {
            id: grassFloor
            // World-sized tile sheet, translated with the camera. Size stays put so
            // Qt does not retile; walking moves x/y and the ground moves with you.
            x: (root.fr && root.fr.world) ? root.fr.world.x : 0
            y: (root.fr && root.fr.world) ? root.fr.world.y : 0
            width: (root.fr && root.fr.world && root.fr.world.s) ? root.fr.world.s : 1800
            height: width
            fillMode: Image.Tile
            source: "sprites/grass.png"
            cache: true
            smooth: true; mipmap: true
            asynchronous: false
        }
        Rectangle {   // mute the grass toward the tactical turf so actors pop
            x: grassFloor.x; y: grassFloor.y; width: grassFloor.width; height: grassFloor.height
            color: root.cTurf
            opacity: 0.5
        }
        ArenaLayer {
            x: grassFloor.x; y: grassFloor.y; width: grassFloor.width; height: grassFloor.height
            grid: (root.fr && root.fr.world && root.fr.world.grid) ? root.fr.world.grid : 40
        }
        Rectangle {   // the hedge around the park: where the runner stops. Moves with the camera, never repaints.
            readonly property real t: Math.max(14, grassFloor.width * 0.012)
            x: grassFloor.x - t; y: grassFloor.y - t
            width: grassFloor.width + 2 * t; height: width
            color: "transparent"
            border.width: t; border.color: "#1a3a1e"
            Rectangle {   // a sunlit top on the hedge
                x: parent.t * 0.25; y: x; width: parent.width - 2 * x; height: width
                color: "transparent"; border.width: Math.max(2, parent.t * 0.2); border.color: "#2f6a36"
            }
            Rectangle {   // the hedge's shade on the park side
                x: parent.t; y: x; width: parent.width - 2 * x; height: width
                color: "transparent"; border.width: Math.max(3, parent.t * 0.4); border.color: "#22000000"
            }
        }
        // The play board as scene items: everything moves by x/y each frame and nothing is
        // repainted wholesale. Pools are sized to the sim's caps so nothing is created mid-run.
        Item {
            id: board
            anchors.fill: parent
            readonly property var f: root.fr
            readonly property var world: (f && f.world) ? f.world : ({ x: 0, y: 0, s: width })
            readonly property int tick: f ? (f.t || 0) : 0
            readonly property int rev: root.fxRev
            readonly property real band: Math.max(26, world.s * 0.018)
            readonly property var fxs: (rev, root.fx)

            Rectangle {   // a wave enters: the park edge flashes police red and blue
                readonly property real edge: board.fxs.edge || 0
                visible: edge > 0
                x: board.world.x + board.band * 0.5; y: board.world.y + board.band * 0.5
                width: board.world.s - board.band; height: width
                color: "transparent"
                border.width: 4 + 6 * edge
                border.color: Math.floor(board.tick / 4) % 2 === 0 ? root.cPolice : root.cCrimson
                opacity: 0.7 * edge
            }
            Item {   // Mesh Burst blast
                id: burstFx
                readonly property var b: board.f ? board.f.burst : null
                readonly property real u: b ? Math.max(0, Math.min(1, 1 - b.life / (b.max > 0 ? b.max : 36))) : 0
                readonly property real rr: b ? Math.max(36, (b.r || 80) * (0.18 + 0.82 * (1 - (1 - u) * (1 - u)))) : 0
                readonly property real fade: Math.pow(1 - u, 1.25)
                visible: !!(b && b.on)
                x: b ? b.x + board.world.x : 0; y: b ? b.y + board.world.y : 0
                Dot { rad: burstFx.rr; color: "#ffd25a"; opacity: 0.22 * burstFx.fade }
                Dot { rad: burstFx.rr * 0.28; color: "#fff8d2"; opacity: 0.4 * burstFx.fade }
                Dot { rad: burstFx.rr * 0.92; color: "transparent"; border.width: 7; border.color: "#ffe27a"; opacity: 0.85 * burstFx.fade }
                Dot { rad: burstFx.rr * 0.55; color: "transparent"; border.width: 2.5; border.color: "#fff8d0"; opacity: 0.7 * burstFx.fade }
            }
            Repeater {   // packets
                model: 48
                delegate: Item {
                    required property int index
                    readonly property var d: (board.f && board.f.packets && index < board.f.packets.length) ? board.f.packets[index] : null
                    visible: d !== null
                    x: d ? d[0] : 0; y: d ? d[1] : 0
                    Dot { rad: 11; color: "#3834d399" }
                    Rectangle { x: -3.5; y: -3.5; width: 7; height: 7; rotation: 45; color: root.cEmerald }
                    Dot { cx: -1; cy: -1; rad: 1.2; color: "#eafff6" }
                }
            }
            Repeater {   // drops
                model: 12
                delegate: PickupBadge {
                    required property int index
                    readonly property var src: (board.f && board.f.pickups && index < board.f.pickups.length) ? board.f.pickups[index] : null
                    visible: src !== null
                    game: root; idx: index; tick: src ? board.tick : 0
                    drop: src || root.noDrop
                }
            }
            Repeater {   // cops
                model: 64
                delegate: Item {
                    id: copSlot
                    required property int index
                    readonly property var e: (board.f && board.f.enemies && index < board.f.enemies.length) ? board.f.enemies[index] : null
                    readonly property var q: e || root.noEnemy
                    readonly property var d: (e && index < root.copD.length) ? root.copD[index] : null
                    visible: e !== null
                    transform: Translate { x: copSlot.d ? copSlot.d[0] * root.easeK : 0; y: copSlot.d ? copSlot.d[1] * root.easeK : 0 }
                    Item {   // slowed: a frost ring at the feet
                        visible: copSlot.q[6] > 0
                        x: copSlot.q[0]; y: copSlot.q[1] + copSlot.q[2] * 0.9
                        transform: Scale { yScale: 0.34 }
                        Dot { rad: copSlot.q[2] * 1.5; color: "transparent"; border.width: 3; border.color: "#bf3fe0d0" }
                    }
                    Item {   // ground marks at the feet, by kind (flattened onto the grass)
                        x: copSlot.q[0]; y: copSlot.q[1] + copSlot.q[2] * 0.9
                        transform: Scale { yScale: 0.34 }
                        readonly property int kind: copSlot.q[3]
                        readonly property real rr: copSlot.q[2]
                        // Tracer: his radar range, faint orange, and a solid orange ring underfoot
                        Dot { visible: parent.kind === 3 && copSlot.q[8] > 0; rad: copSlot.q[8] || 1; color: "#12ff9a1f"; border.width: 2; border.color: "#66ff9a1f" }
                        Dot { visible: parent.kind === 3; rad: parent.rr * 1.5; color: "transparent"; border.width: 4; border.color: "#e6ff9a1f" }
                        // Interceptor: a blue targeting reticle, a ring with four ticks
                        Dot { visible: parent.kind === 4; rad: parent.rr * 1.6; color: "transparent"; border.width: 3; border.color: "#cc5fa8e8" }
                        Dot { visible: parent.kind === 4; rad: parent.rr * 0.9; color: "transparent"; border.width: 2; border.color: "#805fa8e8" }
                        Repeater {
                            model: parent.kind === 4 ? 4 : 0
                            delegate: Rectangle {
                                required property int index
                                readonly property real len: copSlot.q[2] * 0.9
                                width: (index % 2 === 0) ? len : 4; height: (index % 2 === 0) ? 4 : len * 2.4
                                color: "#cc5fa8e8"; radius: 2
                                x: index === 0 ? copSlot.q[2] * 1.3 : index === 2 ? -copSlot.q[2] * 1.3 - len : -2
                                y: index === 1 ? copSlot.q[2] * 1.3 : index === 3 ? -copSlot.q[2] * 1.3 - len * 2.4 : -2
                            }
                        }
                        // SWAT Captain: a soft cream spotlight and its ring
                        Dot { visible: parent.kind === 5; rad: parent.rr * 2.2; color: "#33fff2d0"; border.width: 0 }
                        Dot { visible: parent.kind === 5; rad: parent.rr * 1.8; color: "transparent"; border.width: 4; border.color: "#d9fff2d0" }
                        // Riot Shield: a green deflect aura, two layered rings
                        Dot { visible: parent.kind === 2; rad: parent.rr * 1.7; color: "#1444dd88"; border.width: 4; border.color: "#9944dd88" }
                        Dot { visible: parent.kind === 2; rad: parent.rr * 2.3; color: "transparent"; border.width: 3; border.color: "#4d44dd88" }
                    }
                    Actor {
                        id: copFig
                        game: root; cop: true
                        fx: copSlot.q[0]; fy: copSlot.q[1]; r: copSlot.q[2]
                        kind: copSlot.q[3]; dir: copSlot.q[7] || 0; aim: copSlot.q[7] || 0
                        moving: true; tick: copSlot.e ? board.tick + copSlot.index * 3 : 0; gun: -1
                    }
                    Item {   // kind marks over the figure: the Tracer marker, the Interceptor bars, the Trace alert
                        x: copFig.x; y: copFig.y; width: copFig.width; height: copFig.height
                        readonly property bool flip: copFig.lookLeft
                        // Tracer: an orange marker floating over him
                        Rectangle {
                            visible: copSlot.q[3] === 3
                            width: 12; height: 12; radius: 6; color: "#ff9a1f"
                            border.width: 3; border.color: "#55ff9a1f"
                            x: parent.width / 2 - 6; y: -16 - 2 * Math.abs(Math.sin(board.tick * 0.12))
                        }
                        // Interceptor: two blue status bars over his head
                        Repeater {
                            model: copSlot.q[3] === 4 ? 2 : 0
                            delegate: Rectangle {
                                required property int index
                                width: Math.max(24, parent.width * 0.42) * (index === 0 ? 1 : 0.8); height: 4; radius: 2
                                color: index === 0 ? "#4aa8ff" : "#2f7fd6"
                                border.width: 1; border.color: "#cc0b1a2a"
                                x: parent.width / 2 - Math.max(24, parent.width * 0.42) / 2; y: -18 + index * 6
                            }
                        }
                        // High Trace: every cop on screen knows where you are
                        Text {
                            visible: copSlot.q[3] !== 3 && root.fr && root.fr.me && (root.fr.me.trace || 0) >= root.kTraceMax * 0.75
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: -22
                            text: "!"; color: "#ffb020"; font.pixelSize: 18; font.bold: true
                            style: Text.Outline; styleColor: "#c0000000"
                            opacity: 0.55 + 0.45 * Math.abs(Math.sin(board.tick * 0.2))
                        }
                    }
                    SlimBar {
                        visible: copSlot.q[5] > 0 && (copSlot.q[4] < copSlot.q[5] || copSlot.q[3] === 5)
                        cx: copSlot.q[0]; y: copSlot.q[1] - copFig.sh + copSlot.q[2] * 0.25
                        w: Math.max(22, copSlot.q[2] * 2.2)
                        frac: copSlot.q[5] > 0 ? Math.max(0, copSlot.q[4] / copSlot.q[5]) : 0
                        col: root.cCrimson
                    }
                }
            }
            Item {   // partner down off screen: an arrow on the edge that points the way
                readonly property var m: board.f ? board.f.mate : null
                readonly property bool off: !!m && (m.x < 30 || m.y < 30 || m.x > board.width - 30 || m.y > board.height - 30)
                visible: !!(m && m.down && !m.away && off && board.f.me && !board.f.me.down)
                readonly property real cx: board.width / 2
                readonly property real cy: board.height / 2
                readonly property real ang: m ? Math.atan2(m.y - cy, m.x - cx) : 0
                readonly property real k: m ? Math.min((board.width / 2 - 60) / Math.max(1, Math.abs(Math.cos(ang))),
                                                     (board.height / 2 - 60) / Math.max(0.001, Math.abs(Math.sin(ang)))) : 0
                x: cx + Math.cos(ang) * k; y: cy + Math.sin(ang) * k
                Text {
                    anchors.centerIn: parent
                    text: "\u27A4"; color: root.cCyan; font.pixelSize: 30
                    rotation: parent.ang * 180 / Math.PI
                    opacity: 0.6 + 0.4 * Math.sin(board.tick * 0.25)
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter; y: 20
                    text: ((root.fr && root.fr.peerName) || "Partner") + " is down"
                    color: root.cCyan; font.pixelSize: 11; font.bold: true
                    style: Text.Outline; styleColor: "#c0000000"
                }
            }
            Repeater {   // shots
                model: 72
                delegate: Shot {
                    required property int index
                    readonly property var src: (board.f && board.f.pings && index < board.f.pings.length) ? board.f.pings[index] : null
                    visible: src !== null
                    g: src || root.noShot
                    pingCol: root.cPing
                }
            }
            Item {   // your partner
                id: mateFx
                readonly property var m: board.f ? board.f.mate : null
                transform: Translate { x: mateFx.m ? root.ease.ax * root.easeK - root.easeX : 0; y: mateFx.m ? root.ease.ay * root.easeK - root.easeY : 0 }   // solo: never updates
                readonly property var q: m || root.noBody
                readonly property real hf: Math.min(1, Math.max(0, q.hp || 0) / Math.max(1, q.maxHp || 1))
                readonly property real lag: board.fxs.mateLag === undefined ? 1 : board.fxs.mateLag
                visible: m !== null
                Actor {
                    id: mateFig
                    game: root; faceAim: true; outline: "mate"
                    fx: mateFx.q.x; fy: mateFx.q.y; r: mateFx.q.r
                    dir: mateFx.q.dir || 0; moving: !!mateFx.q.moving; tick: board.tick
                    aim: (mateFx.q.aim !== undefined && mateFx.q.aim !== null) ? mateFx.q.aim : 0
                    gun: mateFx.q.wep === undefined ? 0 : mateFx.q.wep
                    opacity: (mateFx.q.down || mateFx.q.away) ? 0.35 : 1
                    tag: (root.fr && root.fr.peerName) || "Partner"
                }
                SlimBar {
                    visible: !mateFx.q.away
                    cx: mateFx.q.x; y: mateFx.q.y - mateFig.sh + mateFx.q.r * 0.92 - 10
                    w: 40; frac: mateFx.hf; lag: mateFx.lag
                    col: mateFx.hf > 0.35 ? root.cEmerald : root.cCrimson
                }
                Column {   // partner out of lives: how to bring them back, and the 3 s filling up
                    visible: !!mateFx.q.down && !mateFx.q.away && !!board.f && !!board.f.me && !board.f.me.down
                    readonly property bool canGive: !!(board.f && board.f.me && board.f.me.lives >= 2)
                    x: mateFx.q.x - width / 2; y: mateFx.q.y + mateFx.q.r * 0.92 + 10
                    spacing: 3
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: parent.canGive ? "Stand here 2 s to revive (costs 1 life)" : "You need 2 lives to revive"
                        color: parent.canGive ? root.cCyan : root.cSub
                        font.pixelSize: 11; font.bold: true
                        style: Text.Outline; styleColor: "#c0000000"
                    }
                    SlimBar {
                        visible: (mateFx.q.revive || 0) > 0
                        cx: parent.width / 2
                        w: 60; frac: (mateFx.q.revive || 0) / Math.max(1, mateFx.q.reviveMax || 90); lag: frac
                        col: root.cCyan
                    }
                }
                Text {   // a small marker so you can find your partner
                    text: "\u25BC"; color: root.cPolice; font.pixelSize: 11
                    x: mateFx.q.x - width / 2; y: mateFx.q.y - mateFig.sh + mateFx.q.r * 0.92 - 44
                }
            }
            Item {   // you
                id: meFx
                readonly property var m: board.f ? board.f.me : null
                transform: Translate { x: root.ease.mx * root.easeK - root.easeX; y: root.ease.my * root.easeK - root.easeY }
                readonly property var q: m || root.noBody
                readonly property real psh: Math.max(90, q.r * 5.3)
                readonly property real psw: psh * 200 / 320
                readonly property real bodyCy: q.y - psh * 0.38
                readonly property real hf: Math.min(1, Math.max(0, q.hp || 0) / Math.max(1, q.maxHp || 1))
                readonly property real lag: board.fxs.lag === undefined ? 1 : board.fxs.lag
                readonly property int mesh: (board.f && board.f.mesh) ? (board.f.mesh.stacks || 0) : 0
                visible: m !== null
                Dot {   // Mesh Burst field
                    visible: meFx.mesh > 0
                    readonly property real breathe: 0.5 + 0.5 * Math.sin(board.tick * 0.035)
                    cx: meFx.q.x; cy: meFx.q.y
                    rad: meFx.q.r * (4.4 + 0.4 * meFx.mesh) + 5 * breathe
                    color: "transparent"; border.width: 1.5; border.color: "#a3e635"
                    opacity: 0.14 + 0.06 * breathe
                }
                Item {   // reticle at the feet, wrapped by the dash-cooldown arc
                    x: meFx.q.x; y: meFx.q.y + meFx.q.r * 0.9
                    transform: Scale { yScale: 0.36 }
                    ArcGauge {
                        readonly property real cd: meFx.q.dashCd ? 1 - Math.min(1, meFx.q.dashCd / Math.max(1, board.fxs.dashMax || 1)) : 1
                        rad: Math.round(meFx.psw * 0.42); frac: cd
                        col: cd >= 1 ? root.cCyan : root.cAmber; thick: 4.5
                        base: "#593fe0d0"; baseThick: 2.4; ticks: 4
                        x: -width / 2; y: -height / 2
                    }
                }
                Repeater {   // ricochets off riot shields: a short burst of white-gold sparks (a fixed pool, like the cops)
                    model: 8
                    delegate: Item {
                        id: spark
                        required property int index
                        readonly property var sp: (board.f && board.f.sparks && index < board.f.sparks.length) ? board.f.sparks[index] : null
                        readonly property real age: sp ? sp[2] : 0
                        visible: sp !== null
                        x: sp ? sp[0] : 0; y: sp ? sp[1] : 0   // screen pixels, like the cops
                        opacity: Math.max(0, 1 - age / 8)
                        Repeater {
                            model: 5
                            delegate: Rectangle {
                                required property int index
                                readonly property real ang: index * 72 + spark.age * 9
                                width: 3 + spark.age * 1.6; height: 2; radius: 1
                                color: index % 2 === 0 ? "#fff6d8" : "#ffc84a"
                                x: Math.cos(ang * Math.PI / 180) * (2 + spark.age * 1.4)
                                y: Math.sin(ang * Math.PI / 180) * (2 + spark.age * 1.4)
                                rotation: ang
                            }
                        }
                    }
                }
                Repeater {   // dash afterimages
                    model: 8
                    delegate: Actor {
                        required property int index
                        readonly property var gh: index < board.fxs.ghosts.length ? board.fxs.ghosts[index] : null
                        visible: gh !== null
                        game: root; r: meFx.q.r; moving: true; tick: gh ? board.tick : 0; gun: -1
                        fx: gh ? gh.x + board.world.x : 0; fy: gh ? gh.y + board.world.y : 0
                        dir: gh ? gh.dir : 0; aim: gh ? gh.aim : 0
                        opacity: gh ? 0.28 * gh.life / gh.max : 0
                    }
                }
                Actor {
                    id: meFig
                    game: root; outline: "me"
                    fx: meFx.q.x; fy: meFx.q.y; r: meFx.q.r
                    dir: meFx.q.dir || 0; moving: !!meFx.q.moving; tick: board.tick
                    aim: (meFx.q.aim !== undefined && meFx.q.aim !== null) ? meFx.q.aim : 0
                    gun: meFx.q.wep === undefined ? 0 : meFx.q.wep
                    opacity: meFx.q.down ? 0.35 : 1
                    tag: root.duoMode && root.fr && root.fr.myName ? root.fr.myName : ""
                }
                ShapeMark {   // shield pickup: a hex dome that breathes for its 2 s, fading out at the end
                    visible: (meFx.q.shield || 0) > 0
                    shape: "hex"; rad: Math.round(meFx.psh * 0.6); col: root.cCyan; lw: 1.8
                    x: meFx.q.x - width / 2; y: meFx.bodyCy - height / 2
                    scale: 1 + 3 * Math.sin(board.tick * 0.2) / Math.max(1, rad)
                    opacity: (0.6 + 0.25 * Math.sin(board.tick * 0.2)) * Math.min(1, (meFx.q.shield || 0) / 15)
                }
                Dot {   // hit grace: a white flicker
                    visible: !!meFx.q.iframes && Math.floor(board.tick / 2) % 2 === 0
                    cx: meFx.q.x; cy: meFx.bodyCy; rad: meFx.psh * 0.55
                    color: "transparent"; border.width: 2; border.color: "#b3ffffff"
                }
                SlimBar {
                    visible: true
                    cx: meFx.q.x; y: meFx.q.y - meFx.psh + meFx.q.r * 0.92 - 10
                    w: 44; frac: meFx.hf; lag: meFx.lag
                    col: meFx.hf > 0.35 ? root.cEmerald : root.cCrimson
                }
                ArcGauge {   // Trace: a thin arc that fills as it climbs
                    visible: (meFx.q.trace || 0) > 0
                    rad: Math.round(meFx.psh * 0.66); frac: (meFx.q.trace || 0) / root.kTraceMax
                    col: (meFx.q.trace || 0) > 40 ? root.cCrimson : root.cAmber; thick: 2
                    opacity: Math.min(0.75, 0.2 + (meFx.q.trace || 0) / 100)
                    x: meFx.q.x - width / 2; y: meFx.bodyCy - height / 2
                }
                Repeater {   // muzzle flash: shots that have only just left your gun
                    model: 72
                    delegate: Item {
                        required property int index
                        readonly property var s: (board.f && board.f.pings && index < board.f.pings.length) ? board.f.pings[index] : null
                        visible: s !== null && meFx.m !== null
                                 && (s[0] - meFx.q.x) * (s[0] - meFx.q.x) + (s[1] - meFx.bodyCy) * (s[1] - meFx.bodyCy) < 3600
                        x: s ? s[0] : 0; y: s ? s[1] : 0
                        Dot { rad: 14; color: "#ffb547"; opacity: 0.35 }
                        Dot { rad: 6; color: "#fff6d2"; opacity: 0.85 }
                    }
                }
            }
            Repeater {   // floating damage / score popups
                model: 24
                delegate: Text {
                    required property int index
                    readonly property var pp: index < board.fxs.pops.length ? board.fxs.pops[index] : null
                    readonly property real pa: pp ? pp.life / pp.max : 0
                    visible: pp !== null
                    text: pp ? pp.text : ""
                    color: pp ? pp.col : "white"
                    font.pixelSize: pp && pp.big ? 18 : 12
                    font.bold: true; font.family: "Menlo"
                    style: Text.Raised; styleColor: "#99000000"
                    x: pp ? pp.x + board.world.x - width / 2 : 0
                    y: pp ? pp.y + board.world.y - (1 - pa) * (pp.big ? 34 : 22) - height : 0
                    opacity: Math.min(1, pa * 1.6)
                }
            }
            ShapeMark {   // crosshair
                shape: "cross"; rad: 8; col: root.cCyan; lw: 1.5; opacity: 0.9
                x: root.aimX - root.easeX - width / 2; y: root.aimY - root.easeY - height / 2   // on the mouse, whatever the glide
            }
        }
        }
    }

    ArenaVignette { anchors.fill: parent; visible: root.fr !== null }

    MouseArea {
        anchors.fill: playField
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
        cursorShape: Qt.CrossCursor
        onPositionChanged: function (m) { root.aimX = m.x; root.aimY = m.y }
    }

    // ---- HUD: corner-anchored glass, never a full-width bar.
    Item {
        id: hud
        anchors.fill: parent
        visible: root.fr !== null && (root.screen === "play" || root.screen === "checking") && !root.duoLobby
        HudLoadout { game: root; anchors { left: parent.left; top: parent.top; margins: 18 } }
        HudProgress { game: root; anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 18 } }
        HudScore { game: root; anchors { right: parent.right; top: parent.top; margins: 18 } }
        TraceMeter { game: root; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 18 } }
        KeyHints { anchors { right: parent.right; bottom: parent.bottom; margins: 16 } }
    }

    // Online: host a room, or type the code to join one.
    Rectangle {
        visible: root.onlineOpen && root.screen === "start"
        z: 50   // above the title card (declared later)
        anchors.fill: parent
        color: "#e0040608"   // dim the menu behind well, so the popup leads
        MouseArea { anchors.fill: parent; onClicked: root.onlineOpen = false }
        NeonCard {
            anchors.centerIn: parent
            width: Math.min(440, parent.width - 40)
            height: onlineCol.implicitHeight + 2 * pad
            pad: 32
            MouseArea { anchors.fill: parent; anchors.margins: -32 }   // clicks inside stay inside
            ColumnLayout {
                id: onlineCol
                anchors { left: parent.left; right: parent.right; top: parent.top }
                spacing: 0
                Text { Layout.alignment: Qt.AlignHCenter; color: root.cText; font.pixelSize: 26; font.bold: true; text: "Two Runners" }
                Text {
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 8
                    color: root.cCyan; font.pixelSize: 11; font.bold: true; font.letterSpacing: 2.5
                    text: "CO-OP OVER LOGOS DELIVERY"
                }
                NeonButton {
                    Layout.fillWidth: true; Layout.topMargin: 26
                    primary: true
                    text: "Host a room"
                    onClicked: { root.onlineOpen = false; root.startDuoHost() }
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 22
                    color: root.cHud; font.pixelSize: 14
                    text: "or join your partner's room with its code"
                }
                LogosTextField {
                    id: joinRoomField
                    Layout.fillWidth: true; Layout.topMargin: 12
                    placeholderText: "Enter 4-letter code"
                    text: ""
                    textInput.maximumLength: 8
                    textInput.font.pixelSize: 22
                    textInput.onAccepted: if (joinRoomField.text.trim().length >= 4) { root.onlineOpen = false; root.startDuoJoin() }
                }
                RowLayout {
                    Layout.fillWidth: true; Layout.topMargin: 14; spacing: 12
                    NeonButton {
                        Layout.fillWidth: true
                        text: "Join"
                        enabled: joinRoomField.text.trim().length >= 4
                        onClicked: { root.onlineOpen = false; root.startDuoJoin() }
                    }
                    NeonButton {
                        Layout.fillWidth: true
                        text: "Cancel"
                        onClicked: root.onlineOpen = false
                    }
                }
            }
        }
    }

    // Duo ready screen: who is in, Ready, then 3-2-1 on the shared clock.
    Rectangle {
        visible: root.duoLobby
        anchors.fill: parent
        color: "#d0040608"
        MouseArea { anchors.fill: parent }   // the park behind is not playable yet
        NeonCard {
            anchors.centerIn: parent
            width: Math.min(480, parent.width - 40)
            height: lobbyCol.implicitHeight + 2 * pad
            pad: 32
            ColumnLayout {
                id: lobbyCol
                anchors { left: parent.left; right: parent.right; top: parent.top }
                spacing: 0
                readonly property int count: root.fr ? (root.fr.countdown || 0) : 0
                readonly property bool here: root.fr ? !!root.fr.peerHere : false
                readonly property bool host: root.fr ? !!root.fr.hosting : false
                readonly property string code: (root.fr && root.fr.room) || root.duoRoom
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    color: root.cHud; font.pixelSize: 14
                    text: lobbyCol.host && !lobbyCol.here ? "Room code: send it to your partner" : "Room"
                }
                RowLayout {   // the code, bright, and a one-click copy
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 6
                    spacing: 14
                    Item {
                        implicitWidth: codeText.implicitWidth; implicitHeight: codeText.implicitHeight
                        Repeater {   // a soft glow from faint copies (no shader)
                            model: [[-2, 0], [2, 0], [0, -2], [0, 2]]
                            delegate: Text {
                                required property var modelData
                                x: modelData[0]; y: modelData[1]
                                color: Qt.rgba(root.cCyan.r, root.cCyan.g, root.cCyan.b, 0.18)
                                font: codeText.font; text: codeText.text
                            }
                        }
                        Text {
                            id: codeText
                            color: "#8ff7ec"; font.pixelSize: 56; font.bold: true; font.letterSpacing: 10; font.family: "Menlo"
                            text: lobbyCol.code
                        }
                    }
                    NeonButton {
                        id: copyBtn
                        property bool copied: false
                        visible: lobbyCol.host && lobbyCol.code !== ""
                        implicitWidth: 96
                        text: copied ? "Copied!" : "Copy"
                        primary: copied
                        onClicked: { codeClip.text = lobbyCol.code; codeClip.selectAll(); codeClip.copy(); copied = true; copiedTimer.restart() }
                        Timer { id: copiedTimer; interval: 1500; onTriggered: copyBtn.copied = false }
                        TextInput { id: codeClip; visible: false; readOnly: true }   // the clipboard goes through this
                    }
                }
                Repeater {
                    model: 2
                    delegate: RowLayout {
                        required property int index
                        Layout.fillWidth: true; Layout.topMargin: index === 0 ? 22 : 10
                        readonly property bool mine: (index === 0) === lobbyCol.host
                        readonly property bool present: mine || lobbyCol.here
                        readonly property bool isReady: lobbyCol.count > 0 || (mine ? root.duoReady : (root.fr && !!root.fr.peerReady))
                        Text {
                            Layout.fillWidth: true
                            color: present ? root.cText : root.cSub; font.pixelSize: 16
                            text: (mine ? ((root.fr && root.fr.myName) || "You") : ((root.fr && root.fr.peerName) || (present ? "Your partner" : "Player " + (index + 1))))
                                + (index === 0 ? " (host)" : "") + (mine && root.fr && root.fr.myName ? " · you" : "")
                        }
                        Rectangle {   // waiting for a partner: a slow teal pulse, only on this screen
                            visible: !present
                            implicitWidth: 8; implicitHeight: 8; radius: 4; color: root.cCyan
                            SequentialAnimation on opacity {
                                running: !present && root.duoLobby
                                loops: Animation.Infinite
                                NumberAnimation { from: 1; to: 0.25; duration: 700; easing.type: Easing.InOutSine }
                                NumberAnimation { from: 0.25; to: 1; duration: 700; easing.type: Easing.InOutSine }
                            }
                        }
                        Text {
                            color: !present ? root.cCyan : (isReady ? root.cEmerald : root.cHud); font.pixelSize: 16; font.bold: isReady
                            text: !present ? "Waiting for partner…" : (isReady ? "Ready" : (mine ? "not ready" : "Partner connected — ready to run."))
                        }
                    }
                }
                Text {
                    visible: lobbyCol.count > 0
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 18
                    color: root.cAmber; font.pixelSize: 64; font.bold: true
                    text: lobbyCol.count > 3 ? "Get ready" : String(lobbyCol.count)
                }
                NeonButton {
                    visible: lobbyCol.count === 0
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 24
                    implicitWidth: 180
                    primary: !root.duoReady
                    text: root.duoReady ? "Not ready" : "Ready"
                    onClicked: { root.toggleReady(); root.forceActiveFocus() }
                }
                Text {
                    visible: lobbyCol.count === 0
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 12
                    color: root.cHud; font.pixelSize: 12
                    text: !lobbyCol.here ? (lobbyCol.host ? "Send your partner the room code. Enter = ready." : "Looking for the host… Enter = ready.")
                          : "The run starts when you are both ready. Enter = ready."
                }
                Text {
                    visible: lobbyCol.count === 0 && !!(root.fr && root.fr.net)
                    Layout.fillWidth: true; Layout.topMargin: 10
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    color: root.cFaint; font.pixelSize: 11
                    text: root.fr && root.fr.net ? root.fr.net : ""
                }
                NeonButton {
                    visible: lobbyCol.count === 0
                    Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 14
                    implicitWidth: 140
                    text: "Leave"
                    onClicked: root.restartNow()
                }
            }
        }
    }

    Rectangle {
        visible: root.paused && root.screen === "play"
        anchors.fill: parent
        color: "#a8060a0c"
        MouseArea { anchors.fill: parent; onClicked: root.paused = false }
        GlassPanel {
            anchors.centerIn: parent
            strong: true
            width: 300; height: pauseCol.implicitHeight + 40
            Column {
                id: pauseCol
                anchors.centerIn: parent
                spacing: 10
                Text { anchors.horizontalCenter: parent.horizontalCenter; color: root.cCyan; font.pixelSize: 11; font.bold: true; font.letterSpacing: 3; text: "PAUSED" }
                Text { anchors.horizontalCenter: parent.horizontalCenter; color: root.cText; font.pixelSize: 22; font.bold: true; text: "The park holds its breath." }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 6
                    KeyChip { label: "P"; anchors.verticalCenter: parent.verticalCenter }
                    Text { color: root.cSub; font.pixelSize: 12; text: "resume   "; anchors.verticalCenter: parent.verticalCenter }
                    KeyChip { label: "Esc"; anchors.verticalCenter: parent.verticalCenter }
                    Text { color: root.cSub; font.pixelSize: 12; text: "end run"; anchors.verticalCenter: parent.verticalCenter }
                }
            }
        }
        HudScore { game: root; expanded: true; anchors { right: parent.right; top: parent.top; margins: 14 } }
    }

    LevelUpCards {
        game: root
        anchors.fill: parent
        visible: !!(root.fr && root.fr.choosing && root.screen === "play")
    }

    // Co-op: after a pick the park stays frozen for a 3-2-1, the same ticks on both screens.
    Rectangle {
        anchors.fill: parent
        visible: !!(root.fr && root.fr.resume > 0 && root.screen === "play") && !waitCard.visible
        color: "#80060a0c"
        Column {
            anchors.centerIn: parent
            spacing: 6
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                color: root.cCyan; font.pixelSize: 12; font.bold: true; font.letterSpacing: 3
                text: root.fr && root.fr.picked >= 0 ? "UPGRADE: " + (root.upName[root.fr.picked] || "").toUpperCase() : ""
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                color: root.cText; font.pixelSize: 64; font.bold: true
                text: root.fr ? String(root.fr.resume) : ""
            }
        }
    }

    // Co-op: waiting for each other. A partner's game gone quiet (minimized, lost connection)
    // pauses both parks; when it's back both count 3-2-1 and go on from the same moment.
    Rectangle {
        id: waitCard
        readonly property string who: (root.fr && root.fr.peerName) || "your partner"
        readonly property int resumeIn: root.fr ? (root.fr.resumeIn || 0) : 0
        readonly property bool paused: !!(root.fr && root.fr.paused)
        readonly property bool theyWait: !!(root.fr && root.fr.partnerPaused)
        readonly property bool held: !!(root.fr && root.fr.held)
        visible: !!(root.duoMode && root.fr && !root.fr.over && root.screen === "play"
                    && (resumeIn > 0 || paused || theyWait || held))
        anchors.fill: parent
        color: "#99060a0c"
        MouseArea { anchors.fill: parent }
        Column {
            anchors.centerIn: parent
            spacing: 10
            width: Math.min(520, parent.width - 60)
            Text {
                width: parent.width; horizontalAlignment: Text.AlignHCenter
                color: waitCard.resumeIn > 0 ? root.cEmerald : root.cCyan
                font.pixelSize: 14; font.bold: true; font.letterSpacing: 3
                text: waitCard.resumeIn > 0 ? "GET READY"
                    : waitCard.paused ? "WAITING FOR " + waitCard.who.toUpperCase()
                    : waitCard.theyWait ? waitCard.who.toUpperCase() + " IS WAITING FOR YOU"
                    : "WAITING FOR " + waitCard.who.toUpperCase()
            }
            Text {
                visible: waitCard.resumeIn > 0
                anchors.horizontalCenter: parent.horizontalCenter
                color: root.cText; font.pixelSize: 64; font.bold: true
                text: String(waitCard.resumeIn)
            }
            Text {
                visible: waitCard.resumeIn === 0
                width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                color: root.cSub; font.pixelSize: 14
                text: waitCard.paused
                    ? "Their game went quiet (minimized, or the connection dropped). The park is paused for both of you."
                      + (root.fr && root.fr.pausedMs >= 10000 ? "  ·  " + Math.floor(root.fr.pausedMs / 1000) + " s" : "")
                    : waitCard.theyWait ? "Your game was away for a bit. Catching up, then you both go on together."
                    : "Their game is a little behind. Back in a moment."
            }
        }
    }

    // Co-op: you're out of lives. The park goes on; your partner can bring you back.
    Rectangle {
        readonly property var me: root.fr ? root.fr.me : null
        readonly property var mate: root.fr ? root.fr.mate : null
        readonly property string who: (root.fr && root.fr.peerName) || "Your partner"
        visible: !!(root.duoMode && me && me.down && !root.fr.over && root.screen === "play")
        anchors.horizontalCenter: parent.horizontalCenter
        y: 120
        width: outCol.implicitWidth + 40; height: outCol.implicitHeight + 24; radius: 12
        color: "#d90b1015"; border.width: 1; border.color: "#59ff5c8a"
        Column {
            id: outCol
            anchors.centerIn: parent
            spacing: 6
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "YOU'RE OUT"; color: "#ff5c8a"; font.pixelSize: 18; font.bold: true; font.letterSpacing: 3
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                color: root.cText; font.pixelSize: 13
                text: !parent.parent.mate || parent.parent.mate.down || parent.parent.mate.away ? "Watching the park."
                    : parent.parent.mate.lives >= 2 ? parent.parent.who + " can bring you back: 2 s next to you, one of their lives."
                    : "Watching " + parent.parent.who + ". They need 2 lives to bring you back."
            }
            SlimBar {
                visible: !!(parent.parent.me && (parent.parent.me.revive || 0) > 0)
                cx: parent.width / 2
                w: 160; frac: parent.parent.me ? (parent.parent.me.revive || 0) / Math.max(1, parent.parent.me.reviveMax || 90) : 0; lag: frac
                col: root.cCyan
            }
        }
    }

    Image {
        visible: root.screen === "start" || root.screen === "starting"
        anchors.fill: parent
        source: "sprites/grass.png"
        fillMode: Image.Tile
    }

    Rectangle {
        visible: root.screen !== "play"
        anchors.fill: parent
        color: root.screen === "start" || root.screen === "starting" ? "#b0060a0c" : "#b8060a0c"
        Repeater {   // neon glow: soft rings around the card, fading outward
            model: 14   // 1 px apart, so they blend into one glow instead of separate lines
            delegate: Rectangle {
                required property int index
                readonly property int m: index + 1
                readonly property real fade: 1 - m / 15
                x: cardBox.x - m; y: cardBox.y - m
                width: cardBox.width + 2 * m; height: cardBox.height + 2 * m
                radius: cardBox.radius + m
                color: "transparent"
                border.width: 1
                border.color: Qt.rgba(cardBox.neon.r, cardBox.neon.g, cardBox.neon.b, 0.26 * fade * fade)
            }
        }
        Rectangle {
            id: cardBox
            readonly property bool titleScreen: root.screen === "start" || root.screen === "starting"
            readonly property color neon: root.screen === "over" ? root.cCrimson : root.cCyan
            anchors.centerIn: parent
            width: Math.min(cardBox.titleScreen ? 880 : 720, parent.width - 40)
            height: card.implicitHeight + 52; radius: 18
            gradient: Gradient {   // dark glass: a touch lighter at the top
                GradientStop { position: 0.0; color: "#f30e171c" }
                GradientStop { position: 1.0; color: "#f305080b" }
            }
            border.color: Qt.rgba(neon.r, neon.g, neon.b, 0.9)
            border.width: 1.5
            Rectangle {   // signal stripe: a bright line along the top, fading before the corners
                anchors { top: parent.top; topMargin: 1; horizontalCenter: parent.horizontalCenter }
                width: parent.width - 2 * parent.radius; height: 2
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.2; color: cardBox.neon }
                    GradientStop { position: 0.8; color: cardBox.neon }
                    GradientStop { position: 1.0; color: "transparent" }
                }
            }
            Rectangle {   // a thin highlight just inside the border
                anchors.fill: parent
                anchors.margins: 2
                radius: parent.radius - 2
                color: "transparent"
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.05)
            }
            Item {   // laser beams across the card's empty dark areas, behind everything on it
                anchors.fill: parent
                anchors.margins: 2
                clip: true
                Repeater {
                    // x, y: where a beam starts (fractions of the card); len: its length; ang: degrees;
                    // a: brightness; c: 0 cyan, 1 blue
                    model: cardBox.titleScreen ? [
                        { x: 0.70, y: 1.04, len: 0.55, ang: -32, a: 0.55, c: 0 },
                        { x: 0.79, y: 1.06, len: 0.40, ang: -32, a: 0.30, c: 1 },
                        { x: 0.86, y: 0.98, len: 0.30, ang: -58, a: 0.22, c: 0 },
                        { x: -0.04, y: 0.30, len: 0.20, ang: -20, a: 0.28, c: 1 },
                        { x: -0.02, y: 1.00, len: 0.20, ang: -8, a: 0.38, c: 0 }
                    ] : [
                        { x: 0.66, y: 1.03, len: 0.36, ang: -9, a: 0.50, c: 0 },
                        { x: 0.76, y: 1.05, len: 0.28, ang: -11, a: 0.28, c: 1 },
                        { x: 0.62, y: 0.02, len: 0.45, ang: 14, a: 0.30, c: 1 },
                        { x: 0.74, y: -0.02, len: 0.30, ang: 22, a: 0.22, c: 0 }
                    ]
                    delegate: Item {
                        required property var modelData
                        readonly property color tint: modelData.c === 1 ? (root.screen === "over" ? "#ff7a8a" : "#4aa8ff") : cardBox.neon
                        x: modelData.x * cardBox.width; y: modelData.y * cardBox.height
                        width: modelData.len * cardBox.width; height: 10
                        transformOrigin: Item.Left
                        rotation: modelData.ang
                        Rectangle {   // the glow around the beam
                            anchors.fill: parent; radius: 5
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: "transparent" }
                                GradientStop { position: 0.5; color: Qt.rgba(tint.r, tint.g, tint.b, 0.12 * modelData.a) }
                                GradientStop { position: 1.0; color: "transparent" }
                            }
                        }
                        Rectangle {   // the beam
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width; height: 1.5
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: "transparent" }
                                GradientStop { position: 0.35; color: Qt.rgba(tint.r, tint.g, tint.b, modelData.a) }
                                GradientStop { position: 0.6; color: Qt.rgba(0.85, 1, 1, modelData.a) }
                                GradientStop { position: 1.0; color: "transparent" }
                            }
                        }
                    }
                }
            }
            ColumnLayout {
                id: card
                anchors { fill: parent; margins: 24 }
                spacing: 14
                RowLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 22
                    visible: cardBox.titleScreen
                    ColumnLayout {
                        id: titleCol
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: 0
                        Image {   // the game's logo (the app icon art)
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 104
                            Layout.preferredHeight: 104
                            source: "sprites/logo.png"
                            fillMode: Image.PreserveAspectFit
                            smooth: true; mipmap: true
                        }
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 16
                            color: root.cText
                            font.pixelSize: 36
                            font.bold: true
                            font.letterSpacing: 3
                            horizontalAlignment: Text.AlignHCenter
                            text: "PRIVACY PARK"
                        }
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 8
                            color: root.cCyan
                            font.pixelSize: 12
                            font.bold: true
                            font.letterSpacing: 2.5
                            horizontalAlignment: Text.AlignHCenter
                            text: "KEEP MOVING. KEEP THE MESH ALIVE."
                        }
                        Rectangle {   // a short neon rule under the tagline
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 14
                            Layout.preferredWidth: 120; Layout.preferredHeight: 1
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: "transparent" }
                                GradientStop { position: 0.5; color: Qt.rgba(0.25, 0.88, 0.82, 0.8) }
                                GradientStop { position: 1.0; color: "transparent" }
                            }
                        }
                        Text {   // the intro: narrower, taller lines, so it wraps into even lines
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 16
                            Layout.preferredWidth: Math.min(titleCol.width, 470)
                            color: root.cHud
                            font.pixelSize: 15
                            lineHeight: 1.4
                            wrapMode: Text.Wrap
                            horizontalAlignment: Text.AlignHCenter
                            textFormat: Text.StyledText
                            text: "Grab dropped packets, keep moving so you don't get traced, "
                                + "and keep the infidels out of Privacy Park for as long as you can."
                        }
                        Row {   // controls as keycaps
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 18
                            spacing: 8
                            KeyChip { label: "WASD"; size: 12; anchors.verticalCenter: parent.verticalCenter }
                            Text { color: root.cFaint; font.pixelSize: 12; text: "/"; anchors.verticalCenter: parent.verticalCenter }
                            KeyChip { label: "Arrows"; size: 12; anchors.verticalCenter: parent.verticalCenter }
                            Text { color: root.cSub; font.pixelSize: 13; text: "move"; anchors.verticalCenter: parent.verticalCenter }
                            Item { width: 8; height: 1 }
                            KeyChip { label: "Mouse"; size: 12; anchors.verticalCenter: parent.verticalCenter }
                            Text { color: root.cSub; font.pixelSize: 13; text: "aim"; anchors.verticalCenter: parent.verticalCenter }
                            Item { width: 8; height: 1 }
                            KeyChip { label: "Space"; size: 12; anchors.verticalCenter: parent.verticalCenter }
                            Text { color: root.cFaint; font.pixelSize: 12; text: "/"; anchors.verticalCenter: parent.verticalCenter }
                            KeyChip { label: "Shift"; size: 12; anchors.verticalCenter: parent.verticalCenter }
                            Text { color: root.cSub; font.pixelSize: 13; text: "dash"; anchors.verticalCenter: parent.verticalCenter }
                        }
                        Text {   // the rest of the hint
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 8
                            Layout.preferredWidth: Math.min(titleCol.width, 500)
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            textFormat: Text.StyledText
                            color: root.cSub
                            font.pixelSize: 13
                            text: "Duplicate guns or <b>LV+</b> upgrade yours. Stand still and your <b>Trace</b> rises."
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.maximumWidth: 400
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 24
                            spacing: 10
                            Text { color: root.cCyan; font.pixelSize: 14; font.bold: true; text: "Name" }
                            LogosTextField {
                                id: titleName
                                Layout.fillWidth: true
                                placeholderText: "your name, up to 24 characters"
                                textInput.maximumLength: 24
                                textInput.onEditingFinished: root.saveName()
                                textInput.onAccepted: { root.saveName(); root.forceActiveFocus() }
                            }
                        }
                    }
                    Rectangle {   // divider: a cyan line fading out at both ends
                        visible: root.width >= 620
                        Layout.preferredWidth: 1
                        Layout.fillHeight: true
                        Layout.alignment: Qt.AlignTop
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: "transparent" }
                            GradientStop { position: 0.25; color: Qt.rgba(0.25, 0.88, 0.82, 0.45) }
                            GradientStop { position: 0.75; color: Qt.rgba(0.25, 0.88, 0.82, 0.45) }
                            GradientStop { position: 1.0; color: "transparent" }
                        }
                    }
                    ColumnLayout {
                        visible: root.width >= 620
                        Layout.preferredWidth: 240
                        Layout.maximumWidth: 260
                        Layout.alignment: Qt.AlignTop
                        Layout.fillHeight: true
                        spacing: 6
                        LeaderboardList { game: root; limit: 8; Layout.fillWidth: true }
                    }
                }
                Rectangle {
                    visible: !cardBox.titleScreen
                    readonly property string kind: root.afterDuo ? "CO-OP RUN" : (root.endless ? "HIGH SCORE RUN" : "CLAIM RUN")
                    readonly property color tint: root.afterDuo ? root.cPolice : (root.endless ? root.cCyan : root.cAmber)
                    implicitWidth: runKind.implicitWidth + 16; implicitHeight: 22; radius: 11
                    color: Qt.rgba(tint.r, tint.g, tint.b, 0.16)
                    border.width: 1; border.color: tint
                    Text { id: runKind; anchors.centerIn: parent; color: parent.tint; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1.5; text: parent.kind }
                }
                ColumnLayout {   // a scored run: the score, big and glowing
                    visible: root.screen === "scored"
                    Layout.topMargin: 4
                    spacing: 0
                    Text { color: root.cSub; font.pixelSize: 11; font.bold: true; font.letterSpacing: 3; text: "SCORE" }
                    Item {   // the number with a glow made of faint copies around it (no shader: shows everywhere)
                        implicitWidth: scoreText.implicitWidth; implicitHeight: scoreText.implicitHeight
                        Repeater {
                            model: [[-2, 0], [2, 0], [0, -2], [0, 2], [-1.5, -1.5], [1.5, 1.5], [-1.5, 1.5], [1.5, -1.5]]
                            delegate: Text {
                                required property var modelData
                                x: modelData[0]; y: modelData[1]
                                color: Qt.rgba(root.cCyan.r, root.cCyan.g, root.cCyan.b, 0.16)
                                font: scoreText.font
                                text: scoreText.text
                            }
                        }
                        Text {
                            id: scoreText
                            color: root.cCyan
                            font.pixelSize: 60
                            font.bold: true
                            font.family: "Menlo"
                            text: root.fr ? String(root.fr.score) : ""
                        }
                    }
                }
                Text {
                    visible: !cardBox.titleScreen && root.screen !== "scored"
                    Layout.fillWidth: true
                    color: root.screen === "over" ? root.cCrimson : root.cText
                    font.pixelSize: 26
                    font.bold: true
                    wrapMode: Text.Wrap
                    text: root.screen === "scored" ? ("Score " + (root.fr ? root.fr.score : ""))
                        : root.screen === "won" ? "Delivered. The mesh lets you in."
                        : root.screen === "over" ? "Caught"
                        : root.screen === "checking" ? "Checking your run…"
                        : "Privacy Park"
                }
                Text {
                    Layout.fillWidth: true; color: root.cSub; font.pixelSize: 14; wrapMode: Text.Wrap
                    visible: root.screen === "checking"
                    text: "Replaying your " + (root.fr ? root.fr.seconds : 0) + " s run tick by tick and checking every proof of work."
                }
                Flow {   // the rest of the run, in pills: packets, time, level
                    Layout.fillWidth: true
                    spacing: 8
                    visible: (root.screen === "scored" || root.screen === "won" || root.screen === "over") && stats.length > 0
                    readonly property var r: root.fr && root.fr.check ? root.fr.check.result : null
                    readonly property var stats: {
                        const s = r && r.summary ? r.summary : null
                        const f = root.fr
                        const out = []
                        const packets = s ? s.packets : (f ? f.packetsGot : undefined)
                        const secs = s ? s.seconds : (f ? f.seconds : undefined)
                        const level = s ? s.level : (f ? f.level : undefined)
                        if (packets !== undefined) out.push({ v: String(packets), k: packets === 1 ? "packet" : "packets" })
                        if (secs) out.push({ v: secs < 60 ? secs + "s" : Math.floor(secs / 60) + ":" + String(secs % 60).padStart(2, "0"), k: "survived" })
                        if (level) out.push({ v: String(level), k: "level", first: true })
                        return out
                    }
                    Repeater {
                        model: parent.stats
                        delegate: Rectangle {
                            required property var modelData
                            implicitWidth: pillRow.implicitWidth + 20; implicitHeight: 26; radius: 13
                            color: Qt.rgba(cardBox.neon.r, cardBox.neon.g, cardBox.neon.b, 0.08)
                            border.width: 1; border.color: Qt.rgba(cardBox.neon.r, cardBox.neon.g, cardBox.neon.b, 0.35)
                            Row {
                                id: pillRow
                                anchors.centerIn: parent
                                spacing: 5
                                layoutDirection: modelData.first ? Qt.RightToLeft : Qt.LeftToRight   // "level 7", "12 packets"
                                Text { color: root.cText; font.pixelSize: 13; font.bold: true; font.family: "Menlo"; text: modelData.v; anchors.verticalCenter: parent.verticalCenter }
                                Text { color: root.cSub; font.pixelSize: 12; text: modelData.k; anchors.verticalCenter: parent.verticalCenter }
                            }
                        }
                    }
                }
                Text {
                    Layout.fillWidth: true; font.pixelSize: 14; wrapMode: Text.Wrap
                    visible: root.screen === "scored"
                    readonly property var p: root.posted
                    color: p.state === "done" ? root.cOk : p.state === "failed" ? root.cBad : root.cSub
                    text: p.state === "" ? "Save it to the leaderboard. Every Privacy Park that hears it replays your run before listing it."
                        : p.state === "posting" ? "Saving…"
                        : p.state === "done" ? "Saved to the leaderboard."
                        : ("Not saved: " + ((p.result && p.result.error) || "unknown error"))
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 10
                    visible: root.screen === "scored" && (root.posted.state === "" || root.posted.state === "failed")
                    Text { color: root.cSub; font.pixelSize: 14; text: "Your name" }
                    LogosTextField {
                        id: nameField
                        Layout.fillWidth: true
                        placeholderText: "up to 24 characters"
                        textInput.maximumLength: 24
                        textInput.onAccepted: root.publishScore()
                    }
                }
                Text {
                    Layout.fillWidth: true; color: root.cSub; font.pixelSize: 14; wrapMode: Text.Wrap
                    visible: root.message !== ""
                    text: root.message
                }
                Item {   // the buttons, centered (a Flow left-aligns its rows)
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    implicitHeight: btnFlow.implicitHeight
                Flow {
                    id: btnFlow
                    // All buttons as wide as the widest one; the row centered under the text column
                    // on the title screen (the leaderboard sits to its right), under the card otherwise.
                    readonly property real btnW: {
                        let w = 140
                        for (let i = 0; i < children.length; i++) {
                            const c = children[i]
                            if (c.visible && c.implicitWidth > w) w = c.implicitWidth
                        }
                        return Math.ceil(w)
                    }
                    readonly property int shown: {
                        let n = 0
                        for (let i = 0; i < children.length; i++) if (children[i].visible) n++
                        return n
                    }
                    readonly property real rowWidth: shown * btnW + Math.max(0, shown - 1) * spacing
                    readonly property real centerOn: (cardBox.titleScreen && titleCol.visible ? titleCol.width : parent.width) / 2
                    readonly property real room: cardBox.titleScreen && titleCol.visible ? titleCol.width : parent.width
                    width: Math.min(room, rowWidth + 1)   // narrower than the row: it wraps, never runs under the board
                    x: Math.max(0, Math.min(room - width, centerOn - width / 2))
                    spacing: 12
                    NeonButton {
                        neon: cardBox.neon
                        width: btnFlow.btnW
                        visible: root.screen === "scored" && (root.posted.state === "" || root.posted.state === "failed")
                        text: "Save run"
                        onClicked: root.publishScore()
                    }
                    NeonButton {
                        neon: cardBox.neon
                        width: btnFlow.btnW
                        visible: root.afterDuo && root.screen === "over"
                        text: "Menu"
                        onClicked: root.mainMenu()
                    }
                    NeonButton {
                        neon: cardBox.neon
                        width: btnFlow.btnW
                        primary: true
                        visible: root.afterDuo && root.screen === "over"
                        text: "Co-op"
                        onClicked: { root.mainMenu(); root.onlineOpen = true; joinRoomField.textInput.forceActiveFocus() }
                    }
                    NeonButton {
                        neon: cardBox.neon
                        width: btnFlow.btnW
                        visible: !(root.afterDuo && root.screen === "over")
                        text: root.screen === "starting" ? "Starting…" : (root.screen === "start" ? "Play" : "Play again")
                        primary: true   // Play / Play again: the main action on every card
                        enabled: root.screen !== "starting"
                        onClicked: root.startGame(true)
                    }
                    NeonButton {
                        neon: cardBox.neon
                        width: btnFlow.btnW
                        visible: !root.afterDuo && (root.screen === "start" || root.screen === "won" || root.screen === "scored")
                        text: "Claim Run"
                        enabled: root.screen !== "starting"
                        onClicked: root.startGame(false)
                    }
                    NeonButton {
                        neon: cardBox.neon
                        width: btnFlow.btnW
                        visible: root.screen === "start"
                        text: "Two Runners"
                        sub: "CO-OP"
                        enabled: root.screen !== "starting"
                        onClicked: { root.onlineOpen = true; joinRoomField.textInput.forceActiveFocus() }
                    }
                    NeonButton {   // a solo run's end: back to the title screen
                        neon: cardBox.neon
                        width: btnFlow.btnW
                        visible: !root.afterDuo && (root.screen === "over" || root.screen === "scored" || root.screen === "won")
                        text: "Menu"
                        onClicked: root.mainMenu()
                    }
                }
                }
                Row {
                    spacing: 6
                    visible: root.screen === "over" || root.screen === "scored" || root.screen === "won" || root.screen === "checking"
                    KeyChip { label: "R"; anchors.verticalCenter: parent.verticalCenter }
                    KeyChip { label: "Enter"; anchors.verticalCenter: parent.verticalCenter }
                    Text { color: root.cFaint; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter
                        text: root.afterDuo ? "back to the menu" : "restart now" }
                }
            }
        }
    }


}
