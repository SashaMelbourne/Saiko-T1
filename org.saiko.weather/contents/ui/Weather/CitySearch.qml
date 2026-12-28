pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC
import org.kde.kirigami as K
import "Forecast.js" as Forecast
import "../Language.js" as Lang

ColumnLayout {
    id: root
    signal selected(var city)
    property var places: []
    property string message: ""
    property var xhr: null
    spacing: K.Units.largeSpacing
    function cancel() {
        limit.stop()
        const previous = xhr
        xhr = null
        if (previous) previous.abort()
    }
    function search() {
        const name = query.text.trim()
        if (name.length<2) return
        cancel()
        places = []
        message = ""
        const request = new XMLHttpRequest()
        xhr = request
        request.onreadystatechange = () => {
            if (request !== xhr || request.readyState !== XMLHttpRequest.DONE) return
            limit.stop()
            xhr = null
            try {
                if (request.status !== 200) throw new Error("network")
                places = Forecast.cities(JSON.parse(request.responseText))
                if (!places.length) message = Lang.pick("Город не найден", "City not found")
            } catch (_) { message = Lang.pick("Поиск недоступен. Повторите позже.", "Search is unavailable. Try again later.") }
        }
        try {
            request.open("GET",Forecast.citiesUrl(name))
            limit.restart()
            request.send()
        } catch (_) { cancel(); message=Lang.pick("Поиск недоступен. Повторите позже.", "Search is unavailable. Try again later.") }
    }
    Timer { id: limit; interval: 12000; onTriggered: {root.cancel(); root.message=Lang.pick("Нет ответа от Open-Meteo", "No response from Open-Meteo")} }
    Component.onDestruction: cancel()
    Component.onCompleted: query.forceActiveFocus()
    RowLayout {
        Layout.fillWidth: true
        QQC.TextField {
            id: query
            Layout.fillWidth: true
            maximumLength: 100
            padding: 11
            color: K.Theme.textColor
            placeholderTextColor: Qt.alpha(K.Theme.textColor,.66)
            background: Rectangle {
                radius: 11
                color: Qt.alpha(K.Theme.textColor,.06)
                border.color: query.activeFocus ? Qt.alpha(K.Theme.textColor,.3) : "transparent"
            }
            placeholderText: Lang.pick("Название города", "City name")
            onAccepted: root.search()
            Keys.onDownPressed: if (choices.count) { choices.currentIndex=0; choices.forceActiveFocus() }
            onTextEdited: { root.cancel(); root.places=[]; root.message="" }
        }
        QQC.AbstractButton {
            id: find
            text: Lang.pick("Найти", "Search")
            enabled: query.text.trim().length>=2 && !root.xhr
            onClicked: root.search()
            padding: 11
            horizontalPadding: 18
            implicitHeight: query.implicitHeight
            background: Rectangle {
                radius: 11
                color: Qt.alpha(K.Theme.textColor, find.down ? .06 : find.hovered ? .05 : .03)
                border.color: find.visualFocus ? K.Theme.textColor : "transparent"
            }
            contentItem: Text { text: find.text; verticalAlignment: Text.AlignVCenter; color: K.Theme.textColor; opacity: find.enabled ? 1 : .55 }
        }
    }
    ListView {
        id: choices
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        model: root.places
        spacing: 2
        Keys.onReturnPressed: if (currentIndex >= 0 && currentIndex < count) root.selected(root.places[currentIndex].place)
        Keys.onEnterPressed: if (currentIndex >= 0 && currentIndex < count) root.selected(root.places[currentIndex].place)
        delegate: QQC.ItemDelegate {
            id: row
            required property var modelData
            required property int index
            width: ListView.view.width
            horizontalPadding: 12
            verticalPadding: 8
            hoverEnabled: true
            Accessible.name: modelData.place.name + " " + modelData.description
            background: Rectangle {
                radius: 11
                color: Qt.alpha(K.Theme.textColor, row.down ? .06 : row.hovered ||
                    (choices.activeFocus && choices.currentIndex===row.index) ? .04 : 0)
                border.color: row.visualFocus ? K.Theme.textColor : "transparent"
            }
            contentItem: ColumnLayout {
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    color: K.Theme.textColor
                    font.pixelSize: 14
                    font.weight: Font.Medium
                    text: row.modelData.place.name
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    color: Qt.alpha(K.Theme.textColor, .76)
                    font.pixelSize: 12
                    text: row.modelData.description
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    visible: !!text
                }
            }
            onClicked: root.selected(modelData.place)
        }
        QQC.Label {
            visible: !root.places.length
            anchors.centerIn: parent
            width: Math.max(0,parent.width - 30)
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            color: K.Theme.textColor
            opacity: .78
            text: root.xhr ? Lang.pick("Поиск…", "Searching…") : root.message || Lang.pick("Введите город и нажмите «Найти».\nЗапрос отправится в Open-Meteo.", "Enter a city and select Search.\nYour query will be sent to Open-Meteo.")
        }
        QQC.ScrollBar.vertical: QQC.ScrollBar {}
    }
}
