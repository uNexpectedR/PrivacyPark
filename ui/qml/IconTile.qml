// One 32 px cell of sprites/hud-icons.png in a rounded tile, with an optional stack count.
// Cells: 0 Relay, 1 Onion Routing, 2 ZK Shield, 3 Mesh Burst, 4 Bandwidth Boost, 5 Speed, 6 Shield, 7 Trigger.
import QtQuick

Rectangle {
    id: tile
    property int icon: 0
    property int count: 0
    property color tint: "#3fe0d0"
    property int size: 28
    width: size; height: size; radius: Math.round(size / 4)
    color: Qt.rgba(tint.r, tint.g, tint.b, 0.14)
    border.width: 1
    border.color: Qt.rgba(tint.r, tint.g, tint.b, 0.5)
    Item {
        id: cell
        anchors.centerIn: parent
        width: tile.size - Math.round(tile.size / 3.5); height: width
        clip: true
        Image {
            source: "sprites/hud-icons.png"
            x: -tile.icon * cell.width
            width: cell.width * 8; height: cell.height
            smooth: true; mipmap: true
        }
    }
    Rectangle {
        visible: tile.count > 1
        anchors { right: parent.right; bottom: parent.bottom; rightMargin: -4; bottomMargin: -4 }
        width: 15; height: 15; radius: 8
        color: "#0b1015"; border.width: 1; border.color: tile.tint
        Text { anchors.centerIn: parent; text: tile.count; color: "#f2f5f3"; font.pixelSize: 9; font.bold: true }
    }
}
