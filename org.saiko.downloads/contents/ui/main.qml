pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PC3
import org.kde.plasma.extras as PlasmaExtras
import QtCore
import Qt.labs.folderlistmodel
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.draganddrop as DnD
import "SaikoT1" as P
import "SaikoT1/Language.js" as Lang

PlasmoidItem {
    id: root
    PanelPopupMotion { standalone: root }
    preferredRepresentation: compactRepresentation
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    Layout.minimumWidth: 46
    Layout.maximumWidth: 46
    Layout.preferredWidth: 46
    Layout.fillHeight: true
    toolTipItem: P.CompactTip {
        heading: root.toolTipMainText
        detail: root.toolTipSubText
    }
    toolTipMainText: Lang.pick("Загрузки", "Downloads")
    toolTipSubText: Lang.pick("Последние файлы · Средняя кнопка открывает папку", "Recent files · Middle-click to open the folder")
    readonly property url folder: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
    function open(url) {
        if (Qt.openUrlExternally(url)) expanded = false
    }
    function fileIcon(name) {
        const ext = name.split(".").pop().toLowerCase()
        if (/^(iso|img|dmg|nrg|mdf|cso)$/.test(ext)) return "application-x-cd-image"
        if (ext === "pdf") return "application-pdf"
        if (/^(zip|rar|7z|gz|bz2|xz|zst|tar|plasmoid)$/.test(ext)) return "application-x-archive"
        if (/^(png|jpeg|jpg|webp|svg|bmp|heic|gif|avif)$/.test(ext)) return "image-x-generic"
        if (/^(ogg|wav|mp3|flac|m4a|opus)$/.test(ext)) return "audio-x-generic"
        if (/^(mov|mkv|avi|mp4|webm)$/.test(ext)) return "video-x-generic"
        if (/^(odt|doc|docx|rtf)$/.test(ext)) return "application-msword"
        if (/^(py|js|cpp|html|json|qml|css|sh)$/.test(ext)) return "text-x-script"
        if (/^(appimage|exe|msi|run)$/.test(ext)) return "application-x-executable"
        return "text-x-generic"
    }
    function sizeText(bytes) {
        let n = bytes
        const units = Lang.russian ? ["Б", "КБ", "МБ", "ГБ", "ТБ"] : ["B", "KB", "MB", "GB", "TB"]
        let i=0
        while (n>=1024 && i<units.length-1) { n/=1024; ++i }
        return n.toLocaleString(Lang.locale, "f", n < 10 && i ? 1 : 0) + " " + units[i]
    }
    compactRepresentation: MouseArea {
        implicitWidth: 46
        implicitHeight: 46
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        onClicked: event => {
            if (event.button === Qt.MiddleButton) root.open(root.folder)
            else root.expanded = !root.expanded
        }
        Kirigami.Icon {
            width: Math.min(40, parent.height)
            height: width
            anchors.centerIn: parent
            source: "folder-download"
            animated: false
        }
    }
    fullRepresentation: P.Frame {
        id: card
        panelWidth: 390
        panelHeight: 50 + (paths.length ? rows.implicitHeight : 48)
        // Plasma can keep this representation alive after the popup closes.
        // Release the folder watcher and its entire sorted index with the popup.
        Loader {
            id: indexer
            active: root.expanded && !!root.folder.toString()
            sourceComponent: FolderListModel {
                folder: root.folder
                showDirs: false
                showHidden: false
                showOnlyReadable: true
                sortField: FolderListModel.Time
                onCountChanged: refresh.start()
                onStatusChanged: refresh.start()
                onDataChanged: refresh.start()
                onModelReset: refresh.start()
                onLayoutChanged: refresh.start()
            }
            onLoaded: Qt.callLater(card.readFiles)
            onActiveChanged: if (!active) {
                refresh.stop()
                card.paths = []
            }
        }
        readonly property var directory: indexer.item
        property var paths: []
        function readFiles() {
            if (directory?.status !== FolderListModel.Ready) return
            const list = []
            for (let i=0; i<directory.count && list.length<5; ++i) {
                const name = directory.get(i, "fileName")
                if (!name || /(\.(part|crdownload|tmp|temp|download|aria2|partial|filepart)|~)$/i.test(name)) continue
                list.push({ name: name, url: directory.get(i,"fileUrl"),
                    size: directory.get(i,"fileSize"), date: directory.get(i,"fileModified") })
            }
            // Unrelated changes must not destroy the row under the pointer.
            if (list.length !== paths.length || list.some((file, i) =>
                    file.name !== paths[i].name || file.size !== paths[i].size
                    || Number(file.date) !== Number(paths[i].date))) paths = list
        }
        Timer {
            id: refresh
            interval: 60
            onTriggered: card.readFiles()
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                PlasmaExtras.Heading { Layout.fillWidth: true; text: Lang.pick("Загрузки", "Downloads"); level: 2 }
                P.Action {
                    glyph: "document-open-folder-symbolic"
                    hint: Lang.pick("Открыть папку", "Open folder")
                    onClicked: root.open(root.folder)
                }
            }
            P.Label {
                visible: !card.paths.length
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: card.sub
                text: card.directory?.status === FolderListModel.Loading ? Lang.pick("Загрузка…", "Loading…") : Lang.pick("Нет загруженных файлов", "No downloads")
            }
            Column {
                id: rows
                Layout.fillWidth: true
                Repeater {
                    model: card.paths
                    delegate: DnD.DragArea {
                        id: file
                        required property var modelData
                        width: parent.width
                        height: Math.max(54,hit.implicitHeight + 4)
                        mimeData.urls: [modelData.url.toString()]
                        supportedActions: Qt.CopyAction | Qt.LinkAction
                        defaultAction: Qt.CopyAction
                        delegate: fileIcon
                        PC3.ItemDelegate {
                            id: hit
                            anchors.fill: parent
                            leftPadding: 6
                            rightPadding: 6
                            topPadding: 6
                            bottomPadding: 6
                            Accessible.name: file.modelData.name
                            onClicked: if (!file.dragActive) root.open(file.modelData.url)
                            background: Rectangle {
                                radius: 8
                                antialiasing: true
                                color: Qt.alpha(card.ink, hit.down ? 0.06 :
                                    hit.hovered || hit.visualFocus ? 0.04 : 0)
                            }
                            contentItem: RowLayout {
                                spacing: 12
                                Kirigami.Icon {
                                    id: fileIcon
                                    implicitWidth: 34; implicitHeight: 34
                                    source: root.fileIcon(file.modelData.name)
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.rightMargin: 6
                                    spacing: 3
                                    P.Label {
                                        Layout.fillWidth: true
                                        text: file.modelData.name.replace(/_/g, "_\u200b")
                                        maximumLineCount: 3
                                        wrapMode: Text.Wrap
                                        elide: Text.ElideRight
                                    }
                                    P.Label {
                                        Layout.fillWidth: true
                                        text: root.sizeText(file.modelData.size) + "   ·   " +
                                            file.modelData.date.toLocaleString(Lang.locale, Lang.pick("dd MMM, HH:mm", "MMM d, HH:mm"))
                                        color: card.sub
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
