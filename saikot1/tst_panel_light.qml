pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.plasma.core as PlasmaCore
import "../org.saiko.paneltype/contents/ui" as SaikoT1

// Plasma keeps the applet area at a fixed width throughout attachment.
Item {
    id: view
    width: 252
    height: 64
    property real floatingness: 1
    property real panelOpacity: 0
    property bool dock: false
    component Frame: Item {
        required property string imagePath
        property int enabledBorders: view.floatingness > 0 ? KSvg.FrameSvg.AllBorders
            : view.dock ? KSvg.FrameSvg.AllBorders & ~KSvg.FrameSvg.BottomBorder
                        : KSvg.FrameSvg.BottomBorder | KSvg.FrameSvg.RightBorder
        x: Math.round(8 * view.floatingness)
        y: view.dock ? 16 - x : x
        width: view.width - 2 * x
        height: view.dock ? 48 : 36
    }
    Frame {
        id: glass
        visible: view.panelOpacity < 1
        imagePath: "widgets/panel-background"
    }
    Frame {
        id: solid
        visible: view.panelOpacity > 0
        imagePath: "solid/widgets/panel-background"
    }
    Item {
        x: 8
        y: glass.y
        width: view.width - 16
        height: glass.height
        Item {
            id: hostItem
            anchors.fill: parent
            property var plasmoid: ({
                location: view.dock ? PlasmaCore.Types.BottomEdge : PlasmaCore.Types.TopEdge,
                formFactor: PlasmaCore.Types.Horizontal, corona: { editMode: false }
            })
        }
    }
    SaikoT1.PanelLight { id: light; host: hostItem; veil: 15 }
    Binding {
        id: showGlint
        target: light.children.find(c => typeof c.follow === "function") ?? null
        property: "opacity"
        value: 1
        when: false
        restoreMode: Binding.RestoreBindingOrValue
    }
    TestCase {
        name: "PanelLight"
        when: windowShown
        function test_dockShadow_data() {
            return [{tag:"dark", bright:false}, {tag:"light", bright:true}]
        }
        function test_dockShadow(data) {
            const shade = light.children.find(c => c.opticalRim !== undefined)
            verify(!!shade)
            const previous = light.preferences
            const oldDock = view.dock
            try {
                view.dock = true
                light.Kirigami.Theme.textColor = data.bright ? "#222222" : "#eeeeee"
                light.preferences = {enabled:true, opticalGlass:true, glassStatus:"ready", clearDock:true}
                tryVerify(() => shade.available && shade.height === 64)
                let ready = false
                function painted() { ready = true }
                shade.painted.connect(painted)
                try {
                    shade.requestPaint()
                    tryVerify(() => ready)
                } finally {
                    shade.painted.disconnect(painted)
                }
                const ctx = shade.getContext("2d")
                // getImageData addresses the physical backing texture.
                const scale = shade.Screen.devicePixelRatio
                if (data.bright) {
                    // Definition comes from the outer shadow. The canvas
                    // must be fully cut out at the top of the glass.
                    const edge = Math.round(8*scale)
                    const top = ctx.getImageData(Math.floor(shade.width*scale/2),0,1,edge+2)
                    const alpha = Array.from({length:edge+2}, (_,i) => top.data[4*i+3])
                    verify(Math.max(...alpha) >= 15 && Math.max(...alpha) <= 31, "Top shadow: "+alpha)
                    compare(alpha[edge+1],0)
                }
                const start = Math.floor((shade.height-8)*scale)-1
                const count = Math.floor(shade.height*scale)-start
                const strip = ctx.getImageData(Math.floor(shade.width*scale/2),start,1,count)
                const samples = Array.from({length:count}, (_,i) => strip.data[4*i+3])
                compare(samples[0],0)
                const peak = samples.indexOf(Math.max(...samples))
                verify(peak === 1 || peak === 2)
                for (let i=peak+1; i<samples.length; ++i)
                    verify(samples[i] <= samples[i-1]+1, "Shadow bands: "+samples)
            } finally {
                light.Kirigami.Theme.textColor = undefined
                light.preferences = previous
                view.dock = oldDock
            }
        }
        function test_horizontalGlint() {
            const glow = showGlint.target
            verify(!!glow)
            let paints = 0
            function painted() { ++paints }
            glow.paint.connect(painted)
            const initialWidth = view.width
            try {
                view.width = 900
                // Isolate Canvas caching from hover animations and system speed.
                showGlint.when = true
                glow.follow(200, 18)
                tryVerify(() => paints > 0)
                wait(40)
                paints = 0
                const start = glow.x
                for (let x = 208; x <= 488; x += 8) glow.follow(x, 18)
                compare(glow.x, start + 288)
                wait(50)
                compare(paints, 0)
                glow.follow(488.5, 18)
                tryVerify(() => paints > 0)
                paints = 0
                glow.follow(15, 18)
                tryVerify(() => paints > 0)
            } finally {
                glow.paint.disconnect(painted)
                showGlint.when = false
                view.width = initialWidth
            }
        }
        function test_opticalBacking_data() {
            return [{tag:"dark", bright:false}, {tag:"light", bright:true}]
        }
        function test_opticalBacking(data) {
            view.floatingness = 1
            view.panelOpacity = 0
            view.dock = true
            const base = {enabled: true, opticalGlass: true, glassStatus: "ready", glass: 75}
            const clear = Object.assign({},base,{clearDock:true})
            try {
                light.Kirigami.Theme.textColor = data.bright ? "#222222" : "#eeeeee"
                compare(light.light, data.bright)
                light.preferences = base
                verify(light.optical)
                const dockAlpha = light.targetAlpha
                fuzzyCompare(dockAlpha,light.light ? .125 : .21,.0001)
                light.preferences = clear
                compare(light.targetAlpha, 0)
                const shadow = light.children.find(c => c.definedEdge !== undefined)
                const rim = light.children.find(c => c !== shadow && c.rounding !== undefined)
                verify(!!rim && !rim.visible)
                const wash = light.children.find(c => c.fallbackAlpha !== undefined)
                verify(!!wash)
                for (const bottom of [true, false]) {
                    view.dock = bottom
                    tryCompare(glass, "opacity", 0)
                    const pigment = bottom ? .032 : .040
                    for (const strength of [60, 140, 75]) {
                        light.preferences = Object.assign({},clear,{glass:strength})
                        fuzzyCompare(wash.body.a, pigment * strength / 75, .001)
                    }
                    for (const fraction of [1, .5, .01, 0, .25, 1]) {
                        view.floatingness = fraction
                        compare(light.targetAlpha, 0)
                        compare(glass.opacity, 0)
                        // Only the compositor lights the edge of a clear bar.
                        verify(!wash.gradient)
                        compare(wash.color, wash.body)
                        fuzzyCompare(wash.color.a, pigment, .001)
                        compare(wash.opacity, 1)
                        fuzzyCompare(shadow.opacity, fraction * (bottom ? 1 : .5), .0001)
                        if (fraction === 0) {
                            if (bottom) compare(wash.bottomLeftRadius, 0)
                            else compare(wash.topRightRadius, 0)
                        }
                    }
                    view.floatingness = 0
                    view.panelOpacity = 1
                    verify(!light.clearBar)
                    compare(wash.opacity, 0)
                    verify(!wash.gradient)
                    compare(solid.opacity, 1)
                    view.panelOpacity = 0
                    tryCompare(glass, "opacity", 0)
                }
                view.dock = true
                view.floatingness = 1
                compare(light.targetAlpha, 0)
                for (const disabled of [{enabled:false},{opticalGlass:false},
                                          {glassStatus:"unavailable"},{fullscreenGame:true}]) {
                    light.preferences = Object.assign({},clear,disabled)
                    verify(!light.optical)
                    verify(light.targetAlpha > dockAlpha)
                    compare(shadow.opacity, 1)
                    compare(rim.visible, data.bright)
                    compare(rim.opacity, 1)
                }
                light.preferences = clear
                view.dock = false
                compare(light.targetAlpha, 0)
                light.preferences = base
                verify(light.targetAlpha > dockAlpha)
                compare(shadow.opacity, .5)
                verify(!rim.visible)
                light.preferences = Object.assign({},base,{adaptiveGlass:false})
                fuzzyCompare(light.targetAlpha,dockAlpha,.0001)
                for (const disabled of [{enabled:false},{opticalGlass:false},
                                          {glassStatus:"unavailable"},{fullscreenGame:true}]) {
                    light.preferences = Object.assign({},base,disabled)
                    verify(!light.optical)
                    verify(light.targetAlpha > dockAlpha)
                    compare(shadow.opacity, .5)
                    compare(rim.visible, data.bright)
                    compare(rim.opacity, 1)
                }
            } finally {
                light.Kirigami.Theme.textColor = undefined
                light.preferences = {}
                view.dock = false
            }
        }
        function test_attachAndRelease() {
            for (const dock of [false, true]) {
                view.dock = dock
                for (const fraction of [1, .75, .5, .25, 0, .5, 1]) {
                    view.floatingness = fraction
                    for (const opacity of [0, .5, 1, 0]) {
                        view.panelOpacity = opacity
                        const face = opacity === 1 ? solid : glass
                        compare(light.face, face)
                        compare(light.mapToItem(view, 0, 0), Qt.point(face.x, face.y))
                        compare(light.width, face.width)
                        compare(light.height, face.height)
                        compare(light.topEdge, dock || fraction > 0)
                        compare(light.leftEdge, dock || fraction > 0)
                        compare(light.bottomEdge, !dock || fraction > 0)
                        compare(light.rightEdge, true)
                        compare(solid.opacity, 1)
                        compare(hostItem.width, 236)
                    }
                }
            }
        }
    }
}
