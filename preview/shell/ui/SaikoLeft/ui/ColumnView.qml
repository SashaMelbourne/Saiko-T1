// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import "SaikoType.js" as T1

Item {
    id: rail
    readonly property int backingCount: lab?.backingCount ?? 0
    readonly property bool inMenu: typeof dockPanel !== "undefined" && !!dockPanel?.logoExpanded
    readonly property bool openReadings: lab?.readingsVisible ?? false
    readonly property bool openNotices: !!lab?.noticesVisible && !!trayPanel?.noticesAvailable
    property int viewWidth: Screen.width
    property int bottomY: height - 56
    readonly property bool light: profile.theme === "light"
    readonly property color ink: T1.panelInk(profile)
    readonly property real body: Math.max(1, Math.min(264, width - 32))
    readonly property int readingsHeight: height < 512 ? 36 : 44
    readonly property int widgetX: Math.floor((width - body) / 2) - 6
    readonly property int widgetY: bottomY - readingsHeight
    // Keep a full app row and media controls on short screens. A round
    // notification button can share the monitor row without moving the tray.
    readonly property bool sharedRow: openReadings && openNotices && bottomY < 450
    // The user's fixed Plasma tray may be narrower than the app shelf.
    // Every row in the plate follows that tray, including on wider rails.
    property int controlWidth: body + 12
    readonly property int controlX: Math.floor((width - controlWidth) / 2)
    readonly property int noticeWidth: sharedRow ? (controlWidth >= 180 ? 58 : 36) : controlWidth
    // The pinned row has its own Wayland window. Return it before the
    // foreground switches to Devices, allowing for the native layout pass.
    readonly property bool gameReadings: game.visible && !game.historyShown && !game.trading && openReadings && game.panel.hasMetricSpace
    readonly property int attention: game.model.cpuHot ? 1 : game.model.gpuHot ? 2 : 0
    readonly property rect gameGlassRect: game.visible ? Qt.rect(game.x-6,game.y,game.width+12,game.height)
        : devicesGlassRect
    readonly property rect detailGlassRect: detail.visible ? Qt.rect(detail.x-6+game.panel.inset,detail.y,detail.width+12-2*game.panel.inset,detail.height) : game.visible ? devicesGlassRect : Qt.rect(0,0,0,0)
    readonly property rect readingsRect: gameReadings ? Qt.rect(game.x-6,game.y+40,game.width+12,57) : Qt.rect(controlX, widgetY,
        controlWidth - (sharedRow ? noticeWidth + 8 : 0), readingsHeight)
    readonly property rect noticesRect: !openNotices ? Qt.rect(0,0,0,0) : Qt.rect(
        controlX + controlWidth - noticeWidth,
        widgetY - (openReadings && !gameReadings && !sharedRow ? readingsHeight : 0),
        noticeWidth, readingsHeight)
    // Mirror ControlGlass, including its auto-hidden history row. The
    // notification window stays mapped even while its exposed height is zero.
    readonly property bool autoHideNotice: openNotices && !sharedRow && readingsHeight === 44
    property real noticeReveal: !autoHideNotice || !!trayPanel?.quiet || (trayPanel?.unread ?? 0) > 0 ? 1 : 0
    Behavior on noticeReveal {
        enabled: (profile.motion ?? 100) > 0 && Kirigami.Units.shortDuration > 0
        NumberAnimation { duration: Math.round(Kirigami.Units.longDuration * 1.35); easing.type: Easing.InOutCubic }
    }
    readonly property int controlsTop: bottomY - (openReadings && !gameReadings ? readingsHeight : 0)
        - (openNotices && !sharedRow ? Math.round(noticeReveal * readingsHeight) : 0)
    // Keep clock and task capacity independent of the currently loaded card.
    // Allocate against the tallest stack before computing the paging budget.
    readonly property int reservedTop: bottomY - readingsHeight * ((openReadings ? 1 : 0)
        + (openNotices && !sharedRow ? 1 : 0))
    readonly property int deviceGap: 10
    readonly property int playerBottom: Math.min(reservedTop, devicesRect.height ? devicesRect.y : reservedTop) - 16
    readonly property int minPlayerGap: 12
    readonly property int playerGap: Math.max(minPlayerGap,
        Math.min(24, playerBottom - apps.y - apps.rowHeight - music.controlsHeight))
    readonly property int gridOffset: 48
    readonly property int headerGap: 24
    // Only the clock can shrink. Reserve one complete task row and transport
    // controls before fitting the cover and track information into any surplus.
    readonly property int lastLauncherY: reservedTop - 16 - gridOffset - apps.rowHeight
        - minPlayerGap - (music.available ? music.controlsHeight : 0)
    readonly property int dockHeight: Math.round(apps.height > 0 ? 4 + 48 + apps.height + 8 : 48)
    readonly property int shelfSpace: typeof fileShelf !== "undefined" ? (fileShelf?.occupied ?? 0) : 0
    // Reserve room only while there is something to show. A short screen
    // keeps the controls and one full task row; its shelf opens alongside.
    readonly property bool beside: playerBottom - apps.y - apps.rowHeight
        - (music.available ? music.controlsHeight : 0) < 104 + 20 + playerGap
    readonly property int shelfReserve: beside || !shelfSpace ? 0 : shelfSpace + 20
    readonly property rect shelfRect: Qt.rect(beside ? width + 6 : widgetX,
        beside ? Math.max(0, Math.min(height - 112, apps.y)) : launchY - 4 + dockHeight + 12,
        body + 12, 112)
    // Keep launch targets fixed while apps open or disappear on desktop changes.
    readonly property int launchY: Math.round(Math.max(
        clock.y + clock.height + desks.height + headerGap,
        Math.min(.44 * height, bottomY - 212 - 53 - 20 - 2*apps.rowHeight)))
    readonly property color accent: appHeader.actionInk
    readonly property rect pagerRect: Qt.rect(desks.x, desks.y, desks.width, desks.height)
    readonly property string metrics: JSON.stringify({ inMenu, width, height, deviceHeight: devicesRect.height, deviceY: devicesRect.y, fortniteHeight: game.height, gameReadings, attention, fortniteDetail: detail.height, launchY, bottomY, forecast: weather.height,
        tasks: apps.count, gridY: apps.y, x: apps.x, cell: apps.rowHeight, gridHeight: apps.height,
        desks: desks.count, activeDesk: desks.currentIndex, deskY: desks.y + desks.height/2,
        playerY: music.y, playerHeight: music.height, opened: openReadings, notices: openNotices,
        trayGap: bottomY-music.height-music.y })
    // Only the occupied gap is masked. No new window, strut or dock target.
    FortniteHost {
        id: game
        backingCount: rail.backingCount
        theme: profile
        contextSlot: detail
        readingsPinned: true
        // Native RC2 relocates the existing row when pinned. In unpinned mode
        // use the very same component/source inside the existing HUD mask.
        Loader {
            objectName: "sessionSensors"
            active: game.visible && !game.historyShown && !rail.openReadings && game.panel.hasMetricSpace
            x: -6; y: 40; width: game.width + 12; height: 57
            sourceComponent: Readings { sessionHud: true; attention: rail.attention }
        }
        sensors: lab?.thermalSource ?? null
        x: Math.round((rail.width - width) / 2)
        width: rail.body
        room: Math.floor(desks.y - clock.y - clock.height - 56)
        y: Math.round(clock.y + clock.height + 24 + Math.max(0, room - 342) / 2)
    }
    // A separate child keeps the gap out of the native input mask.
    Item {
        id: detail
        clip:true
        objectName: "fortniteDetail"
        x: game.x
        y: game.y + game.panel.contextTop
        width: game.width
        height: game.panel.contextHeight
        visible: rail.backingCount>1 && game.visible && height > 0
    }
    // RC2 already keeps two R24 backing surfaces. Reuse the free one.
    // The host commits input from visible children when metrics changes.
    readonly property rect devicesRect: devices.visible && devices.height>0
        ? Qt.rect(devices.x,devices.y,devices.width,devices.height) : Qt.rect(0,0,0,0)
    // The full slot remains in the input/reserved geometry; the footer is outside the R24 glass.
    function devicePlateOnRail(plate): rect {
        return devicesRect.width > 0 && plate && plate.width > 0 && plate.height > 0
            ? Qt.rect(devicesRect.x+plate.x, devicesRect.y+plate.y, plate.width, plate.height) : Qt.rect(0,0,0,0)
    }
    readonly property rect devicesGlassRect: devicePlateOnRail(devices.item?.activePlate)
    // The effect receives both whole shapes plus the stationary viewport
    // together as one snapshot; fallback is the old full active plate.
    readonly property bool carouselRequested: devices.visible && !game.visible && !!devices.item?.carouselEnabled
    readonly property string carouselGeometry: {
        if (!carouselRequested) return ""
        const page=devices.item
        const rects=page.wholePlates.map(r=>[devices.x+r.x,devices.y+r.y,r.width,r.height])
        return JSON.stringify({viewport:[devices.x,devices.y,devices.width,page.usageHeight],cards:rects})
    }
    Loader {
        id: devices
        objectName: "sideDevices"
        // The two layer-shell buffers are committed independently of the
        // text. Move at minimum opacity rather than animating their margins.
        opacity: game.trading ? .16 : 1
        enabled: !game.trading
        Behavior on opacity {
            enabled: game.fadeOut > 0
            NumberAnimation { duration: game.trading ? game.fadeOut : game.fadeIn; easing.type: game.trading ? Easing.InOutCubic : Easing.OutCubic }
        }
        readonly property var theme: profile
        readonly property color accent: rail.accent
        readonly property bool separateBackings: rail.backingCount >= 2 && !game.visible
        readonly property bool carouselReady: lab?.carouselReady ?? false
        // Do not feed the card's implicitHeight back into its page size.
        // Leave one complete task row and the player's transport controls.
        readonly property int lowerRoom: rail.reservedTop - rail.deviceGap - 16
            - rail.launchY - rail.gridOffset - apps.rowHeight - rail.minPlayerGap
            - (music.available ? music.controlsHeight : 0)
        readonly property int room: Math.floor(Math.min(Math.max(rail.width+12,196)-16, lowerRoom))
        x: rail.controlX
        y: rail.controlsTop - (item?.carouselEnabled ? 0 : rail.deviceGap) - height
        width: rail.controlWidth
        height: item?.implicitHeight ?? 0
        active: rail.backingCount > (game.visible ? 1 : 0) && rail.visible && !!rail.Window.window?.visible && width>=134 && room>=96
        visible: active && !detail.visible && !(game.model.canWait && (game.model.waiting || game.model.hot)) && height>0
        source: "DeviceUsageCarousel.qml"
    }
    Launcher {
        id: appHeader
        fortnite: game.model
        objectName: "sideMenuAnchor"
        enabled: !rail.inMenu
        opacity: rail.inMenu ? 0 : 1
        x: Math.floor((parent.width-width)/2)
        y: rail.launchY
        width: rail.body
        height: 40
    }
    ClockBlock {
        id: clock
        objectName: "sideClock"
        width: rail.body
        height: implicitHeight
        x: (parent.width-width)/2
        y: 0
        weatherHeight: weather.height
        popupOpen: clockPanel?.clockPopupOpen ?? false
        maxHeight: rail.lastLauncherY - rail.headerGap - desks.height
        wallpaperUrl: rail.wallpaperUrlForClock
        viewportWidth: rail.viewWidth
        viewportHeight: rail.height
        leftOffset: x
        topOffset: y
        light: rail.light
        ink: rail.ink
        optics: profile
        onCalendarActivated: clockPanel?.toggleCalendar()
    }
    readonly property url wallpaperUrlForClock: wallpaperUrl
    WeatherLine {
        id: weather
        weather: clockPanel
        width: visible ? clock.width : 0
        height: implicitHeight
        x: clock.x
        y: clock.y + clock.timeBottom
        ink: rail.ink
    }
    Desktops {
        id: desks
        controller: lab
        outputName: Screen.name
        x: Math.round((parent.width - width) / 2)
        y: rail.launchY - height - 14
        width: Math.min(rail.body + 12, implicitWidth)
        height: implicitHeight
        ink: T1.foreground(rail.light)
        // Soften the white silhouettes without fading the selected desktop.
        windowOpacity: rail.light ? 1 : .58
    }
    TaskGrid {
        id: apps
        opacity: rail.inMenu ? 0 : 1
        enabled: !rail.inMenu
        x: Math.round((parent.width-width)/2)
        y: rail.launchY + rail.gridOffset
        width: rail.body
        height: implicitHeight
        pins: pinned
        wheelEnabled: profile.dockWheel !== false
        motion: profile.motion ?? 100
        light: rail.light
        ink: T1.foreground(rail.light)
        brightActions: appHeader.brightPanel || (!rail.light && appHeader.luminance(appHeader.markInk) < .49)
        accent: rail.accent
        maxGridHeight: Math.max(rowHeight, Math.floor((music.y - y - rail.playerGap - rail.shelfReserve) / rowHeight) * rowHeight)
    }
    MiniPlayer {
        id: music
        x: Math.round((parent.width-width)/2)
        y: rail.playerBottom - height
        width: rail.body
        height: implicitHeight
        ink: rail.ink
        feedbackInk: T1.foreground(rail.light)
        // Keep at least one full, scrollable row above the player on shorter outputs.
        maxHeight: rail.playerBottom - apps.y - apps.rowHeight - rail.playerGap - rail.shelfReserve
        wheelEnabled: profile.playerWheel !== false
    }
}
