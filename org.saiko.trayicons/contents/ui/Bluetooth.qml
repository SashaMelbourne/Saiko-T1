pragma ComponentBehavior: Bound
import QtQuick
import org.kde.bluezqt as BT

QtObject {
    readonly property bool available: BT.Manager.adapters.length > 0
    readonly property bool active: available && BT.Manager.bluetoothOperational
    readonly property var connected: BT.Manager.connectedDevices
    readonly property string detail: !available ? "Нет адаптера" : !active ? "Выключен"
        : connected.length > 0 ? connected[0].name : "Включён"
    function toggle() {
        if (!available) return
        const power = !active
        if (power && BT.Manager.bluetoothBlocked) BT.Manager.bluetoothBlocked = false
        for (const adapter of BT.Manager.adapters) adapter.powered = power
    }
}
