// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtCore
import org.kde.plasma.workspace.dbus as DBus

// KWin samples the scene behind this dock. The desktop, menu, badges and
// other panels continue to use their normal QIcons, including on Light.
QtObject {
    id: ink
    property bool active: false
    property var bands: []
    readonly property bool ready: active && bands.length > 0
    function load(value: var): void {
        try {
            const rows = JSON.parse(String(value?.value ?? value ?? "[]"))
            bands = Array.isArray(rows) ? rows : []
        } catch (e) { bands = [] }
    }
    property DBus.Properties state: DBus.Properties {
        busType: DBus.BusType.Session
        service: ink.active ? "org.kde.KWin" : ""
        path: "/SaikoT1/DockInk"
        iface: "org.saiko.T1.DockInk"
        onRefreshed: ink.load(properties?.Bands)
        onPropertiesChanged: (iface, changed) => {
            if (iface === ink.state.iface && changed.Bands !== undefined) ink.load(changed.Bands)
        }
    }
    onActiveChanged: if (!active) bands = []

    function brightAt(x: real, y: real): bool {
        for (const [left, top, w, h, cols, bits] of bands) {
            if (x < left || x >= left+w || y < top || y >= top+h || !cols || !bits) continue
            const col = Math.floor((x-left)*cols/w)
            const row = Math.floor((y-top)*(bits.length/cols)/h)
            return bits[row*cols+col] === "1"
        }
        return false
    }

    function brightFor(item: Item): bool {
        if (!ready || !item || !item.Window.window) return false
        // Track the ancestors too: reordering, scrolling and resizing a
        // floating panel can move a glyph without changing its local x.
        let x = item.width/2
        let y = item.height/2
        for (let parent = item; parent; parent = parent.parent) {
            x += parent.x
            y += parent.y
        }
        return brightAt(x + item.Window.window.x, y + item.Window.window.y)
    }

    function alternate(task: var): string {
        if (!ready || !task) return ""
        // Only accept explicitly exported twins. Never infer a logo from
        // the colour of the window icon, title, display name or favicon.
        const launcher = String(task.LauncherUrlWithoutIcon ?? task.LauncherUrl ?? "")
        const app = String(task.AppId ?? "")
        const icon = task.decoration?.name ?? (typeof task.decoration === "string" ? task.decoration : "")
        for (let key of [icon, app, launcher.split(/[?#]/)[0].split(/[/:]/).pop()]) {
            if (!key || typeof key !== "string") continue
            key = key.replace(/\.desktop$/i, "")
            if (!/^[\w.+-]+$/.test(key)) continue
            const name = "saiko-dock-" + key
            const file = "icons/Saiko-Liquid-Glass/48x48/apps/" + name + ".png"
            if (StandardPaths.locate(StandardPaths.GenericDataLocation, file).toString()) return name
        }
        return ""
    }
}
