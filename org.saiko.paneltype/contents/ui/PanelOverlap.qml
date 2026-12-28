pragma ComponentBehavior: Bound
import QtQuick
import org.kde.taskmanager as Tasks

// Geometry only. Neither screen pixels nor application data are captured.
Item {
    id: overlap
    property rect bounds
    readonly property bool occupied: bounds.width > 0 && bounds.height > 0 && windows.count > 0
    Tasks.ActivityInfo { id: activities }
    Tasks.VirtualDesktopInfo { id: desktops }
    Tasks.TasksModel {
        id: windows
        groupMode: Tasks.TasksModel.GroupDisabled
        sortMode: Tasks.TasksModel.SortDisabled
        activity: activities.currentActivity
        filterByActivity: !!activity
        virtualDesktop: desktops.currentDesktop
        filterByVirtualDesktop: true
        filterMinimized: true
        filterHidden: true
        filterByRegion: Tasks.RegionFilterMode.Intersect
        regionGeometry: overlap.bounds
    }
}
