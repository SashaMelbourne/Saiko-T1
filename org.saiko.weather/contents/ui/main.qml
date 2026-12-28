pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtCore as Core
import org.kde.kirigami as K
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.extras as PlasmaExtras
import "Weather"
import "Weather/Forecast.js" as Forecast
import "Language.js" as Lang

PlasmoidItem {
    id: root
    PanelPopupMotion { standalone: root }
    preferredRepresentation: compactRepresentation
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    readonly property var config: Plasmoid.configuration
    readonly property var reading: stream.report
    readonly property bool vertical: Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property string degrees: reading ? reading.degrees.replace("°"," °C") : ""
    readonly property bool configured: !!stream.station
    readonly property font digitFont: Qt.font({family:"Noto Sans",pointSize:9,weight:500,kerning:false})
    readonly property int slot: !vertical && configured ? 28+Math.ceil(metrics.advanceWidth) : 26
    TextMetrics { id: metrics; font: root.digitFont; text:"−88 °C" }
    Layout.minimumWidth: vertical ? 20 : slot
    Layout.preferredWidth: slot
    Layout.maximumWidth: vertical ? Infinity : slot
    Layout.fillHeight: true
    toolTipMainText: configured ? stream.station.name : Lang.pick("Выбрать город", "Choose a city")
    toolTipSubText: stream.problem || (reading ? reading.condition.text + " · " + degrees : "")
    // A managed panel is recreated by KDE when a global theme is reselected.
    // Store only its explicit selection. User-placed instances keep their own city.
    Core.Settings {
        id: memory
        location: Core.StandardPaths.writableLocation(Core.StandardPaths.GenericConfigLocation)+"/saiko-t1/weather.ini"
        property string place: ""
    }
    WeatherSource {
        id: stream
        station: Forecast.readStation(root.config?.managedWeather ? memory.place : root.config?.station)
    }
    compactRepresentation: MouseArea {
        implicitWidth: root.slot
        implicitHeight: 32
        cursorShape: Qt.PointingHandCursor
        Accessible.role: Accessible.Button
        Accessible.name: root.toolTipMainText+" "+root.toolTipSubText
        Accessible.onPressAction: root.expanded=!root.expanded
        onClicked: root.expanded=!root.expanded
        Row {
            anchors.centerIn: parent
            spacing: 6
            WeatherIcon {
                anchors.verticalCenter: parent.verticalCenter
                extent: 22
                glyph: root.reading?.condition?.icon || (root.configured ? "view-refresh-symbolic" : "find-location-symbolic")
            }
            Text {
                visible: root.configured && !root.vertical
                anchors.verticalCenter: parent.verticalCenter
                font: root.digitFont
                fontSizeMode: Text.Fit
                color: K.Theme.textColor
                text: root.degrees || "—"
            }
        }
    }
    fullRepresentation: PlasmaExtras.Representation {
        implicitWidth: body.implicitWidth
        implicitHeight: body.implicitHeight
        Layout.preferredWidth: implicitWidth
        Layout.preferredHeight: implicitHeight
        Layout.minimumWidth: Math.round(364*body.unitScale)
        Layout.minimumHeight: Math.round(300*body.unitScale)
        background: null
        WeatherView {
            id: body
            anchors.fill: parent
            provider: stream
            canSearch: true
            onSelected: city => {
                if (root.config.managedWeather) {
                    memory.place = JSON.stringify(city)
                    memory.sync()
                } else root.config.station = JSON.stringify(city)
            }
        }
    }
}
