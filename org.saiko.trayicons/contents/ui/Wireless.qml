pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.networkmanagement as NM
import "Language.js" as Lang

QtObject {
    readonly property NM.AvailableDevices devices: NM.AvailableDevices {}
    readonly property NM.EnabledConnections radios: NM.EnabledConnections {}
    readonly property NM.Handler handler: NM.Handler {}
    readonly property bool available: devices.wirelessDeviceAvailable &&
        radios.wirelessHwEnabled && !NM.Configuration.airplaneModeEnabled
    readonly property bool active: available && radios.wirelessEnabled
    readonly property string title: devices.wirelessDeviceAvailable ? "Wi-Fi" : Lang.pick("Сеть", "Network")
    readonly property string detail: !devices.wirelessDeviceAvailable ? (devices.wiredDeviceAvailable ? "Ethernet" : Lang.pick("Нет адаптера", "No adapter"))
        : !available ? Lang.pick("Заблокирован", "Blocked") : active ? Lang.pick("Включён", "On") : Lang.pick("Выключен", "Off")
    function toggle() { if (available) handler.enableWireless(!active) }
}
