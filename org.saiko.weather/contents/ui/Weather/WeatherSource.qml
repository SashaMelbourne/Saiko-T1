pragma ComponentBehavior: Bound
import QtQuick
import "Forecast.js" as Forecast
import "../Language.js" as Lang

QtObject {
    id: source
    property var station: null
    property int intervalMinutes: 30
    property bool active: true
    property var report: null
    property string problem: ""
    // Completion of the latest attempt, including a failed one. Keep the
    // original deadline when a panel popup closes and opens again.
    property double stamp: 0
    readonly property bool loading: !!request
    property var request: null
    readonly property real ttl: Math.max(15, intervalMinutes) * 60000
    property Timer update: Timer {
        onTriggered: source.ensureFresh()
    }
    property Timer timeout: Timer {
        interval: 16000
        onTriggered: { source.cancel(); source.failed() }
    }
    function cancel() {
        timeout.stop()
        const previous = request
        request = null
        if (previous) previous.abort()
    }
    function failed() {
        problem = report ? Lang.pick("Нет связи · сохранённый прогноз", "Offline · Saved forecast") : Lang.pick("Не удалось обновить прогноз", "Could not update the forecast")
        stamp = Date.now()
        ensureFresh()
    }
    function refresh() {
        if (!station || !active || loading) return
        update.stop()
        const xhr = new XMLHttpRequest()
        request = xhr
        xhr.onreadystatechange = () => {
            if (request !== xhr || xhr.readyState !== XMLHttpRequest.DONE) return
            timeout.stop()
            request = null
            try {
                if (xhr.status !== 200) throw new Error("network")
                report = Forecast.parse(JSON.parse(xhr.responseText))
                stamp = Date.now()
                problem = ""
                ensureFresh()
            } catch (_) { failed() }
        }
        try {
            xhr.open("GET",Forecast.forecastUrl(station))
            timeout.restart()
            xhr.send()
        } catch (_) { cancel(); failed() }
    }
    function ensureFresh() {
        if (!active || !station || loading) return
        const age = Date.now() - stamp
        const interval = problem ? 5 * 60000 : ttl
        if (!stamp || age < 0 || age >= interval) {
            refresh()
            return
        }
        update.interval = Math.min(interval - age, 2147483647)
        update.restart()
    }
    onTtlChanged: Qt.callLater(ensureFresh)
    onStationChanged: {
        cancel()
        update.stop()
        report = null
        problem = ""
        stamp = 0
        Qt.callLater(ensureFresh)
    }
    onActiveChanged: {
        if (!active) update.stop()
        else Qt.callLater(ensureFresh)
    }
    Component.onCompleted: Qt.callLater(ensureFresh)
    Component.onDestruction: cancel()
}
