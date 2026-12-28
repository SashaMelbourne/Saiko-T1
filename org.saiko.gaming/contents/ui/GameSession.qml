pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.workspace.dbus as DBus
import "SaikoT1/Language.js" as Lang

// Each service issues its own cookie. Releasing it leaves other apps' requests intact.
QtObject {
    id: session
    property var settings: null
    property var sessionBus: DBus.SessionBus
    property var systemBus: DBus.SystemBus
    property string sessionKey: ""
    readonly property string reason: Lang.pick("Игровой режим Saiko T1", "Saiko T1 Game Mode")
    readonly property var actions: [
        {service: "org.freedesktop.Notifications", path: "/org/freedesktop/Notifications",
         start: "Inhibit", args: ["org.kde.plasmashell", reason, {}],
         stop: "UnInhibit", label: Lang.pick("Уведомления", "Notifications")},
        {service: "org.freedesktop.PowerManagement.Inhibit", path: "/org/freedesktop/PowerManagement/Inhibit",
         start: "Inhibit", args: ["Saiko T1", reason],
         stop: "UnInhibit", label: Lang.pick("Блокировка сна", "Sleep inhibition")},
        {service: "org.freedesktop.UPower.PowerProfiles", path: "/org/freedesktop/UPower/PowerProfiles",
         start: "HoldProfile", args: ["performance", reason, "org.kde.plasmashell"],
         stop: "ReleaseProfile", label: Lang.pick("Профиль питания", "Power profile"), system: true}
    ]
    property var holds: []
    property bool busy: false
    property string problem: ""
    readonly property bool active: holds.length === actions.length
    property var pending: null
    property string gpuStatus: ""
    property bool showStatus: false
    property var statusReply: null
    property Timer statusTimer: Timer {
        running: session.showStatus && session.active && !session.busy
        repeat: true
        triggeredOnStart: true
        interval: 1000
        onTriggered: session.refreshStatus()
    }

    // Standalone plasmoids can still use the three KDE requests without the
    // optional Saiko T1 user units. Only an explicit click may request Polkit.
    function unit(name, start) {
        sessionBus.asyncCall({
            service: "org.freedesktop.systemd1", path: "/org/freedesktop/systemd1",
            iface: "org.freedesktop.systemd1.Manager", member: start ? "StartUnit" : "StopUnit",
            arguments: ["saiko-t1-" + name + ".service", "replace"]
        })
    }
    function refreshStatus() {
        if (statusReply) return
        statusReply = sessionBus.asyncCall({
            service: "org.freedesktop.systemd1",
            path: "/org/freedesktop/systemd1/unit/saiko_2dsaikot1_2dgpu_2eservice",
            iface: "org.freedesktop.DBus.Properties", member: "Get",
            arguments: ["org.freedesktop.systemd1.Service", "StatusText"]
        })
        function done() {
            const r = statusReply
            statusReply = null
            const text = String(r.value?.value ?? r.value ?? "")
            gpuStatus = active && !r.isError && text.startsWith("GPU · ") ? text : ""
        }
        if (statusReply.isFinished) done()
        else statusReply.finished.connect(done)
    }

    // Keep one asynchronous reply alive at a time, including on a local bus
    // where the call can be finished before the signal handler is installed.
    function waitFor(request, callback) {
        pending = request
        function done() {
            const reply = pending
            pending = null
            callback(reply)
        }
        if (pending.isFinished) done()
        else pending.finished.connect(done)
    }

    // The session bus can outlive a graphical login. KWin's unique owner
    // changes at the next login but survives a plasmashell restart.
    function identify(method, args, callback) {
        waitFor(sessionBus.asyncCall({
            service: "org.freedesktop.DBus", path: "/org/freedesktop/DBus",
            iface: "org.freedesktop.DBus", member: method, arguments: args
        }), reply => callback(reply.isError ? "" : String(reply.value?.value ?? reply.value ?? "")))
    }
    function remember(enabled) {
        const key = enabled ? sessionKey : ""
        if (!settings || settings.activeSession === key) return
        settings.activeSession = key
        settings.writeConfig()
    }
    Component.onCompleted: {
        if (!settings) return
        busy = true
        identify("GetId", [], bus => {
            identify("GetNameOwner", ["org.kde.KWin"], owner => {
                sessionKey = bus && owner ? bus + owner : ""
                if (sessionKey && settings.activeSession === sessionKey) {
                    acquire(0, 0)
                } else {
                    if (settings.activeSession) remember(false)
                    busy = false
                }
            })
        })
    }
    // The notification service may still be starting. Only retry after all
    // partial holds have been released, and only on automatic restoration.
    readonly property var retryDelays: [500, 1000, 2000]
    property Timer retry: Timer {
        property int attempt: 0
        interval: session.retryDelays[attempt]
        onTriggered: session.acquire(0, attempt + 1)
    }
    function send(a, cookie) {
        const enable = cookie === undefined
        const msg = {service: a.service, path: a.path, iface: a.service,
            member: enable ? a.start : a.stop,
            arguments: enable ? a.args : [new DBus.uint32(cookie)]}
        return (a.system ? systemBus : sessionBus).asyncCall(msg)
    }
    function toggle() {
        if (busy) return
        busy = true
        problem = ""
        if (holds.length) {
            gpuStatus = ""
            unit("boost", false)
            remember(false)
            release(holds.length-1)
        } else acquire(0)
    }
    function acquire(i, attempt = -1) {
        if (i === actions.length) {
            remember(true)
            unit("boost", true)
            if (attempt < 0) unit("gpu", true)
            problem = ""
            busy = false
            return
        }
        const action = actions[i]
        waitFor(send(action), reply => {
            if (reply.isError || !Number.isInteger(reply.value?.value ?? reply.value)) {
                problem = action.label + Lang.pick(" — запрос отклонён", " — request denied")
                const again = attempt >= 0 && attempt < retryDelays.length
                if (!again) console.warn(action.label, reply.error?.message)
                release(holds.length-1, again ? attempt : -1)
                return
            }
            holds = holds.concat([{action: action, cookie: reply.value?.value ?? reply.value}])
            acquire(i+1, attempt)
        })
    }
    function release(i, attempt = -1) {
        if (i < 0) {
            if (attempt >= 0 && !holds.length) {
                retry.attempt = attempt
                retry.restart()
                return
            }
            remember(false)
            busy = false
            return
        }
        const h = holds[i]
        waitFor(send(h.action, h.cookie), reply => {
            if (!reply.isError || /not found|no such|unknown|invalid/i.test(reply.error.message))
                holds = holds.filter((v, idx) => idx !== i)
            else {
                problem = h.action.label + Lang.pick(" — не удалось отключить. Нажми ещё раз", " — could not disable. Click to retry")
                console.warn(h.action.label, reply.error.message)
            }
            release(i-1, attempt)
        })
    }
    Component.onDestruction: {
        // Cookies belong to this D-Bus connection. Preserve only the intent.
        retry.stop()
        if (active) unit("boost", false)
        for (const h of holds) send(h.action, h.cookie)
    }
}
