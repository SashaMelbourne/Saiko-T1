pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.plasma.core as PlasmaCore

// Painted below the applets. The window, blur mask, focus and input remain
// owned by Plasma. Only the small highlight moves, there is no idle timer.
Item {
    id: plate
    required property var host
    required property int veil
    property var preferences: ({})
    // The optical pass accounts for a thin neutral KSvg face. Keep the
    // original fallback while KWin is unavailable or the effect is paused.
    readonly property bool optical: preferences.enabled === true && preferences.opticalGlass === true
        && preferences.glassStatus === "ready" && preferences.fullscreenGame !== true
    readonly property bool adaptive: preferences.adaptiveGlass !== false
    readonly property bool glint: preferences.glint !== false
    readonly property real strength: Math.max(.60, Math.min(1.40, (preferences.glass ?? 75) / 100))
    parent: host ?? null
    // Plasma keeps applets centred at their original width when the background
    // extends into the floating margins. Follow its active frame during motion.
    x: face ? face.x - host.parent.x - host.x : 0
    y: face ? face.y - host.parent.y - host.y : 0
    width: face?.width ?? host?.width ?? 0
    height: face?.height ?? host?.height ?? 0
    z: -1
    readonly property bool dock: host?.plasmoid?.location === PlasmaCore.Types.BottomEdge
    readonly property bool light: Kirigami.Theme.textColor.hslLightness < .5
    readonly property real curve: Math.min(width/2, height/2, dock ? 24 : 18)
    readonly property bool live: Math.abs(veil) <= 50 && !!host && host.plasmoid?.formFactor === PlasmaCore.Types.Horizontal
        && !host.plasmoid?.corona?.editMode && height >= 24 && height <= 80 && width >= 32
        && host.plasmoid?.backgroundHints !== PlasmaCore.Types.NoBackground
    visible: live
    // KDE removes the extra margins when an adaptive panel touches a window.
    readonly property var surface: host?.parent?.parent ?? null
    readonly property real floating: surface?.floatingness ?? 1
    readonly property real translucent: 1 - (surface?.panelOpacity ?? 0)
    readonly property real motion: Kirigami.Units.longDuration / 200

    // In adaptive mode Plasma also swaps in a solid frame. Keep the geometry
    // through the swap, but only adjust transmission on translucent glass.
    readonly property var face: {
        const layers = surface?.children ?? []
        return Array.from(layers).find(c => (c?.imagePath === "widgets/panel-background"
                || c?.imagePath === "solid/widgets/panel-background")
                && c.visible && c.width >= host.width-1 && c.height >= host.height-1) ?? null
    }
    readonly property var glassFace: face?.imagePath === "widgets/panel-background" ? face : null
    readonly property int borders: face?.enabledBorders ?? KSvg.FrameSvg.AllBorders
    readonly property bool topEdge: (borders & KSvg.FrameSvg.TopBorder) !== 0
    readonly property bool bottomEdge: (borders & KSvg.FrameSvg.BottomBorder) !== 0
    readonly property bool leftEdge: (borders & KSvg.FrameSvg.LeftBorder) !== 0
    readonly property bool rightEdge: (borders & KSvg.FrameSvg.RightBorder) !== 0
    // Match panel_material.levels even before an older cached veil is refreshed.
    // Restrict the query to this panel's own rectangle on this monitor.
    // Fade back to the local wallpaper sample when the window moves away.
    readonly property var view: host?.Window.window ?? null
    readonly property rect bounds: {
        if (!view || !visible) return Qt.rect(0,0,0,0)
        const pos = mapToItem(null, 0, 0)
        return Qt.rect(view.x + Math.round(pos.x) + 1, view.y + Math.round(pos.y) + 1,
                       Math.max(0, width - 2), Math.max(0, height - 2))
    }
    Loader {
        id: overlap
        active: plate.live && plate.adaptive && !!plate.host?.plasmoid?.pluginName
        sourceComponent: PanelOverlap { bounds: plate.bounds }
    }
    readonly property var tracker: overlap.item
    readonly property bool occupied: adaptive && (!!tracker?.occupied || floating < .05)
    readonly property real nativeAlpha: light ? (dock ? .61 : .64) : (dock ? 0.415 : 0.46)
    readonly property real transmission: light && adaptive
        ? Math.max(dock ? .79 : .5, 1 + Math.min(0, veil/100)) : 1
    readonly property real shield: !light && adaptive ? Math.min(.50, Math.max(0, veil/100)) : 0
    // Scaling the actual KSvg face preserves the original rim and blur mask.
    // The KWin lens already diffuses windows on contact. Preserve it as
    // Plasma replaces its floating SVG with the attached one. Explicitly
    // opaque panels remain under Plasma's control.
    readonly property bool clearBar: optical && preferences.clearDock === true
        && (dock || host?.plasmoid?.location === PlasmaCore.Types.TopEdge)
        && surface?.isOpaque !== true && translucent > 0
    readonly property real targetAlpha: {
        if (clearBar) return 0
        if (optical && !occupied) {
            // Match the plate removed in the KWin shader. Do not apply a
            // second milky fill. Retain the wallpaper guard behind labels.
            const base = (light ? .125 : .21) * strength / .75
            const guard = !adaptive || dock ? 0 : light
                ? Math.max(0, transmission - .48)
                : .23 + shield
            return Math.min(.89, base + guard)
        }
        const wall = nativeAlpha * transmission + (1 - nativeAlpha) * shield
        const floor = occupied ? (light ? .73 : .72)
            : adaptive && (shield > 0 || light && transmission > .80) ? wall : 0
        return Math.max(floor, Math.min(.89, wall * strength))
    }
    property real density: clearBar ? 0 : 1 - (1-Math.min(1,targetAlpha/nativeAlpha))*floating*translucent
    Behavior on density { NumberAnimation { duration: Math.round(220*plate.motion); easing.type: Easing.InOutSine } }
    Binding {
        target: plate.glassFace
        property: "opacity"
        value: plate.density
        when: plate.live && !!plate.glassFace && (plate.clearBar || plate.floating > .05)
            && (plate.optical || plate.light || plate.strength < 1 || plate.density < .999)
        restoreMode: Binding.RestoreBindingOrValue
    }

    // Overlapping fills keep the falloff monotone at fractional scales.
    // Cut out the panel once, so the shadow never darkens the glass.
    Canvas {
        id: shade
        anchors.fill: parent
        anchors.margins: -8
        // Attenuate the completed shadow so its soft falloff stays intact.
        opacity: plate.floating * (plate.dock ? 1 : .5)
        visible: plate.live && opacity > 0 && plate.width <= 3200
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        property real rounding: plate.curve
        property bool bright: plate.light
        property bool opticalRim: plate.optical
        property bool definedEdge: plate.clearBar
        readonly property bool clearLight: bright && definedEdge && plate.adaptive
        onClearLightChanged: requestPaint()
        onDefinedEdgeChanged: requestPaint()
        onBrightChanged: requestPaint()
        onRoundingChanged: requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.clearRect(0, 0, width, height)
            c.save()
            const depth = definedEdge ? 1.26 : 1
            // A clear Light bar gets its definition from the cast shadow.
            // Keep the entire footprint outside the refracted wallpaper.
            const top = clearLight ? .079 : bright ? .031 : .053
            const side = clearLight ? .096 : bright ? .058 : .087
            const base = clearLight ? .123 : bright ? .108 : .153
            for (let i=1; i<=14; ++i) {
                const d = i * .5
                const w = 8 - d
                const dy = d*.14
                c.beginPath()
                c.roundedRect(w,w+dy,width-2*w,height-2*w,rounding+d,rounding+d)
                const falloff = Math.exp(-(d-.5)*.49)-Math.exp(-d*.49)
                const shadow = c.createLinearGradient(0,0,0,height)
                shadow.addColorStop(0,Qt.rgba(0,0,0,top*falloff*depth))
                shadow.addColorStop(.52,Qt.rgba(0,0,0,side*falloff*depth))
                shadow.addColorStop(1,Qt.rgba(0,0,0,base*falloff*depth))
                c.fillStyle=shadow
                c.fill()
            }
            c.globalCompositeOperation="destination-out"
            c.fillStyle="black"
            c.beginPath()
            c.roundedRect(8,8,width-16,height-16,rounding,rounding)
            c.fill()
            c.restore()
        }
    }

    // Keep the Light fallback reflection independent of the outer shadow.
    Canvas {
        id: fallbackRim
        anchors.fill: parent
        opacity: plate.floating
        visible: shade.visible && plate.light && !shade.opticalRim && rounding >= 8
        readonly property real rounding: plate.curve
        onWidthChanged: if (visible) requestPaint()
        onHeightChanged: if (visible) requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        onRoundingChanged: if (visible) requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.clearRect(0, 0, width, height)
            function line(d, weight, paint) {
                c.lineWidth=weight
                c.strokeStyle=paint
                c.beginPath()
                c.roundedRect(d,d,width-2*d,height-2*d,rounding-d,rounding-d)
                c.stroke()
            }
            function vertical(a,b,d) {
                const g=c.createLinearGradient(0,0,0,height)
                g.addColorStop(0,Qt.rgba(1,1,1,a))
                g.addColorStop(.5,Qt.rgba(1,1,1,b))
                g.addColorStop(1,Qt.rgba(1,1,1,d))
                return g
            }
            line(3.95,6.65,vertical(.027,.009,.014))
            line(2.85,4.35,vertical(.045,.017,.024))
            line(1.95,2.4,vertical(.060,.024,.038))
            line(.72,1.05,vertical(.115,.045,.058))
        }
    }

    // Tint the clear lens once. KWin already lights the curved surface,
    // including the shoulder and the underside at exposed edges.
    Rectangle {
        id: wash
        anchors.fill: parent
        anchors.margins: .45
        topLeftRadius: plate.topEdge && plate.leftEdge ? plate.curve : 0
        topRightRadius: plate.topEdge && plate.rightEdge ? plate.curve : 0
        bottomLeftRadius: plate.bottomEdge && plate.leftEdge ? plate.curve : 0
        bottomRightRadius: plate.bottomEdge && plate.rightEdge ? plate.curve : 0
        readonly property real pigment: (plate.dock ? .032 : .040) * plate.strength / .75
        readonly property color body: plate.light ? Qt.rgba(1,1,1,pigment)
                                                 : Qt.rgba(.23,.23,.23,pigment)
        color: plate.clearBar ? body : plate.light ? "#fafafa" : "#0c0c0c"
        visible: opacity > 0
        // Animate only the fallback to avoid a flash as optics turn off.
        property real fallbackAlpha: Math.max(0, (plate.targetAlpha - plate.nativeAlpha) / (1 - plate.nativeAlpha))
        opacity: plate.translucent * (plate.clearBar ? 1 : fallbackAlpha)
        Behavior on fallbackAlpha { NumberAnimation { duration: Math.round(200 * plate.motion); easing.type: Easing.InOutSine } }
    }

    HoverHandler {
        id: hover
        parent: plate.host ?? null
        blocking: false
        enabled: plate.glint && plate.visible && plate.translucent > .05 && plate.motion > 0
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        onPointChanged: if (hovered) gleam.follow(point.position.x, point.position.y)
        onHoveredChanged: if (hovered) gleam.follow(point.position.x, point.position.y)
    }

    Canvas {
        id: gleam
        property point pointer: Qt.point(0, 0)
        readonly property real aimX: Math.max(0, Math.min(plate.width, pointer.x - plate.x))
        readonly property real aimY: Math.max(0, Math.min(plate.height, pointer.y - plate.y))
        readonly property int edges: plate.borders
        function follow(px: real, py: real): void {
            pointer = Qt.point(px, py)
        }
        readonly property real reach: Math.min(124,plate.height*2.7)
        function origin(px: real): real {
            return Math.max(0, Math.min(plate.width - width, Math.round(px - width / 2)))
        }
        x: origin(aimX)
        width: Math.min(plate.width,Math.ceil(2*reach+6))
        height: plate.height
        // On the straight stretch an integer horizontal move only translates
        // the cached canvas. At either end track the corner plus stroke width.
        // Derive both coordinates from one input. Reading x here would see
        // its old value while QML is still evaluating the sibling binding.
        readonly property real localX: aimX - origin(aimX)
        readonly property real leftDistance: Math.min(x, plate.curve + 5)
        readonly property real rightDistance: Math.min(plate.width - width - x, plate.curve + 5)
        readonly property bool bright: plate.light
        opacity: (hover?.hovered ? 1 : 0) * plate.translucent
        visible: opacity > .001
        Behavior on opacity {
            NumberAnimation {
                duration: Math.round((hover?.hovered ? 125 : 205)*plate.motion)
                easing.type: Easing.OutCubic
            }
        }
        onVisibleChanged: if (visible) requestPaint()
        onLocalXChanged: if (visible) requestPaint()
        onLeftDistanceChanged: if (visible) requestPaint()
        onRightDistanceChanged: if (visible) requestPaint()
        onBrightChanged: if (visible) requestPaint()
        onAimYChanged: if (visible) requestPaint()
        onEdgesChanged: if (visible) requestPaint()
        onWidthChanged: if (visible) requestPaint()
        onHeightChanged: if (visible) requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.clearRect(0,0,width,height)
            c.save()
            c.translate(-x,0)
            const a = Math.min(1,aimY/height)
            const r = Math.max(1,plate.curve-.85)
            // Put disabled sides beyond the canvas. The glass then meets the
            // screen without a second, rounded outline around the widgets.
            const left = plate.leftEdge ? .85 : -r-2
            const top = plate.topEdge ? .85 : -r-2
            const right = plate.width - (plate.rightEdge ? .85 : -r-2)
            const bottom = height - (plate.bottomEdge ? .85 : -r-2)
            c.beginPath()
            c.roundedRect(left,top,right-left,bottom-top,r,r)
            const g = c.createRadialGradient(aimX,aimY,0,aimX,aimY,reach)
            g.addColorStop(0,Qt.rgba(1,1,1,plate.light ? .134 : .045))
            g.addColorStop(.55,Qt.rgba(1,1,1,plate.light ? .044 : .017))
            g.addColorStop(1,Qt.rgba(1,1,1,0))
            c.fillStyle=g
            c.fill()
            for (let i=0; i<2; ++i) {
                const X = aimX + (i ? 12 : -7)
                const Y = i ? height : 0
                const power = (i ? .046 + .078*a : .162 - .092*a) * (plate.light ? 2.8 : 1)
                const l = c.createRadialGradient(X,Y,0,X,Y,Math.min(height*1.41,reach*.63))
                l.addColorStop(0,Qt.rgba(1,1,1,power))
                l.addColorStop(.56,Qt.rgba(1,1,1,power*.43))
                l.addColorStop(1,Qt.rgba(1,1,1,0))
                c.lineWidth=1.05
                c.strokeStyle=l
                c.stroke()
                // A second, broad reflection follows the curvature inside
                // the glass. The canvas remains local to the pointer.
                c.save()
                c.clip()
                c.globalAlpha=.16
                c.lineWidth=5.8
                c.stroke()
                c.restore()
            }
            c.restore()
        }
    }
}
