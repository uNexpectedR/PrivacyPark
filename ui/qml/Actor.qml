// One figure (player, partner or cop) as scene items: shadow, outline, body frame, held gun(s).
// Moves by x/y each frame; nothing is repainted. Feet sit at (fx, fy) in play-field pixels.
import QtQuick

Item {
    id: a
    property var game
    property real fx: 0
    property real fy: 0
    property real r: 10
    property int dir: 0
    property bool moving: false
    property int tick: 0
    property bool cop: false
    property int kind: 0
    property int aim: 0
    property int gun: -1
    property bool faceAim: false
    property string outline: ""
    readonly property real sh: cop ? Math.max(72, r * (kind === 2 ? 4.6 : (kind === 1 || kind === 5) ? 4.4 : 4.2)) : Math.max(90, r * 5.3)
    readonly property real sw: sh * 200 / 320
    readonly property bool aimLeft: ((aim & 255) > 64) && ((aim & 255) < 192)
    readonly property bool lookLeft: cop ? ((game.dirX[dir] || 0) < 0) : (faceAim ? aimLeft : (game.aimX < fx))
    readonly property int frame: moving ? (Math.floor(tick / 6) % 4) : 0
    readonly property string base: cop ? (kind === 1 ? "sprites/cop-armor" : kind === 2 ? "sprites/cop-shield" : kind === 3 ? "sprites/cop-tracer"
                                             : kind === 4 ? "sprites/cop-interceptor" : kind === 5 ? "sprites/cop-captain" : "sprites/cop") : "sprites/player"
    x: fx - sw / 2
    y: fy + r * 0.92 - sh
    width: sw; height: sh
    property string tag: ""   // co-op: the runner's name, over their head

    Text {
        visible: a.tag !== "" && !a.cop
        anchors.horizontalCenter: parent.horizontalCenter
        y: -30   // above the HP bar
        text: a.tag
        color: a.outline === "mate" ? "#9cc0ff" : "#8ff0e4"
        font.pixelSize: 12; font.bold: true
        style: Text.Outline; styleColor: "#c0000000"
    }

    Item {   // soft oval shadow at the feet
        x: a.sw / 2; y: a.sh - a.r * 0.92 + a.r * 0.9
        transform: Scale { yScale: 0.32 }
        Dot { rad: a.sw * 0.38; color: "#45000000" }   // a bit deeper, for depth on the turf
        Dot { rad: a.sw * 0.24; color: "#66000000" }
    }
    Item {   // the outline that marks you or your partner
        anchors.fill: parent
        visible: a.outline !== ""
        transform: Scale { origin.x: a.sw / 2; xScale: a.lookLeft ? -1 : 1 }
        Item {   // outline, walking
            visible: a.outline !== "" && a.moving
            anchors.fill: parent; clip: true
            Image { source: a.outline !== "" ? a.base + "-walk-outline-" + a.outline + ".png" : ""; x: -a.frame * a.sw; width: a.sw * 4; height: a.sh; smooth: true; mipmap: true; cache: true }
        }
        Image { visible: a.outline !== "" && !a.moving; anchors.fill: parent; source: a.outline !== "" ? a.base + "-outline-" + a.outline + ".png" : ""; smooth: true; mipmap: true; cache: true }
    }
    // A dual weapon's second gun, in the far hand: raised past the body, gun behind it, fist over the handle.
    HeldGun { visible: !a.cop && a.gun >= 0 && a.dual; hx: 0.70; hy: 0.49; fist: true }
    Item {
        anchors.fill: parent
        transform: Scale { origin.x: a.sw / 2; xScale: a.lookLeft ? -1 : 1 }
        Item {   // body, walking
            visible: a.moving
            anchors.fill: parent; clip: true
            Image { source: a.base + "-walk.png"; x: -a.frame * a.sw; width: a.sw * 4; height: a.sh; smooth: true; mipmap: true; cache: true }
        }
        Image { visible: !a.moving; anchors.fill: parent; source: a.base + ".png"; smooth: true; mipmap: true; cache: true }
    }
    // Held guns: handle in the fist, turned to the aim (pitch only), mirrored when aiming left.
    readonly property int cell: game.gunCell(gun)
    readonly property bool dual: game.gunDual(gun)
    readonly property var art: game.gunArt(cell)
    // sized to the figure, a touch larger than life so the gun reads at game scale
    readonly property real gw: sh * 1.2 * (cell === 0 ? 0.16 : cell === 1 ? 0.27 : cell === 2 ? 0.36 : cell === 3 ? 0.17
                                     : cell === 4 ? 0.36 : cell === 5 ? 0.36 : 0.2)
    readonly property real gh: gw * (art.sh / art.sw)
    readonly property real pitch: cop ? 0 : Math.atan2(game.aimY - fy, Math.max(1, Math.abs(game.aimX - fx))) * 180 / Math.PI
    // The near hand's gun, on top of the drawing's fist.
    HeldGun { visible: !a.cop && a.gun >= 0; hx: 0.661; hy: 0.5525 }

    // One gun with its handle at (hx, hy) of the frame, turned to the aim; with a fist drawn over the
    // handle when it is in the far hand (the drawing's own fist holds the near one).
    component HeldGun: Item {
        property real hx: 0
        property real hy: 0
        property bool fist: false
        x: a.sw / 2 + (a.lookLeft ? -1 : 1) * a.sw * (hx - 0.5)
        y: a.sh * hy
        transform: [ Rotation { angle: a.pitch }, Scale { xScale: a.lookLeft ? -1 : 1 } ]
        Image {
            source: "sprites/guns.png"
            sourceClipRect: Qt.rect(a.art.sx, a.art.sy, a.art.sw, a.art.sh)
            antialiasing: true   // smooth edges when turned to the aim
            x: -a.gw * a.art.gx; y: -a.gh * a.art.gy
            width: a.gw; height: a.gh
            smooth: true; mipmap: true; cache: true
        }
        Image {   // 88x88 in the 400x640 frame, the knuckles' centre at (48, 44)
            visible: parent.fist
            source: "sprites/player-fist.png"
            width: a.sw * 44 / 200; height: width
            x: -width * 24 / 44; y: -height * 22 / 44
            smooth: true; mipmap: true; cache: true
        }
    }
}
