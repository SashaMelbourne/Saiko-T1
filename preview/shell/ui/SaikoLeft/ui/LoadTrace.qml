// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes as Shapes

// The status applet already owns one minute of load samples. A line is
// generated only when that series changes, never by a per-frame animation.
Shapes.Shape {
    id: graph
    required property list<real> history
    required property color ink
    preferredRendererType: Shapes.Shape.CurveRenderer
    readonly property string curve: trace(history, width, height)

    function trace(series: list<real>, w: real, h: real): string {
        if (series.length < 2 || w < 3 || h < 3) return ""
        let start = 0
        while (start < series.length && !Number.isFinite(series[start])) ++start
        if (series.length - start < 2) return ""
        let peak = 10
        for (const value of series)
            if (Number.isFinite(value)) peak = Math.max(peak, value)
        const ceiling = Math.ceil(peak / 10) * 10
        const dx = (w - 2) / (series.length - start - 1)
        // A 30 px chart receives 60 samples. Average nearby measurements
        // within one logical pixel, stopping at missing data on either side.
        const radius = Math.floor(1.25 / dx)
        let path = ""
        let connected = false
        let px = 0, py = 0
        for (let i = start; i < series.length; ++i) {
            const value = series[i]
            if (!Number.isFinite(value)) {
                connected = false
                continue
            }
            let total = value, count = 1
            for (const step of [-1, 1]) {
                for (let j = 1; j <= radius; ++j) {
                    const neighbour = series[i + j * step]
                    if (!Number.isFinite(neighbour)) break
                    total += neighbour
                    ++count
                }
            }
            const x = 1 + (i - start) * dx
            const y = h - 1 - (h - 2) * Math.max(0, total / count) / ceiling
            if (connected) {
                path += "Q" + px + " " + py + " " + (px + x) / 2 + " " + (py + y) / 2
                if (!Number.isFinite(series[i + 1])) path += "L" + x + " " + y
            } else {
                path += "M" + x + " " + y
            }
            px = x
            py = y
            connected = true
        }
        return path
    }

    Shapes.ShapePath {
        strokeColor: graph.ink
        strokeWidth: 1.2
        fillColor: "transparent"
        capStyle: Shapes.ShapePath.RoundCap
        joinStyle: Shapes.ShapePath.RoundJoin
        PathSvg { path: graph.curve }
    }
}
