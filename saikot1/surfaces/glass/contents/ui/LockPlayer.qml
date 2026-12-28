// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Qt5Compat.GraphicalEffects

// Position and paint the existing Breeze media row. Its Loader still owns
// the player, including the native playback actions, visibility and tab order.
Item {
    id: skin
    required property var host
    required property var player
    required property Item wallpaper
    required property QtObject settings
    readonly property var row: Array.from(player?.children ?? []).find(c => c instanceof RowLayout) ?? null
    readonly property var labels: Array.from(row?.children ?? []).find(c => c instanceof ColumnLayout) ?? null
    readonly property var art: Array.from(row?.children ?? []).find(c => c instanceof Image) ?? null
    readonly property var actions: Array.from(row?.children ?? []).filter(c => c instanceof T.ToolButton)
    readonly property var titleItem: labels?.children[0] ?? null
    readonly property var artistItem: labels?.children[1] ?? null
    // LockGlass already checks the available space before loading LockLayout.
    readonly property bool compact: !!host && !!row && !!labels
    readonly property point offset: {
        let x = 0, y = 0
        for (let p = player?.parent; p && p !== host?.parent; p = p.parent) {
            x += p.x
            y += p.y
        }
        return Qt.point(x, y)
    }

    component Style: Binding {
        when: skin.compact && !!target
        restoreMode: Binding.RestoreBindingOrValue
    }

    Style { target: skin.player; property: "x"; value: Math.round(28 - skin.offset.x) }
    Style { target: skin.player; property: "y"; value: Math.round((skin.host?.height ?? 0) - 72 - skin.offset.y) }
    Style { target: skin.player; property: "width"; value: 268 }
    Style { target: skin.player; property: "height"; value: 44 }
    Style { target: skin.row; property: "anchors.margins"; value: 6 }
    Style { target: skin.labels?.Layout ?? null; property: "leftMargin"; value: 5 }
    Style { target: skin.labels?.Layout ?? null; property: "rightMargin"; value: 4 }
    Style { target: skin.labels?.Layout ?? null; property: "minimumWidth"; value: 0 }
    Style { target: skin.titleItem; property: "font.pointSize"; value: 10 }
    Style { target: skin.titleItem; property: "font.weight"; value: Font.DemiBold }
    Style { target: skin.titleItem; property: "color"; value: "white" }
    Style { target: skin.artistItem; property: "font.pointSize"; value: 8.5 }
    Style { target: skin.artistItem; property: "color"; value: "white" }
    Style { target: skin.art; property: "fillMode"; value: Image.PreserveAspectCrop }
    // Keep the mask on the wallpaper. A media delegate may be destroyed
    // synchronously on player exit, including its own Qt Quick layer.
    OpacityMask {
        parent: skin.host
        z: 3
        visible: skin.compact && !!skin.art?.visible
        opacity: skin.host?.mainStack?.opacity ?? 0
        enabled: false
        Accessible.ignored: true
        x: 34 + (skin.art?.x ?? 0)
        y: (skin.host?.height ?? 0) - 66
        width: 32
        height: 32
        source: ShaderEffectSource {
            sourceItem: skin.compact ? skin.art : null
            hideSource: skin.compact
        }
        maskSource: Rectangle { width: 32; height: width; radius: 8 }
    }

    Repeater {
        model: skin.actions
        delegate: Item {
            id: control
            required property var modelData
            required property int index
            readonly property int side: index === 1 ? 32 : 28
            readonly property int iconSize: index === 1 ? 20 : 16
            Style { target: control.modelData?.Layout ?? null; property: "preferredWidth"; value: control.side }
            Style { target: control.modelData?.Layout ?? null; property: "preferredHeight"; value: control.side }
            Style { target: control.modelData; property: "icon.width"; value: control.iconSize }
            Style { target: control.modelData; property: "icon.height"; value: control.iconSize }
            Style { target: control.modelData; property: "icon.color"; value: "white" }
        }
    }

    // One passive backdrop under the whole row. No new controls or media model.
    LockLens {
        settings: skin.settings
        parent: skin.host
        x: 28
        y: (skin.host?.height ?? 0) - 72
        width: 268
        height: 44
        z: 2
        visible: skin.compact && !!skin.player?.visible && !!skin.row?.visible
        opacity: skin.host?.mainStack?.opacity ?? 0
        enabled: false
        Accessible.ignored: true
        radius: 16
        wallpaper: skin.wallpaper
        origin: Qt.point(x, y)
    }
}
