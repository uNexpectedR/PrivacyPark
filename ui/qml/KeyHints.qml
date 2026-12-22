// Bottom-right: muted keycaps, low opacity during play.
import QtQuick

Row {
    spacing: 10
    opacity: 0.45
    Repeater {
        model: [["WASD", "move"], ["Space", "dash"], ["1–3", "pick"], ["P", "pause"], ["R", "restart"]]
        delegate: Row {
            required property var modelData
            spacing: 4
            KeyChip { label: modelData[0]; anchors.verticalCenter: parent.verticalCenter }
            Text { text: modelData[1]; color: "#d0dbd7"; font.pixelSize: 10; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
