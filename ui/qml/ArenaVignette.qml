// Screen-space vignette: darker corners so the actors in the middle pop. Repaints on resize only.
import QtQuick

Canvas {
    id: v
    property real strength: 0.22   // daylight: only a hint of darker corners
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        var r = Math.sqrt(width * width + height * height) / 2
        var g = ctx.createRadialGradient(width / 2, height / 2, r * 0.35, width / 2, height / 2, r)
        g.addColorStop(0, "rgba(4,8,6,0)")
        g.addColorStop(1, "rgba(4,8,6," + v.strength + ")")
        ctx.fillStyle = g
        ctx.fillRect(0, 0, width, height)
    }
}
