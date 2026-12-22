// Dark translucent slate panel: the one surface every HUD piece and card sits on.
import QtQuick

Rectangle {
    property bool strong: false   // cards and overlays: a little more opaque
    property color accent: "transparent"
    color: strong ? "#e60b1015" : "#c70a0e12"
    radius: 12
    border.width: 1
    border.color: accent.a > 0 ? Qt.rgba(accent.r, accent.g, accent.b, 0.55) : "#26ffffff"
}
