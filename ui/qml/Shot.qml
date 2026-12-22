// One shot ("ping"), drawn along +x and rotated to its heading. Each weapon has its own shape.
import QtQuick

Item {
    id: s
    property var g: [0, 0, 4, 0, 0, 0]
    property color pingCol: "#ffd25a"
    readonly property int wep: (g.length > 5) ? g[5] : ((g[3] === 1) ? 5 : 0)
    readonly property real pr: Math.max(3, g[2] || 4)
    x: g[0]; y: g[1]
    rotation: ((g[4] || 0) & 255) * 360 / 256
    function seg(from, to, th) { return { x: from, w: to - from, h: th } }
    // laser and dual laser: glow, core, white tip
    Repeater {
        model: (s.wep === 5 || s.wep === 6) ? 3 : 0
        delegate: Rectangle {
            required property int index
            readonly property bool dl: s.wep === 6
            readonly property real back: dl ? 26 : 22
            readonly property real front: dl ? 34 : 28
            readonly property real th: index === 0 ? (dl ? 11 : 9) : index === 1 ? (dl ? 5.5 : 4.5) : 1.8
            x: -back; y: -th / 2; width: back + front; height: th; radius: th / 2
            opacity: index === 0 ? 0.4 : 1
            color: index === 0 ? (dl ? "#c45cff" : "#148a9a") : index === 1 ? (dl ? "#ffa8ff" : "#5cf0ff") : (dl ? "#fff0ff" : "#e8ffff")
        }
    }
    // machine guns
    Item {
        visible: s.wep === 1 || s.wep === 7
        Rectangle { x: -26; y: -1.1; width: 36; height: 2.2; radius: 1.1; color: "#d9ff7828" }
        Dot { rad: Math.max(2.4, s.pr * 0.55); color: "#ff7a28" }
        Dot { rad: 1.4; color: "#ffe0b0" }
    }
    // shotguns
    Item {
        visible: s.wep === 2 || s.wep === 4
        Dot { rad: Math.max(10, s.pr * 2.2); color: s.wep === 4 ? "#73ffaa50" : "#66ff8c32" }
        Dot { rad: Math.max(6, s.pr * 1.35); color: s.wep === 4 ? "#d08040" : "#c45a18" }
        Dot { cx: -1.5; cy: -1.5; rad: Math.max(2, s.pr * 0.4); color: "#ffe8c0" }
    }
    // dual pistols
    Item {
        visible: s.wep === 3
        Rectangle { x: -16; y: -1.2; width: 24; height: 2.4; radius: 1.2; color: "#bfdce6ff" }
        Dot { rad: Math.max(3.5, s.pr * 0.85); color: "#d8e4ff" }
        Dot { rad: 1.6; color: "#ffffff" }
    }
    // pistol
    Item {
        visible: s.wep === 0
        Rectangle { x: -18; y: -1.7; width: 24; height: 3.4; radius: 1.7; color: "#b3ffd25a" }
        Dot { rad: Math.max(6, s.pr * 1.5); color: "#80ffd250" }
        Dot { rad: Math.max(4, s.pr); color: s.pingCol }
        Dot { rad: Math.max(2, s.pr * 0.4); color: "#fff6c8" }
    }
}
