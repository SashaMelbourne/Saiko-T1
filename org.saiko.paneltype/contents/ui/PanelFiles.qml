pragma ComponentBehavior: Bound
import QtQuick
import QtCore
import Qt.labs.folderlistmodel

// Watch the configured Downloads folder only. Partial browser files and the
// empty placeholders some browsers create in front of them stay private.
Item {
    id: files
    signal notice(string title, string icon, string art)
    property url location: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
    property var known: null
    property var pending: ({})
    property double started: Date.now()
    function scan(): void {
        if (directory.status !== FolderListModel.Ready) return
        const seen = Object.create(null)
        const next = Object.create(null)
        let first = ""
        for (let i=0; i<Math.min(directory.count, 128); ++i) {
            const name = String(directory.get(i, "fileName"))
            if (/(\.part|\.crdownload|\.download|\.partial|\.tmp|\.temp|\.filepart|~)$/i.test(name)) continue
            const size = Number(directory.get(i, "fileSize"))
            if (!size) continue
            const stamp = size + ":" + Number(directory.get(i, "fileModified"))
            seen[name] = true
            if (!known || known[name] || Date.now()-started < 1200) continue
            if (pending[name] === stamp) {
                if (!first) first = name
            } else {
                next[name] = stamp
                delete seen[name]
            }
        }
        known = seen
        pending = next
        if (Object.keys(next).length) settle.restart()
        if (first) notice(first, "folder-download-symbolic", "")
    }
    onLocationChanged: { known = null; pending = ({}); started = Date.now() }
    FolderListModel {
        id: directory
        folder: files.location
        showDirs: false
        showHidden: false
        showOnlyReadable: true
        sortField: FolderListModel.Time
        onCountChanged: settle.restart()
        onStatusChanged: settle.restart()
        onDataChanged: settle.restart()
        onModelReset: settle.restart()
        onLayoutChanged: settle.restart()
    }
    Timer {
        id: settle
        interval: 650
        running: true
        onTriggered: files.scan()
    }
}
