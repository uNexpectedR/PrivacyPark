// A filled circle centred on (cx, cy) in its parent's coordinates.
import QtQuick

Rectangle {
    property real cx: 0
    property real cy: 0
    property real rad: 4
    x: cx - rad; y: cy - rad
    width: rad * 2; height: rad * 2
    radius: rad
}
