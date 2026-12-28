// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import org.kde.plasma.plasmoid

// Plasma provides the native controls and authenticates the user.
WallpaperItem {
    id: wallpaperRoot
    Glass {
        anchors.fill: parent
        lockScreen: true
        photoUrl: String(wallpaperRoot.configuration.Image || "")
        motion: wallpaperRoot.configuration.Motion ?? 100
        loginProgress: lockGlassLoader.item?.loginProgress ?? 0
        styledLock: lockGlassLoader.item?.compatible ?? false
        depthProgress: lockGlassLoader.active ? 1 : 0
    }
    Loader {
        id: lockGlassLoader
        anchors.fill: parent
        active: Qt.application.name === "kscreenlocker_greet"
        source: "LockGlass.qml"
    }
}
