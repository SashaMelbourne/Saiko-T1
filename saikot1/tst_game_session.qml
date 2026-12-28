pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import "../org.saiko.gaming/contents/ui" as Gaming

TestCase {
    id: test
    name: "GameSession"
    property var instance: null
    QtObject {
        id: config
        property string activeSession: ""
        property int writes: 0
        function writeConfig() { ++writes }
    }
    QtObject {
        id: bus
        property string owner: ":1.8"
        property string busId: "session-a"
        property int serial: 0
        property int failures: 0
        property var held: []
        property var released: []
        property var units: []
        function asyncCall(msg) {
            let result
            switch (msg.member) {
            case "GetId": result = busId; break
            case "GetNameOwner": result = owner; break
            case "Get": result = "GPU · ядро +90 МГц"; break
            case "StartUnit":
            case "StopUnit":
                units = units.concat([msg.member + " " + msg.arguments[0]])
                break
            case "HoldProfile":
                if (failures > 0) {
                    --failures
                    return {isFinished: true, isError: true, error: {message: "unavailable"}}
                }
                // fall through
            case "Inhibit":
                result = ++serial
                held = held.concat([result])
                break
            case "ReleaseProfile":
            case "UnInhibit": {
                const cookie = msg.arguments[0].value
                released = released.concat([cookie])
                held = held.filter(i => i !== cookie)
                break
            }
            default: test.fail("Unexpected method " + msg.member)
            }
            return {isFinished: true, isError: false, value: result}
        }
    }
    Component {
        id: factory
        Gaming.GameSession { settings: config; sessionBus: bus; systemBus: bus }
    }
    function start() {
        instance = factory.createObject(test)
        verify(instance !== null)
        const reason = Qt.locale().name.startsWith("ru_") ? "Игровой режим Saiko T1" : "Saiko T1 Game Mode"
        compare(instance.reason, reason)
        for (const action of instance.actions) compare(action.args[1], reason)
    }
    function stop() {
        instance.destroy()
        tryCompare(test, "instance", null)
        compare(bus.held.length, 0)
    }
    function init() {
        config.activeSession = ""
        config.writes = 0
        bus.owner = ":1.8"
        bus.busId = "session-a"
        bus.failures = 0
        bus.serial = 0
        bus.held = []
        bus.released = []
        bus.units = []
    }
    function cleanup() {
        if (instance) stop()
    }
    function test_restartAndManualOff() {
        start()
        compare(instance.active, false)
        instance.toggle()
        compare(instance.active, true)
        compare(bus.held, [1, 2, 3])
        stop()
        compare(bus.released, [1, 2, 3])
        start()
        compare(instance.active, true)
        compare(bus.held, [4, 5, 6])
        instance.toggle()
        compare(bus.released, [1, 2, 3, 6, 5, 4])
        compare(config.activeSession, "")
        compare(config.writes, 2)
        stop()
        start()
        compare(instance.active, false)
        compare(bus.serial, 6)
    }
    function test_newLogin_data() {
        return [{tag: "same bus, new compositor", newBus: false},
                {tag: "new bus, reused owner", newBus: true}]
    }
    function test_passwordOnlyOnExplicitActivation() {
        start()
        instance.toggle()
        compare(bus.units, ["StartUnit saiko-t1-boost.service", "StartUnit saiko-t1-gpu.service"])
        instance.showStatus = true
        tryCompare(instance, "gpuStatus", "GPU · ядро +90 МГц")
        stop()
        compare(bus.units[2], "StopUnit saiko-t1-boost.service")
        bus.units = []
        start()
        compare(bus.units, ["StartUnit saiko-t1-boost.service"])
        instance.toggle()
        compare(bus.units[1], "StopUnit saiko-t1-boost.service")
    }
    function test_newLogin(data) {
        start()
        instance.toggle()
        stop()
        if (data.newBus) bus.busId = "session-b"
        else bus.owner = ":1.28"
        start()
        compare(bus.serial, 3)
        compare(instance.active, false)
        compare(config.activeSession, "")
    }
    function test_rollbackBeforeRetry() {
        start()
        instance.toggle()
        stop()
        bus.failures = 1
        start()
        verify(instance.busy)
        verify(!instance.active)
        compare(bus.held.length, 0)
        compare(bus.released, [1, 2, 3, 5, 4])
        tryCompare(instance, "active", true)
        compare(bus.held, [6, 7, 8])
        compare(instance.problem, "")
    }
    function test_failureIsNotRemembered() {
        start()
        bus.failures = 1
        ignoreWarning(Qt.locale().name.startsWith("ru_") ? /Профиль питания.*unavailable/ : /Power profile.*unavailable/)
        instance.toggle()
        compare(bus.held.length, 0)
        compare(config.activeSession, "")
        verify(!instance.active && !instance.busy)
        compare(bus.units.length, 0)
        verify(instance.problem.length > 0)
    }
}
