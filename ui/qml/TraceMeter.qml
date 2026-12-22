// Bottom-center: Trace rises while you stand still. Hidden when it is zero, then an amber bar
// that turns red and pulses as it climbs. Replaces the warning text on the grass.
import QtQuick

GlassPanel {
    id: tm
    property var game
    readonly property real trace: (game && game.fr && game.fr.me) ? (game.fr.me.trace || 0) : 0
    readonly property real frac: Math.min(1, trace / game.kTraceMax)
    readonly property bool hot: frac > 0.5
    width: 260; height: 34; radius: 17
    opacity: trace > 0 ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 220 } }
    accent: hot ? game.cCrimson : game.cAmber
    Row {
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 10
        Text { anchors.verticalCenter: parent.verticalCenter; color: tm.hot ? tm.game.cCrimson : tm.game.cAmber; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1.5; text: "TRACE" }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 120; height: 5; radius: 3; color: "#26ffffff"
            Rectangle {
                height: parent.height; radius: 3
                width: parent.width * tm.frac
                color: Qt.rgba(1, 0.71 - 0.41 * tm.frac, 0.28 + 0.1 * tm.frac, 1)
            }
        }
        Text { anchors.verticalCenter: parent.verticalCenter; color: tm.game.cSub; font.pixelSize: 10; text: tm.hot ? "THEY SEE YOU, MOVE!" : "keep moving" }
    }
    SequentialAnimation on scale {
        running: tm.hot
        loops: Animation.Infinite
        NumberAnimation { to: 1.05; duration: 260; easing.type: Easing.OutQuad }
        NumberAnimation { to: 1.0; duration: 260; easing.type: Easing.InQuad }
        onRunningChanged: if (!running) tm.scale = 1
    }
}
