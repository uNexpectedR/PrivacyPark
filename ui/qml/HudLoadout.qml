// Top-left: the gun in hand (icon, name, level) and the boosts you carry, as icon tiles.
import QtQuick

GlassPanel {
    id: hud
    property var game
    readonly property var f: game ? game.fr : null
    readonly property var ups: (f && f.upgrades) ? f.upgrades : []
    readonly property var tiles: {
        var out = []
        if (!f) return out
        for (var i = 0; i < ups.length && i < 5; i++) if (ups[i] > 0) out.push({ icon: i, count: ups[i], tint: game.upTint[i] })
        if (f.me && f.me.shield > 0) out.push({ icon: 6, count: 0, tint: game.cCyan })
        if ((f.speedBoost || 0) > 0) out.push({ icon: 5, count: 0, tint: game.cAmber })
        if ((f.triggerBoost || 0) > 0) out.push({ icon: 7, count: 0, tint: game.cCrimson })
        return out
    }
    width: row.implicitWidth + 16
    height: 48
    Row {
        id: row
        anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
        spacing: 10
        Rectangle {
            width: 58; height: 34; radius: 8
            color: "#14ffffff"; border.width: 1; border.color: "#22ffffff"
            anchors.verticalCenter: parent.verticalCenter
            Item {
                anchors.centerIn: parent
                width: 52; height: 27; clip: true
                Image {
                    source: "sprites/guns.png"
                    x: -hud.game.gunCell(hud.game.heldWep) * 52
                    width: 52 * 7; height: 27
                    smooth: true; mipmap: true
                }
            }
        }
        Column {   // lives: a heart per life left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1
            Text {
                color: "#ff5c8a"; font.pixelSize: 16; font.bold: true
                text: hud.f && hud.f.me ? "\u2665".repeat(Math.max(0, hud.f.me.lives || 0)) : ""
            }
            Text { color: hud.game.cSub; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1; text: "LIVES" }
        }
        Rectangle { width: 1; height: 28; color: "#26ffffff"; anchors.verticalCenter: parent.verticalCenter }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1
            Text { color: hud.game.cText; font.pixelSize: 14; font.bold: true; text: hud.game.wepName[hud.game.heldWep] || "Pistol" }
            Text { color: hud.game.cAmber; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1; text: "LV " + hud.game.heldWepLv }
        }
        Rectangle { visible: hud.tiles.length > 0; width: 1; height: 28; color: "#26ffffff"; anchors.verticalCenter: parent.verticalCenter }
        Repeater {
            model: hud.tiles
            delegate: IconTile {
                required property var modelData
                anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                icon: modelData.icon; count: modelData.count; tint: modelData.tint
            }
        }
    }
}
