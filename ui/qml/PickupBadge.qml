// A drop on the grass: shadow, soft glow, dark badge, rotating dashed ring, icon, label.
// L = [x, y, r, type (0 weapon, 1 shield, 2 weapon-up, 3 med kit, 4 +1 life), id].
import QtQuick

Item {
    id: p
    property var game
    property var drop: [0, 0, 0, 0, 0]
    property int idx: 0
    property int tick: 0
    readonly property bool isWep: drop[3] === 0
    readonly property bool isUp: drop[3] === 2
    readonly property bool isShield: drop[3] === 1
    readonly property bool isHeal: drop[3] === 3
    readonly property bool isLife: drop[3] === 4
    readonly property int gid: isUp ? game.heldWep : (drop[4] || 0)
    readonly property color tint: isUp ? "#34d399" : isShield ? "#3fe0d0" : isHeal ? "#ff6b6b" : isLife ? "#ff5c8a" : gid === 5 ? "#5cf0ff" : gid === 6 ? "#d08cff"
                                  : (gid === 2 || gid === 4) ? "#ff9a3c" : (gid === 1 || gid === 7) ? "#ff5e5e" : gid === 3 ? "#dfe6ee" : "#ffb547"
    readonly property real rr: 27
    readonly property real bob: Math.sin(tick * 0.18 + idx) * 3
    x: drop[0]; y: drop[1]
    Item {   // ground shadow (does not bob)
        y: p.rr + 6
        transform: Scale { yScale: 0.3 }
        Dot { rad: p.rr * 0.8; color: "#4d000000" }
    }
    Item {
        y: p.bob
        Dot { rad: p.rr * 1.6; color: p.tint; opacity: 0.1 + 0.08 * (0.5 + 0.5 * Math.sin(p.tick * 0.25 + p.idx)) }
        Dot { rad: p.rr; color: "#d10a0e12"; border.width: 1.5; border.color: p.tint }
        ShapeMark {
            shape: "dashring"; rad: p.rr + 6; col: p.tint; lw: 2; opacity: 0.85
            x: -width / 2; y: -height / 2
            rotation: (p.tick * 0.06 + p.idx) * 180 / Math.PI
        }
        Repeater {   // gun icon (two small ones for duals)
            model: (p.isWep || p.isUp) ? (p.game.gunDual(p.gid) ? 2 : 1) : 0
            delegate: Image {
                required property int index
                readonly property var art: p.game.gunArt(p.game.gunCell(p.gid))
                readonly property bool two: p.game.gunDual(p.gid)
                readonly property real k: Math.min((two ? 21 : 37) / art.sw, 22 / art.sh)
                source: "sprites/guns.png"
                sourceClipRect: Qt.rect(art.sx, art.sy, art.sw, art.sh)
                width: art.sw * k; height: art.sh * k
                x: two ? (index === 0 ? -width - 1 : 1) : -width / 2
                y: -height / 2
                smooth: true; mipmap: true; cache: true
            }
        }
        Text { visible: p.isLife; anchors.centerIn: parent; text: "\u2665"; color: p.tint; font.pixelSize: 24; font.bold: true }
        ShapeMark { visible: p.isHeal; shape: "cross"; rad: p.rr * 0.5; col: p.tint; lw: 3; x: -width / 2; y: -height / 2 }
        ShapeMark { visible: p.isShield; shape: "hex"; rad: p.rr * 0.5; col: p.tint; lw: 2.5; x: -width / 2; y: -height / 2 }
        ShapeMark { visible: p.isUp; shape: "chevron"; rad: 7; col: p.tint; x: p.rr * 0.72 - width / 2; y: -p.rr * 0.72 - height / 2 }
        Rectangle {   // label pill
            readonly property string label: p.isUp ? "LV+" : p.isShield ? "Shield" : p.isHeal ? "Med kit" : p.isLife ? "+1 Life" : (p.game.wepName[p.gid] || "Gun")
            width: lab.implicitWidth + 14; height: 17; radius: 8.5
            x: -width / 2; y: p.rr + 9
            color: "#d10a0e12"
            Text { id: lab; anchors.centerIn: parent; text: parent.label; color: p.tint; font.pixelSize: 11; font.bold: true }
        }
    }
}
