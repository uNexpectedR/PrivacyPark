// The park's fixed ground detail (turf patches, paving grid, plaza, foggy edges), drawn ONCE at
// world size and moved with the camera like the grass, so play frames never repaint it.
import QtQuick

Canvas {
    id: arena
    property int grid: 40
    renderStrategy: Canvas.Cooperative
    onWidthChanged: requestPaint()
    onGridChanged: requestPaint()
    onPaint: {
        var ctx = getContext("2d")
        var ws = width
        ctx.clearRect(0, 0, ws, ws)
        if (ws <= 0) return
        var cell = Math.max(60, arena.grid * 3)
        var seed = function (a, b) { var s = Math.sin(a * 12.9898 + b * 78.233) * 43758.5453; return s - Math.floor(s) }
        for (var gx = 0; gx < ws; gx += cell) {
            for (var gy = 0; gy < ws; gy += cell) {
                if (seed(Math.round(gx / cell), Math.round(gy / cell)) <= 0.78) continue
                var pg = ctx.createRadialGradient(gx + cell / 2, gy + cell / 2, 0, gx + cell / 2, gy + cell / 2, cell * 0.9)
                pg.addColorStop(0, "rgba(6,14,8,0.28)"); pg.addColorStop(1, "rgba(6,14,8,0)")
                ctx.fillStyle = pg
                ctx.fillRect(gx - cell * 0.4, gy - cell * 0.4, cell * 1.8, cell * 1.8)
            }
        }
        ctx.strokeStyle = "rgba(190,255,220,0.045)"
        ctx.lineWidth = 1
        ctx.beginPath()
        for (gx = 0; gx <= ws; gx += cell) { ctx.moveTo(Math.round(gx) + 0.5, 0); ctx.lineTo(Math.round(gx) + 0.5, ws) }
        for (gy = 0; gy <= ws; gy += cell) { ctx.moveTo(0, Math.round(gy) + 0.5); ctx.lineTo(ws, Math.round(gy) + 0.5) }
        ctx.stroke()
        var pcx = ws / 2, pcy = ws / 2, prad = ws * 0.09
        ctx.strokeStyle = "rgba(190,255,220,0.07)"; ctx.lineWidth = 10
        ctx.beginPath(); ctx.arc(pcx, pcy, prad, 0, Math.PI * 2); ctx.stroke()
        ctx.lineWidth = 1.5; ctx.strokeStyle = "rgba(63,224,208,0.12)"
        ctx.beginPath(); ctx.arc(pcx, pcy, prad * 0.62, 0, Math.PI * 2); ctx.stroke()
        for (var sp = 0; sp < 6; sp++) {
            var sa = sp * Math.PI / 3
            ctx.beginPath(); ctx.moveTo(pcx + Math.cos(sa) * prad * 0.62, pcy + Math.sin(sa) * prad * 0.62)
            ctx.lineTo(pcx + Math.cos(sa) * prad * 1.6, pcy + Math.sin(sa) * prad * 1.6); ctx.stroke()
        }
        var band = Math.max(26, ws * 0.018)
        var sides = [[0, 0, ws, band, 0, 1], [0, ws - band, ws, band, 0, -1], [0, 0, band, ws, 1, 0], [ws - band, 0, band, ws, -1, 0]]
        for (var si = 0; si < 4; si++) {
            var S = sides[si]
            var eg = S[4] !== 0 ? ctx.createLinearGradient(S[4] > 0 ? S[0] : S[0] + S[2], 0, S[4] > 0 ? S[0] + S[2] : S[0], 0)
                                : ctx.createLinearGradient(0, S[5] > 0 ? S[1] : S[1] + S[3], 0, S[5] > 0 ? S[1] + S[3] : S[1])
            eg.addColorStop(0, "rgba(20,40,22,0.35)"); eg.addColorStop(1, "rgba(20,40,22,0)")   // daylight: a soft edge, not fog
            ctx.fillStyle = eg
            ctx.fillRect(S[0], S[1], S[2], S[3])
        }
        ctx.strokeStyle = "rgba(190,255,220,0.10)"; ctx.lineWidth = 1
        ctx.strokeRect(band + 0.5, band + 0.5, ws - band * 2, ws - band * 2)
    }
}
