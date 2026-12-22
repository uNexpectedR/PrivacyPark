// A keycap: "WASD", "Space", "1".
import QtQuick

Rectangle {
    property alias label: t.text
    property color tint: "#f2f5f3"
    property int size: 11
    implicitWidth: Math.max(t.implicitWidth + 12, height)
    implicitHeight: size + 9
    width: implicitWidth; height: implicitHeight
    radius: 4
    color: "#1affffff"
    border.width: 1
    border.color: "#40ffffff"
    Text {
        id: t
        anchors.centerIn: parent
        color: parent.tint
        font.pixelSize: parent.size
        font.bold: true
        font.family: "Menlo"
    }
}
