// Level-up: three vertical cards, keys [1] [2] [3]. Picking sets game.pick.
import QtQuick

Rectangle {
    id: lv
    property var game
    readonly property var offered: (game && game.fr && game.fr.offered) ? game.fr.offered : []
    color: "#b8060a0c"
    MouseArea { anchors.fill: parent }   // the park behind waits
    Column {
        anchors.centerIn: parent
        spacing: 18
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 4
            Text { anchors.horizontalCenter: parent.horizontalCenter; color: lv.game.cCyan; font.pixelSize: 12; font.bold: true; font.letterSpacing: 3; text: "LEVEL " + (lv.game.fr ? lv.game.fr.level : "") }
            Text { anchors.horizontalCenter: parent.horizontalCenter; color: lv.game.cText; font.pixelSize: 24; font.bold: true; text: "Pick an upgrade" }
            Text { visible: !!(lv.game.fr && lv.game.fr.mate); anchors.horizontalCenter: parent.horizontalCenter; color: "#9aa7b0"; font.pixelSize: 13; text: "Either of you can pick. The park waits for both." }
        }
        Row {
            spacing: 14
            Repeater {
                model: lv.offered.length
                delegate: GlassPanel {
                    id: card
                    required property int index
                    readonly property int up: lv.offered[index]
                    readonly property color tint: lv.game.upTint[up] || lv.game.cCyan
                    readonly property int have: (lv.game.fr && lv.game.fr.upgrades) ? (lv.game.fr.upgrades[up] || 0) : 0
                    readonly property bool hot: hover.containsMouse || lv.game.pick === index + 1
                    strong: true
                    accent: hot ? tint : "transparent"
                    width: 200; height: 250; radius: 14
                    scale: hot ? 1.04 : 1
                    Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
                    Rectangle {   // signal stripe
                        anchors { top: parent.top; left: parent.left; right: parent.right; margins: 1 }
                        height: 3; radius: 2; color: card.tint; opacity: card.hot ? 1 : 0.6
                    }
                    KeyChip { anchors.top: parent.top; anchors.right: parent.right; anchors.margins: 12; label: String(card.index + 1); size: 13; tint: card.tint }
                    Column {
                        anchors { fill: parent; margins: 18; topMargin: 30 }
                        spacing: 10
                        IconTile { anchors.horizontalCenter: parent.horizontalCenter; size: 64; icon: card.up; tint: card.tint }
                        Text {
                            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
                            color: lv.game.cText; font.pixelSize: 17; font.bold: true
                            text: lv.game.upName[card.up] || ""
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: tag.implicitWidth + 14; height: 20; radius: 10
                            color: Qt.rgba(card.tint.r, card.tint.g, card.tint.b, 0.16)
                            Text { id: tag; anchors.centerIn: parent; color: card.tint; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1.2; text: lv.game.upTag[card.up] || "" }
                        }
                        Text {
                            width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap
                            color: lv.game.cSub; font.pixelSize: 12
                            text: lv.game.upBlurb[card.up] || ""
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: lv.game.cFaint; font.pixelSize: 11; font.family: "Menlo"
                            text: "LV " + card.have + " → " + (card.have + 1)
                        }
                    }
                    MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: lv.game.pick = card.index + 1 }
                }
            }
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 6
            KeyChip { label: "1"; anchors.verticalCenter: parent.verticalCenter }
            KeyChip { label: "2"; anchors.verticalCenter: parent.verticalCenter }
            KeyChip { label: "3"; anchors.verticalCenter: parent.verticalCenter }
            Text { color: lv.game.cFaint; font.pixelSize: 11; text: "or click a card"; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
