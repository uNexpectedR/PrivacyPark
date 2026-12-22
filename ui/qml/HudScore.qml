// Top-right: the score in bold monospace and a compact leaderboard rank. The full list only
// opens while paused (expanded), so it never covers the park during a run.
import QtQuick
import QtQuick.Layouts

Column {
    id: sc
    property var game
    property bool expanded: false
    readonly property int score: (game && game.fr) ? (game.fr.score || 0) : 0
    readonly property var entries: (game && game.scores && game.scores.entries) ? game.scores.entries : []
    readonly property int rank: {
        var r = 1
        for (var i = 0; i < entries.length; i++) if ((entries[i].score || 0) > score) r++
        return r
    }
    spacing: 6
    GlassPanel {
        anchors.right: parent.right
        width: scoreRow.implicitWidth + 24; height: 48
        Row {
            id: scoreRow
            anchors.centerIn: parent
            spacing: 10
            Column {
                anchors.verticalCenter: parent.verticalCenter
                Text { anchors.right: parent.right; color: sc.game.cFaint; font.pixelSize: 9; font.bold: true; font.letterSpacing: 1.5; text: "SCORE" }
                Text {
                    id: scoreText
                    anchors.right: parent.right
                    color: sc.game.cText; font.pixelSize: 22; font.bold: true; font.family: "Menlo"
                    text: sc.score
                    transformOrigin: Item.Right
                }
            }
            Rectangle {
                visible: sc.game.endless && !sc.game.duoMode
                anchors.verticalCenter: parent.verticalCenter
                width: rankText.implicitWidth + 12; height: 22; radius: 11
                color: sc.rank === 1 ? Qt.rgba(1, 0.71, 0.28, 0.2) : "#1affffff"
                border.width: 1; border.color: sc.rank === 1 ? sc.game.cAmber : "#40ffffff"
                Text { id: rankText; anchors.centerIn: parent; color: sc.rank === 1 ? sc.game.cAmber : sc.game.cSub; font.pixelSize: 11; font.bold: true; text: "#" + sc.rank }
            }
        }
    }
    onScoreChanged: bump.restart()
    SequentialAnimation {
        id: bump
        NumberAnimation { target: scoreText; property: "scale"; to: 1.12; duration: 60 }
        NumberAnimation { target: scoreText; property: "scale"; to: 1.0; duration: 140; easing.type: Easing.OutCubic }
    }
    GlassPanel {
        visible: sc.expanded
        anchors.right: parent.right
        width: 230; height: board.implicitHeight + 20
        LeaderboardList { id: board; game: sc.game; limit: 5; anchors { fill: parent; margins: 10 } }
    }
}
