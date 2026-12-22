// A glass card with a neon edge, a soft glow, a top line and a couple of laser beams in its
// corners: the look of the menu and end cards, for the co-op popups. Drawn once; nothing animates.
// Put the content inside; it sits `pad` from the edges.
import QtQuick

Item {
    id: nc
    property color neon: "#3fe0d0"
    property real radius: 18
    property real pad: 28
    default property alias content: inner.data

    Repeater {   // the glow: thin rings 1 px apart, fading outward
        model: 12
        delegate: Rectangle {
            required property int index
            readonly property int m: index + 1
            readonly property real fade: 1 - m / 13
            x: -m; y: -m
            width: nc.width + 2 * m; height: nc.height + 2 * m
            radius: nc.radius + m
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(nc.neon.r, nc.neon.g, nc.neon.b, 0.24 * fade * fade)
        }
    }
    Rectangle {   // the glass
        anchors.fill: parent
        radius: nc.radius
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#f30e171c" }
            GradientStop { position: 1.0; color: "#f305080b" }
        }
        border.width: 1.5
        border.color: Qt.rgba(nc.neon.r, nc.neon.g, nc.neon.b, 0.9)
    }
    Rectangle {   // a thin highlight just inside the edge
        anchors.fill: parent
        anchors.margins: 2
        radius: nc.radius - 2
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.05)
    }
    Rectangle {   // the top line, fading out before the corners
        anchors { top: parent.top; topMargin: 1; horizontalCenter: parent.horizontalCenter }
        width: parent.width - 2 * nc.radius; height: 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.2; color: nc.neon }
            GradientStop { position: 0.8; color: nc.neon }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }
    Item {   // laser beams in the corners
        anchors.fill: parent
        anchors.margins: 2
        clip: true
        Repeater {
            model: [
                { x: 0.62, y: 0.03, len: 0.48, ang: 16, a: 0.30, c: 1 },
                { x: 0.74, y: -0.02, len: 0.32, ang: 26, a: 0.22, c: 0 },
                { x: 0.64, y: 1.03, len: 0.40, ang: -10, a: 0.42, c: 0 }
            ]
            delegate: Item {
                required property var modelData
                readonly property color tint: modelData.c === 1 ? "#4aa8ff" : nc.neon
                x: modelData.x * nc.width; y: modelData.y * nc.height
                width: modelData.len * nc.width; height: 10
                transformOrigin: Item.Left
                rotation: modelData.ang
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width; height: 1.5
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: "transparent" }
                        GradientStop { position: 0.35; color: Qt.rgba(tint.r, tint.g, tint.b, modelData.a) }
                        GradientStop { position: 0.6; color: Qt.rgba(0.85, 1, 1, modelData.a) }
                        GradientStop { position: 1.0; color: "transparent" }
                    }
                }
            }
        }
    }
    Item {
        id: inner
        anchors.fill: parent
        anchors.margins: nc.pad
    }
}
