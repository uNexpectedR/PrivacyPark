// The checked leaderboard: rank, score, name. The top three get medal colors, your entries a cyan
// edge. Used on the title screen, the end screen and (top 5) the in-game score card.
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: lb
    property var game
    property int limit: 8
    spacing: 6
    readonly property var rows: (lb.game.scores.entries || []).filter(function (e) { return e.rank <= lb.limit })
    readonly property var medal: ["#ffd166", "#d7e0ea", "#e8a46b"]

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Rectangle { width: 3; height: 14; radius: 1.5; color: lb.game.cCyan }
        Text { color: lb.game.cCyan; font.pixelSize: 13; font.bold: true; font.letterSpacing: 2; text: "LEADERBOARD" }
        Item { Layout.fillWidth: true }
        Rectangle {   // how many scores were checked by replay
            implicitWidth: countText.implicitWidth + 14; implicitHeight: 18; radius: 9
            color: Qt.rgba(0.25, 0.88, 0.82, 0.10)
            border.width: 1; border.color: Qt.rgba(0.25, 0.88, 0.82, 0.35)
            Text { id: countText; anchors.centerIn: parent; color: lb.game.cCyan; font.pixelSize: 10; font.bold: true
                text: (lb.game.scores.count || 0) + " checked" }
        }
    }
    Rectangle {   // a thin cyan rule under the header, fading out to the right
        Layout.fillWidth: true; Layout.preferredHeight: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Qt.rgba(0.25, 0.88, 0.82, 0.55) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    Repeater {
        model: lb.rows
        delegate: Rectangle {
            id: row
            required property var modelData
            required property int index
            readonly property bool top3: modelData.rank <= 3
            readonly property color accent: top3 ? lb.medal[modelData.rank - 1] : lb.game.cSub
            Layout.fillWidth: true
            implicitHeight: 28; radius: 7
            color: modelData.mine ? Qt.rgba(0.25, 0.88, 0.82, 0.12)
                 : index % 2 === 0 ? Qt.rgba(1, 1, 1, 0.045) : Qt.rgba(1, 1, 1, 0.015)
            border.width: modelData.mine ? 1 : 0
            border.color: Qt.rgba(0.25, 0.88, 0.82, 0.6)
            RowLayout {
                anchors { fill: parent; leftMargin: 6; rightMargin: 10 }
                spacing: 10
                Rectangle {   // rank badge
                    implicitWidth: 22; implicitHeight: 20; radius: 10
                    color: row.top3 ? Qt.rgba(row.accent.r, row.accent.g, row.accent.b, 0.18) : "transparent"
                    border.width: row.top3 ? 1 : 0
                    border.color: row.accent
                    Text { anchors.centerIn: parent; color: row.accent; font.pixelSize: 11; font.bold: true; font.family: "Menlo"
                        text: row.modelData.rank }
                }
                Text {
                    Layout.fillWidth: true
                    color: row.modelData.mine ? lb.game.cCyan : lb.game.cText
                    font.pixelSize: 12; font.bold: !!row.modelData.mine
                    textFormat: Text.PlainText; elide: Text.ElideRight; maximumLineCount: 1
                    text: row.modelData.name ? row.modelData.name : "anonymous"
                }
                Text {
                    color: row.top3 ? row.accent : (row.modelData.mine ? lb.game.cCyan : lb.game.cText)
                    font.pixelSize: 13; font.bold: true; font.family: "Menlo"
                    text: row.modelData.score
                }
            }
        }
    }

    ColumnLayout {   // nothing on the board yet
        visible: lb.rows.length === 0
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 6
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: 34; implicitHeight: 34; radius: 17
            color: Qt.rgba(0.25, 0.88, 0.82, 0.10)
            border.width: 1; border.color: Qt.rgba(0.25, 0.88, 0.82, 0.45)
            Text { anchors.centerIn: parent; color: lb.game.cCyan; font.pixelSize: 16; font.bold: true; text: "#1" }
        }
        Text {
            Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
            color: lb.game.cText; font.pixelSize: 13; font.bold: true
            text: "Board is empty"
        }
        Text {
            Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
            color: lb.game.cSub; font.pixelSize: 12
            text: "Drop in and set the first verified run."
        }
    }
}
