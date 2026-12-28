pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import "Weather"
import "Weather/Forecast.js" as Forecast

// Keep the panel slot, compact temperature, configuration and Plasma popup.
// Never send a station selected for a different weather service to Open-Meteo.
QtObject {
    id: bridge
    required property var applet
    required property bool enabled
    readonly property var nativeView: applet?.fullRepresentationItem ?? null
    readonly property var popup: nativeView?.Window.window ?? null
    readonly property var place: applet?.weatherProvider === "openmeteo"
        ? Forecast.kdeStation(applet.weatherPlaceInfo, applet.plasmoid?.configuration?.placeDisplayName) : null
    readonly property bool attached: enabled && !!place && !!nativeView?.parent &&
        popup instanceof PlasmaCore.AppletPopup && (popup.appletInterface === applet ||
            (!!applet.compactRepresentationItem && popup.visualParent === applet.compactRepresentationItem))
    // Older Open-Meteo ions can return a temperature but no symbol (WMO 77, 99).
    // Read the original Plasma icon, never the source overridden below.
    readonly property var compact: applet?.compactRepresentationItem ?? null
    // The square badge is itself an Icon. The text layout contains one.
    readonly property var iconItem: compact?.item instanceof Kirigami.Icon ? compact.item
        : compact?.item?.children.find(child => child instanceof Kirigami.Icon) ?? null
    readonly property bool hasReading: enabled && !!place && !!iconItem &&
        Number.isFinite(compact?.lastObservation?.temperature)
    readonly property bool missingIcon: hasReading &&
        ["", "-symbolic", "weather-none-available", "weather-none-available-symbolic"].includes(applet.plasmoid?.icon ?? "")
    property WeatherSource dataSource: WeatherSource {
        station: bridge.place
        active: bridge.missingIcon || (bridge.attached && !!bridge.popup?.visible)
        intervalMinutes: bridge.applet?.updateInterval || 30
    }
    // A missing theme asset should not imply a particular weather condition.
    property Binding fallbackIcon: Binding {
        target: bridge.iconItem
        property: "fallback"
        when: bridge.hasReading
        value: "temperature-normal-symbolic"
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding forecastIcon: Binding {
        target: bridge.iconItem
        property: "source"
        when: bridge.missingIcon
        value: (!bridge.dataSource.problem && !bridge.dataSource.loading &&
                bridge.dataSource.report?.condition?.icon) || "temperature-normal-symbolic"
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Loader presentation: Loader {
        parent: bridge.attached ? bridge.nativeView.parent : null
        anchors.fill: parent
        z: 1
        active: bridge.attached
        sourceComponent: WeatherView {
            provider: bridge.dataSource
        }
    }
    readonly property bool ready: attached && presentation.status === Loader.Ready
    readonly property var content: presentation.item
    property Binding hideDefault: Binding {
        target: bridge.nativeView
        property: "visible"
        when: bridge.ready
        value: false
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding minWidth: Binding {
        target: bridge.nativeView?.Layout ?? null
        property: "minimumWidth"
        when: bridge.ready
        value: Math.round(364 * (bridge.content?.unitScale || 1))
        restoreMode: Binding.RestoreBindingOrValue
    }
    property Binding minHeight: Binding {
        target: bridge.nativeView?.Layout ?? null
        property: "minimumHeight"
        when: bridge.ready
        value: Math.round(300 * (bridge.content?.unitScale || 1))
        restoreMode: Binding.RestoreBindingOrValue
    }
}
