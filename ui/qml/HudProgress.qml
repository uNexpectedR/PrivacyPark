// Top-center: a razor-thin XP bar with LVL · xp/need · WAVE, the run's tally under it,
// and (in co-op) the room / partner notice.
import QtQuick

Column {
    id: top
    property var game
    readonly property var f: game ? game.fr : null
    spacing: 5
    width: 320
    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 10
        Text { color: top.game.cCyan; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5; text: "LVL " + (top.f ? top.f.level : 1) }
        Text { color: top.game.cSub; font.pixelSize: 11; font.family: "Menlo"; text: top.f ? ((top.f.xp || 0) + "/" + (top.f.need || 0)) : "" }
        Text { color: top.game.cSub; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.5; text: "WAVE " + (top.f ? top.f.wave : 1) }
    }
    Rectangle {
        width: parent.width; height: 4; radius: 2
        color: "#33ffffff"
        Rectangle {
            height: parent.height; radius: 2
            width: parent.width * (top.game ? top.game.xpFrac : 0)
            color: top.game.cCyan
            Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        }
    }
    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        color: top.game.cFaint; font.pixelSize: 10; font.family: "Menlo"
        text: top.f ? ((top.f.hits || 0) + " hits · " + (top.f.kills || 0) + " kills · " + (top.f.packetsGot || 0)
                       + (top.f.endless ? "" : "/" + top.f.goal) + " pkt · " + (top.f.seconds || 0) + "s") : ""
    }
    GlassPanel {
        readonly property string note: top.game ? top.game.playNotice : ""
        visible: note !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        width: noteText.implicitWidth + 24; height: 28; radius: 14
        accent: top.game.cAmber
        Text { id: noteText; anchors.centerIn: parent; color: top.game.cText; font.pixelSize: 12; text: parent.note }
    }
}
