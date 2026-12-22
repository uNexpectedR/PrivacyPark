// Static vector marks drawn once: "hex" (outlined, lightly filled), "dashring", "cross" (crosshair),
// "chevron". Size by `rad`; repaints only if rad or colour change.
import QtQuick

Canvas {
    id: m
    property string shape: "hex"
    property real rad: 12
    property color col: "#3fe0d0"
    property real lw: 2
    width: (rad + 12) * 2; height: width
    renderStrategy: Canvas.Cooperative
    onRadChanged: requestPaint()
    onColChanged: requestPaint()
    onShapeChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        var c = width / 2
        ctx.strokeStyle = m.col; ctx.fillStyle = m.col; ctx.lineWidth = m.lw
        if (m.shape === "hex") {
            ctx.beginPath()
            for (var i = 0; i < 6; i++) {
                var a = Math.PI / 6 + i * Math.PI / 3
                if (i === 0) ctx.moveTo(c + Math.cos(a) * m.rad, c + Math.sin(a) * m.rad)
                else ctx.lineTo(c + Math.cos(a) * m.rad, c + Math.sin(a) * m.rad)
            }
            ctx.closePath()
            ctx.globalAlpha = 0.18; ctx.fill(); ctx.globalAlpha = 1; ctx.stroke()
        } else if (m.shape === "dashring") {
            for (var d = 0; d < 8; d++) {
                var a0 = d * Math.PI / 4
                ctx.beginPath(); ctx.arc(c, c, m.rad, a0, a0 + Math.PI / 8); ctx.stroke()
            }
        } else if (m.shape === "cross") {
            ctx.beginPath()
            ctx.moveTo(c - 10, c); ctx.lineTo(c - 3, c); ctx.moveTo(c + 3, c); ctx.lineTo(c + 10, c)
            ctx.moveTo(c, c - 10); ctx.lineTo(c, c - 3); ctx.moveTo(c, c + 3); ctx.lineTo(c, c + 10)
            ctx.stroke()
            ctx.beginPath(); ctx.arc(c, c, 7, 0, Math.PI * 2); ctx.stroke()
        } else if (m.shape === "chevron") {
            ctx.beginPath(); ctx.arc(c, c, m.rad, 0, Math.PI * 2); ctx.fill()
            ctx.strokeStyle = "#0b1015"; ctx.lineWidth = 2
            ctx.beginPath(); ctx.moveTo(c - m.rad / 2, c + 2); ctx.lineTo(c, c - 2); ctx.lineTo(c + m.rad / 2, c + 2); ctx.stroke()
        }
    }
}
