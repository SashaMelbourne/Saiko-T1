// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami

Item {
    id: host
    required property var theme
    required property var sensors
    required property int room
    property int backingCount: 2
    property bool readingsPinned: false
    property var fixture: null
    property alias model: sessionData
    property alias source: dataSource
    property alias panel: card
    property Item contextSlot: null
    signal discordRequested()
    FontLoader { source: Qt.resolvedUrl("Fortnite-Geist.ttf") }
    readonly property int fadeOut: card.animate ? Math.round(Kirigami.Units.shortDuration*.95) : 0
    readonly property int fadeIn: card.animate ? Math.round(Kirigami.Units.shortDuration*1.4) : 0
    // Only move Devices for a visible handoff. A hidden or off-screen
    // session must not disable the current list even for a single frame.
    readonly property bool trading: dataSource.switching && !sessionData.manual
        && (sessionData.running ? sessionData.shown
            : sessionData.surfaceVisible && sessionData.fits && sessionData.policy !== 2
              && dataSource.canPresent)
    opacity: trading && sessionData.shown ? .24 : 1
    Behavior on opacity {
        enabled: host.fadeOut>0 && host.visible
        NumberAnimation { duration: host.trading ? host.fadeOut : host.fadeIn; easing.type: host.trading ? Easing.InCubic : Easing.OutCubic }
    }
    readonly property bool historyShown: sessionData.historyShown
    visible: sessionData.shown || historyShown
    height: visible ? card.implicitHeight : 0
    FortniteSource {
        id: dataSource
        active: sessionData.optedIn
        thermalSource: host.sensors
        fixture: host.fixture
        monitor: sessionData.shown
        transitionMs: host.fadeOut
    }
    FortniteState {
        id: sessionData
        optedIn: host.theme?.gameStats === true
        feed: dataSource
        backingAvailable: host.backingCount > 0
        // Track the rail and its window, never our own visibility (bound to shown).
        // Keep window detection alive so the session clock survives a hidden rail.
        surfaceVisible: !!host.parent?.visible && !!host.Window.window?.visible
            && host.Window.window.visibility !== Window.Minimized
        availableHeight: host.backingCount>1 ? host.room : Math.min(host.room,229)
        availableWidth: host.width
        historySnapshot: host.theme.stats ?? ({})
        tipsFixture: host.fixture===null?null:(host.fixture?.tips??({}))
    }
    FortnitePanel {
        id: card
        session: sessionData
        slot: host.contextSlot
        readingsPinned: host.readingsPinned
        theme: host.theme
        discordLaunchAvailable: dataSource.discordRow >= 0
        width: host.width
        onOpenDiscord: {
            if (host.fixture !== null) host.discordRequested()
            else dataSource.showExistingDiscord()
        }
    }
}
