pragma ComponentBehavior: Bound
import QtQuick
import org.kde.bluezqt as BT
import "Language.js" as Lang

QtObject {
    readonly property bool available: BT.Manager.adapters.length > 0
    readonly property bool active: available && BT.Manager.bluetoothOperational
    readonly property var connected: BT.Manager.connectedDevices
    readonly property string detail: !available ? Lang.pick("Нет адаптера", "No adapter") : !active ? Lang.pick("Выключен", "Off")
        : connected.length > 0 ? connected[0].name : Lang.pick("Включён", "On")
    function toggle() {
        if (!available) return
        const power = !active
        if (power && BT.Manager.bluetoothBlocked) BT.Manager.bluetoothBlocked = false
        for (const adapter of BT.Manager.adapters) adapter.powered = power
    }
}
