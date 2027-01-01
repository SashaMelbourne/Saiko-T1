// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import QtQuick.Templates as T
import QtQuick.Controls as Controls
import org.kde.plasma.clock as PlasmaClock
import "NativeClock" as Native

Item {
    id: root
    property bool light: false
    property color ink: T1.foreground(light)
    property url wallpaperUrl
    property real viewportWidth: Screen.width
    property real viewportHeight: Screen.height
    property real leftOffset: 0
    property real topOffset: 0
    property var optics: ({})
    property real weatherHeight: 0
    property bool popupOpen: false
    signal calendarActivated()
    property real maxHeight: Infinity
    // Reserve the forecast below the clock. Positions of both glass faces
    // are independent of the forecast text and the date's width.
    readonly property int stackedSize: Math.min(T1.clock.sizeLimit, Math.floor(width * .552))
    readonly property int pitch: Math.round(stackedSize * .802)
    readonly property int stackedTop: 50 - Math.round(stackedSize * .204)
    readonly property int stackedHeight: stackedTop + pitch + Math.ceil(stackedSize * 1.02)
    readonly property bool stacked: maxHeight >= stackedHeight + weatherHeight
    readonly property int headerBottom: dateButton.y + dateButton.height
    readonly property int compactSize: Math.max(12, Math.floor(Math.min(width * .33,
        (maxHeight - headerBottom - weatherHeight) * 100 / Math.max(1, face.height))))
    // KWin owns the live backdrop. The ordinary text is both the Qt
    // antialiased glyph mask and the fallback if the optional effect is idle.
    // This indexed file is the same Geist variable font as kit/fonts/Geist.ttf.
    FontLoader { id: geist; source: Qt.resolvedUrl("Fortnite-Geist.ttf") }
    readonly property bool glassActive: !!clockScene.item?.bound
    Loader {
        id: clockScene
        active: root.visible && root.width > 0 && (root.optics?.opticalGlass ?? true)
        source: Qt.resolvedUrl("../../ClockScene/Link.qml")
        readonly property string geometry: JSON.stringify({
            width: Math.round(root.width + 2 * root.leftOffset),
            top: root.headerBottom,
            bottom: Math.floor(root.timeBottom),
            hour: [hour.x, hour.y, hour.width, hour.height],
            minute: root.stacked ? [minute.x, minute.y, minute.width, minute.height] : [],
            optics: [hour.depth, hour.bend, hour.frost, hour.reflections],
            material: [hour.density, hour.glint ? 1 : 0, root.light ? 1 : 0, hour.color.a]
        })
        onLoaded: item.settings = Qt.binding(() => clockScene.geometry)
    }
    readonly property int timeBottom: stacked ? stackedHeight : headerBottom + Math.ceil(hour.implicitHeight)
    implicitHeight: timeBottom + weatherHeight

    PlasmaClock.Clock { id: clock; trackSeconds: false }

    FontMetrics {
        id: face
        font.family: hour.font.family
        font.weight: hour.font.weight
        font.pixelSize: 100
    }

    Item {
        id: output
        width: root.viewportWidth
        height: root.viewportHeight
        x: -root.leftOffset
        y: -root.topOffset
        component GlassFace: Native.GlassClock {
            id: digits
            required property bool lower
            readonly property bool useGeist: root.glassActive && geist.status === FontLoader.Ready
            // Sidebearings of the bundled Geist 600 tabular digits, units per 1000 em.
            // Keep the black-to-black separation stable for wide 08 and narrow 11.
            readonly property real tracking: {
                if (!useGeist || !root.stacked || !/^[0-9]{2}$/.test(text)) return -.027
                const left = [36,91,50,40,27,42,46,53,26,44]
                const right = [36,91,49,39,26,41,45,53,26,44]
                return (61 - right[Number(text[0])] - left[Number(text[1])]) / 1000
            }
            objectName: lower ? "minuteGlassDigits" : "compactGlassDigits"
            visible: !lower || root.stacked
            x: -output.x + (root.width - width) / 2
            y: {
                const original = root.stackedTop + (lower ? root.pitch : 0)
                if (!root.stacked) return -output.y + root.headerBottom
                if (!useGeist) return -output.y + original
                // Keep the block stationary. Geist rises .726 em above the
                // baseline and overshoots it by .016 em on round figures.
                const mid = root.stackedTop + .97 * digitSize + root.pitch / 2
                const step = Math.round(digitSize * .85)
                return -output.y + mid + (lower ? step : -step) * .5 - baselineOffset
            }
            surface: output
            wallpaper: null
            light: root.light
            optical: false
            density: ((root.optics?.glass ?? 75) - 60) / 80
            depth: (root.optics?.glassDepth ?? 80) / 100
            bend: (root.optics?.refraction ?? 90) / 100
            frost: (root.optics?.glassBlur ?? 35) / 100
            reflections: (root.optics?.reflections ?? 65) / 100
            glint: root.optics?.glint ?? true
            color: root.ink
            digitSize: root.stacked ? root.stackedSize : root.compactSize
            font.family: useGeist ? geist.name : T1.clockFamily
            font.weight: useGeist ? Font.DemiBold : T1.clock.weight
            font.variableAxes: ({ "wght": useGeist ? 600 : T1.clock.axis })
            font.features: ({ "tnum": 1 })
            font.letterSpacing: digitSize * tracking
            renderType: optical ? Text.NativeRendering : Text.QtRendering
            renderTypeQuality: Text.VeryHighRenderTypeQuality
            text: Qt.formatTime(clock.dateTime, !root.stacked ? "HH:mm" : lower ? "mm" : "HH")
        }
        GlassFace { id: hour; lower: false }
        GlassFace { id: minute; lower: true }
    }

    T.AbstractButton {
        id: dateButton
        objectName: "compactCalendarButton"
        x: 0
        y: root.stacked && root.weatherHeight > 0 ? 12 : 6
        width: root.width
        height: 36
        hoverEnabled: true
        padding: 0
        focusPolicy: Qt.StrongFocus
        Accessible.name: calendar.fullDate
        Item {
            id: tipAnchor
            x: dateButton.width + 10
            y: Math.round((dateButton.height - hint.implicitHeight) / 2) - 1
            width: 1
            height: 1
        }
        Controls.ToolTip {
            id: hint
            popupType: Controls.Popup.Window
            parent: tipAnchor
            x: 0
            y: 0
            delay: 450
            visible: dateButton.visible && dateButton.enabled && !dateButton.down
                && !root.popupOpen && (dateButton.hovered || dateButton.visualFocus)
            text: calendar.fullDate
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        onClicked: root.calendarActivated()
        opacity: down ? .7 : 1
        contentItem: Native.ClockDate {
            id: calendar
            objectName: "compactCalendarLine"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            screenHeight: root.viewportHeight
            day: clock.dateTime
            function dateLabel(format: var): string {
                const line = day.toLocaleDateString(Qt.locale(), format)
                return line.charAt(0).toLocaleUpperCase() + line.slice(1)
            }
            readonly property string fullDate: dateLabel(Locale.LongFormat)
            text: dateLabel(width < 86 ? "d MMM" : "ddd, d MMM")
            color: root.ink
            font.pixelSize: T1.calendar.size
            font.weight: T1.calendar.weight
            minimumPixelSize: 11
            fontSizeMode: Text.HorizontalFit
        }
    }
    Item {
        y: root.headerBottom
        width: root.width
        height: Math.max(0, root.timeBottom - y)
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: root.calendarActivated() }
    }
}
