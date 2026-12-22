// A small canvas: a faint full ring plus an arc that fills with `frac`. Repaints only when the
// (rounded) value or colour changes — never every frame.
import QtQuick

Canvas {
    id: g
    property real rad: 30
    property real frac: 1
    property color col: "#3fe0d0"
    property color base: "transparent"
    property real thick: 3
    property real baseThick: 2
    property int ticks: 0
    property color tickCol: "#8c3fe0d0"
    readonly property int step: Math.round(Math.max(0, Math.min(1, frac)) * 48)
    width: (rad + 14) * 2; height: width
    renderStrategy: Canvas.Cooperative
    onStepChanged: requestPaint()
    onColChanged: requestPaint()
    onRadChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        var c = width / 2
        if (g.base.a > 0) {
            ctx.strokeStyle = g.base; ctx.lineWidth = g.baseThick
            ctx.beginPath(); ctx.arc(c, c, g.rad, 0, Math.PI * 2); ctx.stroke()
        }
        if (g.step > 0) {
            ctx.strokeStyle = g.col; ctx.lineWidth = g.thick
            ctx.beginPath(); ctx.arc(c, c, g.rad, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * g.step / 48); ctx.stroke()
        }
        ctx.strokeStyle = g.tickCol; ctx.lineWidth = 2
        for (var k = 0; k < g.ticks; k++) {
            var a = k * Math.PI * 2 / g.ticks
            ctx.beginPath()
            ctx.moveTo(c + Math.cos(a) * (g.rad + 4), c + Math.sin(a) * (g.rad + 4))
            ctx.lineTo(c + Math.cos(a) * (g.rad + 11), c + Math.sin(a) * (g.rad + 11))
            ctx.stroke()
        }
    }
}
