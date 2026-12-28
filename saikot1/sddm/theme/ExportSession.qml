// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick

// Build-time bridge from the actual login controls to the KDE SVG icon pack.
LoginGlyph {
    id: icon
    glyph: ""
    Component.onCompleted: {
        const paths = {}
        for (const name of ["system-suspend", "system-hibernate", "system-reboot",
                            "system-shutdown", "system-user-prompt", "system-user-list"]) {
            icon.glyph = name
            if (!icon.drawing || !(icon.weight > 0)) throw new Error("Missing " + name)
            paths[name] = {d: icon.drawing, weight: icon.weight}
        }
        console.log(JSON.stringify(paths))
        Qt.callLater(Qt.quit)
    }
}
