pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC
import org.kde.kirigami as K
import "../Language.js" as Lang

Item {
    id: view
    required property var provider
    property bool canSearch: false
    property bool searching: false
    property int page: 0
    signal selected(var city)
    readonly property var report: provider?.report ?? null
    readonly property bool location: canSearch && (!provider?.station || searching)
    readonly property color ink: K.Theme.textColor
    readonly property color muted: Qt.alpha(ink, .76)
    readonly property color wash: Qt.alpha(ink, .035)
    readonly property color stronger: Qt.alpha(ink, .055)
    readonly property bool narrow: width < 440
    readonly property int px: Math.max(14,Math.min(18,Math.round(metrics.height*.82)))
    readonly property real unitScale: px / 14
    readonly property int gap: Math.max(5,Math.min(13,Math.round((height-290*unitScale)/5)))
    readonly property var sequence: page === 0 ? report?.days ?? [] : page === 1 ? report?.hours ?? [] : []
    readonly property string name: provider?.station?.name ?? ""
    property string hint: ""
    implicitHeight: Math.round(348*unitScale)
    implicitWidth: Math.round(524*unitScale)
    FontMetrics { id: metrics; font: K.Theme.defaultFont }
    onPageChanged: hint = ""
    onReportChanged: hint = ""
    onVisibleChanged: {
        hint = ""
        if (visible && provider) provider.ensureFresh()
    }
    component Label: Text {
        color: view.ink
        font: Qt.font({family:K.Theme.defaultFont.family, pixelSize:view.px, features:{"tnum":1}})
        textFormat: Text.PlainText
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
    component Note: Label {
        color: view.muted
        font.pixelSize: Math.max(12,view.px-1)
    }
    component Sky: Item {
        required property var condition
        property int size: 28
        implicitWidth: size
        implicitHeight: size
        WeatherIcon { anchors.fill: parent; visible: !!parent.condition?.icon; glyph: parent.condition?.icon || "" }
        Label { anchors.centerIn: parent; visible: !parent.condition?.icon; text: "—"; color: view.muted }
    }
    component Tap: QQC.AbstractButton {
        id: tap
        hoverEnabled: true
        property bool picked: false
        background: Rectangle {
            radius: Math.min(11, height/2)
            color: tap.down ? Qt.alpha(view.ink,.06) : tap.picked ? view.stronger : tap.hovered ? view.wash : "transparent"
            border.width: tap.visualFocus ? 1 : 0
            border.color: view.muted
            Behavior on color { ColorAnimation { duration: Math.min(K.Units.shortDuration,105) } }
        }
        contentItem: Label {
            text: tap.text
            horizontalAlignment: Text.AlignHCenter
            color: tap.picked || tap.hovered ? view.ink : view.muted
            font.weight: tap.picked ? Font.DemiBold : Font.Normal
            font.pixelSize: view.narrow ? view.px-1 : view.px
        }
    }
    component IconButton: Tap {
        id: control
        required property string glyph
        Layout.preferredHeight: 32
        Layout.preferredWidth: 32
        Accessible.name: text
        contentItem: Item {
            WeatherIcon { anchors.centerIn: parent; glyph: control.glyph; opacity: control.enabled ? .88 : .4 }
        }
        QQC.ToolTip.visible: hovered && !!text
        QQC.ToolTip.delay: 600
        QQC.ToolTip.text: text
    }
    ColumnLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: Math.min(10, Math.floor(view.width * .018))
        spacing: view.gap
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            IconButton {
                visible: view.searching && !!view.provider?.station
                text: Lang.pick("К прогнозу", "Back to forecast")
                glyph: "go-previous-symbolic"
                onClicked: view.searching=false
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 5
                text: view.location ? Lang.pick("Выбрать город", "Choose a city") : view.name
                font.pixelSize: view.px + 4
                font.weight: Font.DemiBold
            }
            IconButton {
                visible: !view.location && view.canSearch
                glyph: "find-location-symbolic"
                text: Lang.pick("Изменить город", "Change city")
                onClicked: view.searching=true
            }
            IconButton {
                visible: !view.location && !!view.provider?.station
                enabled: !view.provider?.loading
                glyph: "view-refresh-symbolic"
                text: Lang.pick("Обновить прогноз", "Refresh forecast")
                onClicked: view.provider.refresh()
            }
        }
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: view.location
            visible: active
            sourceComponent: CitySearch {
                onSelected: city => { view.searching=false; view.selected(city) }
            }
        }
        ColumnLayout {
            visible: !view.location && !view.report
            Layout.fillWidth: true; Layout.fillHeight: true
            Item { Layout.fillHeight: true }
            QQC.BusyIndicator { Layout.alignment: Qt.AlignHCenter; running: visible && !!view.provider?.loading; visible: !!view.provider?.loading }
            Label {
                Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter
                text: view.provider?.loading ? Lang.pick("Обновляем прогноз…", "Updating forecast…") : (view.provider?.problem || Lang.pick("Выберите город", "Choose a city"))
                wrapMode: Text.Wrap
            }
            QQC.Button {
                Layout.alignment: Qt.AlignHCenter
                visible: !!view.provider?.problem && !view.provider?.loading
                text: Lang.pick("Повторить", "Retry")
                onClicked: view.provider.refresh()
            }
            Item { Layout.fillHeight: true }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 5; Layout.rightMargin: 6
            Layout.preferredHeight: Math.round(view.unitScale * 72)
            visible: !view.location && !!view.report
            spacing: view.narrow ? 8 : 13
            Sky { size: Math.round((view.narrow ? 38 : 54)*view.unitScale); condition: view.report?.condition }
            Label {
                text: view.report?.degrees || ""
                font.weight: Font.Medium
                font.pixelSize: Math.round((view.narrow ? 32 : 46)*view.unitScale)
            }
            ColumnLayout {
                Layout.fillWidth: true; spacing: 4
                Label {
                    Layout.fillWidth: true; font.weight: Font.DemiBold; wrapMode: Text.Wrap
                    maximumLineCount: 2; text: view.report?.condition?.text || ""
                }
                Note {
                    Layout.fillWidth: true
                    text: Lang.pick("Ощущается как ", "Feels like ")+ (view.report?.feels ?? "—")
                }
            }
            RowLayout {
                visible: !view.narrow && view.width >= 460*view.unitScale && view.report?.wind !== "—"
                spacing: 6
                WeatherIcon { extent: 18; glyph: "weather-wind-symbolic"; opacity: .8 }
                Note { text: view.report?.wind || "" }
            }
        }
        Rectangle {
            visible: !view.location && !!view.report
            color: view.wash; radius: 13
            Layout.fillWidth: true; implicitHeight: Math.max(36,view.px+22)
            RowLayout {
                anchors.fill: parent
                anchors.margins: 3
                spacing: 3
                Repeater {
                    model: [Lang.pick("7 дней", "7 days"),Lang.pick("По часам", "Hourly"),Lang.pick("Подробности", "Details")]
                    delegate: Tap {
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                        text: index === 2 && view.narrow ? Lang.pick("Детали", "Details") : modelData
                        picked: view.page === index
                        Accessible.role: Accessible.PageTab
                        Accessible.selected: picked
                        onClicked: view.page=index
                        Keys.onLeftPressed: { view.page=(index+2)%3; parent.children[view.page].forceActiveFocus() }
                        Keys.onRightPressed: { view.page=(index+1)%3; parent.children[view.page].forceActiveFocus() }
                    }
                }
            }
        }
        Item {
            visible: !view.location && !!view.report
            Layout.fillWidth: true
            Layout.fillHeight: true
            RowLayout {
                visible: view.page<2 && view.sequence.length>0
                anchors.fill: parent
                spacing: 3
                Repeater {
                    model: view.sequence
                    delegate: Rectangle {
                        id: day
                        required property var modelData
                        required property int index
                        Layout.fillHeight: true
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        radius: 12
                        color: hover.hovered || activeFocus ? view.stronger : index===0 ? view.wash : "transparent"
                        activeFocusOnTab: true
                        Accessible.role: Accessible.StaticText
                        Accessible.name: [modelData.label, modelData.condition.text, modelData.high,
                            modelData.low, Lang.pick("Осадки ", "Precipitation ")+modelData.rain].join(" ")
                        readonly property string description: modelData.condition.text + (modelData.rain === "—" ? "" : Lang.pick(" · Осадки ", " · Precipitation ") + modelData.rain)
                        function explain() {
                            if (hover.hovered || activeFocus) view.hint = description
                            else if (view.hint === description) view.hint=""
                        }
                        onActiveFocusChanged: explain()
                        HoverHandler { id: hover; onHoveredChanged: day.explain() }
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: day.width
                            height: Math.max(0,Math.min(day.height-12,145*view.unitScale))
                            spacing: 0
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                font.pixelSize: view.page===1 && view.narrow ? 11 : view.px-1
                                font.weight: day.index===0 ? Font.DemiBold : Font.Medium
                                text: day.modelData.label
                            }
                            Item { Layout.fillHeight: true }
                            Sky {
                                Layout.alignment: Qt.AlignHCenter
                                size: Math.min(Math.max(18,Math.round(day.height*.205)),Math.round(30*view.unitScale))
                                condition: day.modelData.condition
                            }
                            Note {
                                Layout.alignment: Qt.AlignHCenter
                                text: day.modelData.rain
                                font.pixelSize: Math.max(11,view.px-2)
                            }
                            Item { Layout.fillHeight: true }
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: day.modelData.high
                                font.pixelSize: view.px+1
                                font.weight: Font.DemiBold
                            }
                            Note {
                                Layout.alignment: Qt.AlignHCenter
                                visible: view.page===0
                                text: day.modelData.low
                            }
                        }
                    }
                }
            }
            Note {
                visible: view.page<2 && !view.sequence.length
                anchors.centerIn: parent; text: Lang.pick("Нет данных для этого периода", "No data for this period")
            }
            GridLayout {
                visible: view.page===2
                anchors.fill: parent
                columns: 3
                columnSpacing: 6; rowSpacing: 6
                Repeater {
                    model: view.report?.details ?? []
                    delegate: Rectangle {
                        id: detail
                        required property var modelData
                        Layout.fillWidth: true; Layout.fillHeight: true
                        Layout.preferredWidth: 1; Layout.preferredHeight: 1
                        radius: 12; color: view.wash
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: parent.width-12
                            spacing: 3
                            Note { Layout.fillWidth: true; text: detail.modelData[0]; horizontalAlignment: Text.AlignHCenter }
                            Label { Layout.fillWidth: true; text: detail.modelData[1]; horizontalAlignment: Text.AlignHCenter; font.weight: Font.DemiBold }
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 5
            spacing: 6
            Note {
                Layout.fillWidth: true
                font.pixelSize: Math.max(11,view.px-2)
                text: view.location ? Lang.pick("Поиск города", "City search") : view.provider?.problem || view.hint ||
                    (view.report ? Lang.pick("Данные на ", "As of ")+view.report.time : "")
            }
            Tap {
                text: "Open-Meteo"
                implicitHeight: 25
                implicitWidth: credit.implicitWidth+16
                contentItem: Note {
                    id: credit; text: "Open-Meteo"; horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: Math.max(11,view.px-2)
                }
                Accessible.name: Lang.pick("Источник прогноза Open-Meteo", "Forecast source Open-Meteo")
                onClicked: Qt.openUrlExternally("https://open-meteo.com/")
            }
        }
    }
}
