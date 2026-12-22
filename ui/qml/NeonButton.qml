// The menu and end-card button. primary: solid neon (the one action the card is about);
// otherwise dark with a neon edge. Hover, press and keyboard focus like any button:
// Tab reaches it, Space or Enter presses it.
import QtQuick

Rectangle {
    id: b
    property string text: ""
    property string sub: ""                // a small second line under the label (e.g. "Co-op")
    property bool primary: false
    property color neon: "#3fe0d0"
    property color ink: "#04121a"          // label on a primary button
    property color label: "#e8f4f2"        // label on the others
    signal clicked()

    readonly property bool down: mouse.pressed || keyDown
    property bool keyDown: false
    readonly property bool lit: mouse.containsMouse || activeFocus

    implicitWidth: Math.max(110, labelText.implicitWidth + 28)
    implicitHeight: 44
    radius: 22
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.45

    color: primary
        ? (down ? Qt.darker(neon, 1.25) : lit ? Qt.lighter(neon, 1.12) : neon)
        : (down ? "#0f1a1f" : lit ? "#16252b" : "#111a1f")
    border.width: primary ? 0 : 1
    border.color: Qt.rgba(neon.r, neon.g, neon.b, lit ? 0.75 : 0.32)

    Rectangle {   // a soft glow around a primary button
        visible: b.primary
        anchors.fill: parent
        anchors.margins: -4
        radius: b.radius + 4
        color: "transparent"
        border.width: 4
        border.color: Qt.rgba(b.neon.r, b.neon.g, b.neon.b, b.lit ? 0.28 : 0.16)
        z: -1
    }

    Text {
        id: labelText
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: b.sub !== "" ? -6 : 0
        width: Math.min(implicitWidth, b.width - 24)
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        text: b.text
        color: b.primary ? b.ink : b.label
        font.pixelSize: 12
        font.bold: b.primary
        font.letterSpacing: b.primary ? 0.3 : 0
    }

    Text {
        visible: b.sub !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: labelText.bottom; anchors.topMargin: 1
        text: b.sub
        color: b.primary ? b.ink : b.neon
        opacity: 0.85
        font.pixelSize: 9; font.bold: true; font.letterSpacing: 1.5
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: b.enabled
        cursorShape: b.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: { b.forceActiveFocus(); b.clicked() }
    }

    Keys.onPressed: function (e) {
        if (!b.enabled || e.isAutoRepeat) return
        if (e.key === Qt.Key_Space || e.key === Qt.Key_Return || e.key === Qt.Key_Enter) { b.keyDown = true; e.accepted = true }
    }
    Keys.onReleased: function (e) {
        if (e.isAutoRepeat) return
        if (b.keyDown && (e.key === Qt.Key_Space || e.key === Qt.Key_Return || e.key === Qt.Key_Enter)) {
            b.keyDown = false
            e.accepted = true
            b.clicked()
        }
    }
}
