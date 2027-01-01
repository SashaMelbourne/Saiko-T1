// SPDX-License-Identifier: GPL-2.0-or-later
.pragma library

// A QIcon already held by the model can keep its old pixmap after iconChanged.
// Give Kirigami the theme name only for managed marks. Preserve window art,
// favicons and explicit replacements from every other application.
function name(task) {
    if (!task) return ""
    const icon = task.decoration
    const key = typeof icon === "string" ? icon : icon?.name
    if (typeof key === "string" && key.length) {
        switch (key) {
        case "org.saiko.Focus":
        case "org.saiko.Focus.desktop":
        case "saiko-focus":
        case "start-here-saiko":
        case "org.saiko.T1Settings":
            return key
        default:
            return ""
        }
    }
    // Some TaskManager versions expose QIcon as an opaque value.
    const app = String(task.AppId || task.favoriteId || task.LauncherUrlWithoutIcon || "")
        .replace(/^applications:/, "").replace(/\.desktop$/, "")
    if (app === "org.saiko.Focus" || app === "org.saiko.T1Settings") return app
    return ""
}

function source(task) {
    return name(task) || (task?.decoration ?? "")
}
