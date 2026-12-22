// Slim rounded health bar centred on cx; a white strip shows recent damage draining away.
import QtQuick

Item {
    id: bar
    property real cx: 0
    property real frac: 1
    property real lag: 0
    property color col: "#34d399"
    property real w: 40
    x: cx - w / 2
    width: w; height: 4
    Rectangle { x: -1; y: -1; width: bar.w + 2; height: 6; radius: 3; color: "#bf0a0e12" }
    Rectangle { visible: bar.lag > bar.frac; width: bar.w * bar.lag; height: 4; radius: 2; color: "#d9ffffff" }
    Rectangle { visible: bar.frac > 0; width: Math.max(4, bar.w * bar.frac); height: 4; radius: 2; color: bar.col }
}
