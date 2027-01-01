// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.workspace.dbus as DBus

// Private in-process model. Pin calls to the current unique owner. Do not
// auto-start KDE Connect, discover devices, call plugins or store identities.
Item {
    id: feed
    visible: false
    required property bool active
    readonly property string host: "org.kde.kdeconnect"
    readonly property string root: "/modules/kdeconnect"
    readonly property string device: host+".device"
    readonly property string cell: device+".battery"
    property string owner: ""
    property int epoch: 0
    property int serial: 0
    property var pending: []
    property var peers: []
    property var slotsByIndex: []
    readonly property var rows: slotsByIndex.filter(v=>!!v)
    function safeModel(raw) {
        if (typeof raw!=="string") return ""
        if (/\bpixel[ _-]*10\b/i.test(raw)) return "Pixel 10"
        if (/\biphone\b/i.test(raw)) return "iPhone"
        return ""
    }
    function clear() {
        ++epoch
        ++serial
        owner=""
        slotsByIndex=[]
        peers=[]
    }
    function receive(message,done) {
        const generation=epoch
        const reply=DBus.SessionBus.asyncCall(message)
        pending=[...pending,reply]
        function finished() {
            feed.pending=feed.pending.filter(p=>p!==reply)
            if (generation!==feed.epoch || !feed.active) return
            const value=reply.isError ? null : reply.value
            done(value?.value ?? value)
        }
        if (reply.isFinished) finished()
        else reply.finished.connect(finished)
    }
    function attach() {
        clear()
        if (!active || !service.registered) return
        receive({service:"org.freedesktop.DBus",path:"/org/freedesktop/DBus",iface:"org.freedesktop.DBus",
            member:"GetNameOwner",arguments:[host]},function(value) {
            if (typeof value!=="string" || !/^:[0-9]+\.[0-9]+$/.test(value)) return
            feed.owner=value
            feed.enumerate()
        })
    }
    function enumerate() {
        const revision=++serial
        if (!active || !owner) return
        receive({service:owner,path:root,iface:host+".daemon",member:"devices",arguments:[false,true]},function(value) {
            if (revision!==feed.serial) return
            const ids=value==null ? [] : Array.from(value)
            const next=ids.length<=32 && ids.every((id,i)=>typeof id==="string" &&
                /^[A-Za-z0-9_]{1,128}$/.test(id) && ids.indexOf(id)===i) ? ids.sort() : []
            if (next.join(",")===feed.peers.join(",")) {
                for (let i=0;i<watchers.count;i++) watchers.itemAt(i)?.invalidate(false)
                return
            }
            feed.slotsByIndex=[]
            feed.peers=next
        })
    }
    DBus.DBusServiceWatcher {
        id: service
        busType: DBus.BusType.Session
        watchedService: feed.active ? feed.host : ""
        onRegisteredChanged: if (!registered) feed.clear(); else Qt.callLater(feed.attach)
    }
    DBus.DBusServiceWatcher {
        busType: DBus.BusType.Session
        watchedService: feed.owner
        onRegisteredChanged: if (!registered && feed.owner && feed.active) Qt.callLater(feed.attach)
    }
    DBus.SignalWatcher {
        busType: DBus.BusType.Session
        enabled: feed.active && feed.owner!==""
        service: feed.owner
        path: feed.root
        iface: feed.host+".daemon"
        function dbusdeviceListChanged(): void { feed.enumerate() }
    }
    Repeater {
        id: watchers
        model: feed.peers
        delegate: Item {
            id: peer
            required property string modelData
            required property int index
            readonly property string path: feed.root+"/devices/"+modelData
            readonly property string pathCell: path+"/battery"
            property bool ready: false
            property bool batteryWatch: false
            property int revision: 0
            // One D-Bus property chain per peer. Invalidation clears the
            // displayed battery immediately, but never starts a second chain
            // until the obsolete request has returned.
            property bool reading: false
            property var modelLabel: null
            function current(t) {
                return peer && ready && revision===t && feed.active && !!feed.owner
                    && feed.peers[index]===modelData
            }
            function store(value) {
                const copy=feed.slotsByIndex.slice()
                copy[index]=value
                feed.slotsByIndex=copy
            }
            function invalidate(reset) {
                if (!ready) return
                ++revision
                if (reset) {
                    modelLabel=null
                    batteryWatch=false
                    store(null)
                } else {
                    const row=feed.slotsByIndex[index]
                    if (row && (row.battery!==null || row.charging))
                        store(Object.assign({},row,{battery:null,charging:false}))
                }
                if (!reading) Qt.callLater(peer.read)
            }
            function drained(t) {
                reading=false
                if (ready && revision!==t && feed.active) Qt.callLater(peer.read)
            }
            function read() {
                const t=revision
                if (reading || !current(t)) return
                reading=true
                function get(field,callback) {
                    const battery=["hasBattery","charge","isCharging"].includes(field)
                    if (!peer) return
                    if ((!battery && !["isPaired","type","name","isReachable"].includes(field)) || !peer.current(t)) {
                        peer.drained(t)
                        return
                    }
                    feed.receive({service:feed.owner,path:battery ? peer.pathCell : peer.path,
                        iface:"org.freedesktop.DBus.Properties",member:"Get",
                        arguments:[battery ? feed.cell : feed.device,field]},function(value) {
                        if (!peer) return
                        if (peer.current(t)) callback(value)
                        else peer.drained(t)
                    })
                }
                function finish(online,level,charging) {
                    const valid=online===true && Number.isInteger(level) && level>=0 && level<=100
                    peer.store({number:peer.index+1,model:peer.modelLabel,online:online===true,
                        offline:online===false,battery:valid ? level : null,charging:valid && charging===true})
                    peer.drained(t)
                }
                function checkLink() {
                    get("isReachable",online=>{
                        peer.batteryWatch=online===true
                        if (!peer.batteryWatch) { finish(online); return }
                        get("hasBattery",has=>{
                            if (has!==true) { finish(true); return }
                            get("charge",level=>get("isCharging",charging=>finish(true,level,charging)))
                        })
                    })
                }
                function hide() { peer.modelLabel=null; peer.batteryWatch=false; peer.store(null); peer.drained(t) }
                get("isPaired",paired=>{
                    if (paired!==true) { hide(); return }
                    get("type",kind=>{
                        if (kind!=="phone") { hide(); return }
                        if (peer.modelLabel!==null) checkLink()
                        else get("name",value=>{ peer.modelLabel=feed.safeModel(value); checkLink() })
                    })
                })
            }
            DBus.SignalWatcher {
                busType: DBus.BusType.Session
                service: feed.owner
                path: peer.path
                iface: feed.device
                enabled: feed.active && feed.owner!=="" && peer.ready
                function dbusreachableChanged(value: bool): void { peer.invalidate(false) }
                function dbuspairStateChanged(value: int): void { peer.invalidate(true) }
                function dbuspluginsChanged(): void { peer.invalidate(false) }
                function dbustypeChanged(value: string): void { peer.invalidate(true) }
                function dbusnameChanged(value: string): void { peer.invalidate(true) }
            }
            DBus.SignalWatcher {
                busType: DBus.BusType.Session
                service: feed.owner
                path: peer.pathCell
                iface: feed.cell
                enabled: feed.active && feed.owner!=="" && peer.ready && peer.batteryWatch
                function dbusrefreshed(charging: bool, charge: int): void { peer.invalidate(false) }
            }
            Component.onCompleted: { ready=true; invalidate(false) }
            Component.onDestruction: ready=false
        }
    }
    onActiveChanged: if (!active) clear(); else Qt.callLater(attach)
    Component.onCompleted: if (active) Qt.callLater(attach)
    Component.onDestruction: { ++epoch; ++serial }
}
