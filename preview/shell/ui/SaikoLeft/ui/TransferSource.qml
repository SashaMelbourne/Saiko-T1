// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.notificationmanager as NM

// Owned by ColumnView. Share Plasma's jobs without reading the notification
// history or starting a timer or a directory watcher.
Item {
    id: source
    visible: false
    readonly property bool available: !!current
    readonly property url folder: current?.directory ?? ""
    readonly property string title: current?.name ?? ""
    readonly property int progress: {
        const job = current?.jobDetails
        if (!job) return -1
        if (job.percentage > 0) return Math.min(100, job.percentage)
        if (!job.totalBytes) return -1
        return Math.min(100, Math.floor(100 * job.processedBytes / job.totalBytes))
    }

    // NotificationManager orders jobs newest first. An unrelated job must
    // never displace a transfer that is still in progress.
    readonly property Transfer current: {
        for (let i = 0; i < jobs.count; ++i) {
            const row = jobs.objectAt(i) as Transfer
            if (row?.directory) return row
        }
        return null
    }

    NM.Settings { id: settings }
    Instantiator {
        id: jobs
        model: NM.Notifications {
            showNotifications: false
            showJobs: source.enabled && settings.jobsInNotifications
            showDismissed: true
        }
        delegate: Transfer {}
    }

    component Transfer: QtObject {
        id: item
        property double since: 0
        property string written: ""
        function track(): void {
            if (!directory || !jobDetails) return
            if (!since) since = Date.now()
            written = jobDetails.descriptionValue2
        }
        Component.onCompleted: track()
        onDirectoryChanged: track()
        // Only positive completion of an observed file copy counts. Removal
        // from the jobs list or reaching 100% alone never means success.
        property Connections monitor: Connections {
            target: item.jobDetails
            function onStateChanged() {
                const job = item.jobDetails
                if (!job || !item.since || job.state !== NM.Notifications.JobStateStopped) return
                if (Date.now()-item.since >= 5000 && job.totalFiles === 1 && !job.error && item.written)
                    fileShelf.completed(item.written)
                item.since = 0
            }
        }
        required property NM.Job jobDetails
        readonly property string directory: source.destination(jobDetails)
        readonly property string name: {
            if (!directory) return ""
            if (jobDetails.totalFiles > 1 || jobDetails.totalDirectories) return jobDetails.summary
            const path = jobDetails.descriptionValue2
            return path.slice(path.lastIndexOf("/") + 1) || jobDetails.summary
        }
    }

    // KIO's destUrl is either a directory or the explicitly named target
    // file. The second field is the file being written. Never use
    // descriptionUrl, which can fall back to the source during a deletion.
    function destination(job: var): string {
        if (!job || job.state !== NM.Notifications.JobStateRunning || job.error) return ""
        // JobView provides translated titles rather than an operation enum.
        if (!["Copying", "Downloading", "Копирование", "Загрузка", "Скачивание"].includes(job.summary))
            return ""
        const url = job.destUrl.toString()
        if (!/^file:\/\/\/(?!\/)/.test(url) || /[?#]/.test(url)) return ""
        const target = job.descriptionValue2
        if (!target.startsWith("/") || /\/(?:\.{1,2})?(?:\/|$)/.test(target)) return ""
        let path
        try { path = decodeURIComponent(url.slice(7)) } catch (_) { return "" }
        if (target.startsWith(path + "/")) return url
        if (target === path && job.totalFiles === 1 && !job.totalDirectories)
            return url.slice(0, url.lastIndexOf("/") + 1)
        return ""
    }
}
