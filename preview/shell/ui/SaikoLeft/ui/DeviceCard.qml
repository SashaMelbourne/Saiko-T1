// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls as Controls
import org.kde.plasma.core as PlasmaCore
import "SaikoType.js" as T1
import org.kde.kirigami as Kirigami
import ".." as Devices

// Personal RC3 build. The owner identified their sole LAMZU Pro 1K as a Thorn.
// Vader's discrete scale is shown as a percentage. Describe the estimate in the tooltip and accessible text.
FocusScope {
    id: hud
    objectName: "deviceCard"
    readonly property var theme: parent?.theme ?? ({})
    readonly property int room: parent?.room ?? 0
    Devices.PadSource {
        id: source
        visibleDevices: 0
    }
    readonly property var pads: {
        const all=source.pads
        const single=all.filter(p=>p.kind==="lamzu").length===1
        return all.filter(p=>p.kind!=="lamzu"||single)
    }
    property var finishes: ({})
    function isBlack(p,index) {
        return p.kind==="dual" && (finishes[p.handle??index] ?? false)
    }
    function changeFinish() {
        if (!dual) return
        const copy=Object.assign({},finishes)
        copy[pad.handle??chosen]=!isBlack(pad,chosen)
        finishes=copy
        rear=false
        reveal()
    }
    readonly property bool slim: width < 172
    readonly property int inset: 12
    readonly property int inner: width - 2*inset
    readonly property color ink: T1.panelInk(theme)
    readonly property bool motion: (theme.motion ?? 100) > 0 && Kirigami.Units.shortDuration > 0
    readonly property int duration: motion ? Math.min(120, Kirigami.Units.shortDuration) : 0
    readonly property bool ru: Qt.locale().name.startsWith("ru")
    PhoneSource {
        id: phones
        active: hud.parent?.active === true && !!hud.Window.window?.visible
    }
    readonly property int count: pads.length+phones.rows.length
    function tileForPad(p,i) {
        const dark=isBlack(p,i)
        const image=p.kind==="lamzu"||p.kind==="m650"?"mouse.svg":"controller.svg"
        return Object.assign({},p,{asset:image,black:dark,model:label(p.kind),
            route:connectionText(p),transport:connectionGlyph(p),charging:p.powerState==="charging"})
    }
    function tileForPhone(p) {
        const asset="handset.svg"
        return Object.assign({},p,{asset:asset,kind:"phone",model:p.model || ((ru?"Телефон ":"Phone ")+p.number)})
    }
    property int chosen: -1
    property bool rear: false
    readonly property bool expanded: chosen >= 0 && chosen < pads.length
    readonly property var pad: pads[chosen] ?? ({})
    readonly property bool vader: pad.kind === "vader"
    readonly property bool dual: pad.kind === "dual"
    readonly property bool thorn: pad.kind === "lamzu"
    function aspect(kind) { return kind==="vader" ? 518/768 : kind==="dual" ? 500/716 : 308/480 }
    readonly property int standardArt: (thorn || pad.kind==="m650") ? 118 : Math.round(Math.min(inner,166)*aspect(pad.kind))
    readonly property int artHeight: Math.max(34,Math.min(standardArt, room-80))
    readonly property int footerY: 72 + artHeight
    readonly property int collapsedHeight: tiles.implicitHeight + (tiles.paged ? tiles.footer : 0)
    readonly property bool canOpen: room >= footerY + 8
    implicitHeight: !count ? 0 : expanded ? footerY+8 : collapsedHeight
    clip: true
    Accessible.role: Accessible.Grouping
    Accessible.name: ru ? "Устройства" : "Devices"
    function label(kind) {
        return ({vader:"Vader 5 Pro",lamzu:"LAMZU Thorn",m650:"Logi M650",btmouse:(ru?"Мышь":"Mouse"),dual:"DualSense",edge:width<209?"DS Edge":"DualSense Edge"})[kind]
            ?? (ru ? "Геймпад" : "Gamepad")
    }
    function hasScale(p) {
        return p?.kind==="vader" && !p.receiverOnly && p.online!==false &&
            !(Number.isInteger(p.battery) && p.battery>=0 && p.battery<=100) &&
            (p.steps===5 || p.steps===10) &&
            Number.isInteger(p.level) && p.level>=0 && p.level<=p.steps
    }
    function charge(p) {
        if (p?.receiverOnly || p?.online===false) return "—"
        if (hasScale(p)) return Math.round(100*p.level/p.steps) + "%"
        const n = p?.battery
        return Number.isInteger(n) && n >= 0 && n <= 100 ? n+"%" : "—"
    }
    function connectionGlyph(p) {
        if (p?.receiverOnly) return "receiver"
        if (p?.kind==="lamzu" && p.bus==="USB")
            return "receiver"
        switch (p?.bus) {
        case "USB": return "usb"
        case "BT": return "bluetooth"
        case "2.4G": return "radio"
        default: return "unknown"
        }
    }
    function connectionText(p) {
        switch (connectionGlyph(p)) {
        case "usb": return ru ? "Подключение по USB" : "USB connection"
        case "bluetooth": return "Bluetooth"
        case "radio": return ru ? "Радиоканал 2,4 ГГц" : "2.4 GHz wireless"
        case "receiver":
            if (p.kind==="lamzu" && charge(p)!=="—")
                return ru ? "USB-приёмник с данными о заряде" : "USB receiver reporting battery level"
            if (p.kind==="lamzu")
                return ru ? "USB-приёмник. Связь с мышью не подтверждена" : "USB receiver. Mouse link unconfirmed"
            return ru ? "USB-приёмник. Связь с геймпадом не подтверждена" : "USB receiver. Controller link unconfirmed"
        default: return ru ? "Тип подключения неизвестен" : "Connection type unknown"
        }
    }
    function chargeText(p) {
        if (hasScale(p)) {
            return ru ? "Примерный заряд " + charge(p) + " (" + p.level + " из " + p.steps + " делений)"
                      : "Estimated charge " + charge(p) + " (" + p.level + " of " + p.steps + " levels)"
        }
        const value = charge(p)
        if (value==="—") return ru ? "Заряд неизвестен" : "Battery level unknown"
        return (ru ? "Заряд " : "Battery ") + value
    }
    function describe(p) {
        const description=connectionText(p) + ". " + chargeText(p)
        if (p?.powerState==="charging") return description + (ru ? ". Заряжается" : ". Charging")
        if (p?.powerState==="full") return description + (ru ? ". Полный заряд" : ". Fully charged")
        return description
    }
    property bool keyboard: false
    function focusItem(item) {
        if (item && hud.activeFocus) item.forceActiveFocus(hud.keyboard ? Qt.TabFocusReason : Qt.MouseFocusReason)
    }
    function reveal() {
        appear.stop()
        if (motion) appear.start()
        else detail.opacity=1
    }
    function open(index) {
        if (!canOpen || index < 0 || index >= pads.length) { if (!source.watching) source.refresh(); return }
        chosen = index
        rear = false
        focusItem(head)
        reveal()
        if (!source.watching) source.refresh()
    }
    function back() {
        const n=chosen
        chosen=-1
        rear=false
        if (hud.keyboard && hud.activeFocus) tiles.moveTo(n)
    }
    function close() { chosen = -1; rear = false; if (tiles) tiles.page=0 }
    onMotionChanged: if (!motion) { appear.stop(); detail.opacity=1 }
    onVisibleChanged: if (!visible) { if (reader) reader.hide(); close() }
    onCountChanged: if (reader?.visible) reader.hide()
    onRoomChanged: if (reader?.visible) reader.hide()
    onCanOpenChanged: if (!canOpen) Qt.callLater(() => { if (!hud.canOpen) hud.close() })
    onPadsChanged: {
        const kinds = pads.map(p => p.kind + "/" + (p.kind==="lamzu" || p.kind==="vader" ? "usb" : p.bus) + "/" + (p.handle??"")).join(",")
        if (kinds!==previous && finishes) {
            const keep={}
            for (const p of pads) if(p.kind==="dual" && p.handle && finishes[p.handle]!==undefined)
                keep[p.handle]=finishes[p.handle]
            finishes=keep
        }
        if (kinds !== previous) { close(); previous = kinds }
    }
    property string previous: ""
    Keys.onEscapePressed: event => { keyboard=true; if (expanded) back(); else event.accepted=false }

    component Ink: Text {
        property bool title: false
        font.family: T1.interfaceFamily(hud.theme.uiFontMode)
        font.pixelSize: title ? (hud.slim ? 13 : 15) : (hud.slim ? 12 : 13)
        font.weight: title ? Font.Medium : Font.Normal
        font.features: ({ "tnum": 1 })
        verticalAlignment: Text.AlignVCenter
        textFormat: Text.PlainText
        maximumLineCount: 1
        elide: Text.ElideRight
        color: hud.ink
    }
    component Hit: T.AbstractButton {
        id: hit
        focusPolicy: Qt.StrongFocus
        onPressed: hud.keyboard = visualFocus
        Keys.onPressed: event => { hud.keyboard=true; event.accepted=false }
        hoverEnabled: true
        Accessible.name: text
        property bool passive: false
        readonly property bool inspected: reader.visible &&
            (hud.expanded ? reader.currentAction===hit : reader.footer && hit===pageButton)
        opacity: !passive && down ? .55 : 1
        property real emphasis: hovered || visualFocus ? 1 : .86
        Behavior on emphasis { enabled: hud.motion; NumberAnimation { duration: hud.duration } }
        HoverHandler { cursorShape: hit.passive ? Qt.ArrowCursor : Qt.PointingHandCursor }
        Keys.onReturnPressed: { hud.keyboard=true; click() }
        Keys.onEnterPressed: { hud.keyboard=true; click() }
        background: Rectangle {
            color: "transparent"
            radius: Math.min(14,height/2)
            border.width: hit.visualFocus || hit.inspected ? 1.5 : 0
            border.color: hud.ink
        }
    }
    component Picture: Item {
        id: picture
        required property string kind
        property bool hot: false
        property bool reverseSide: false
        property bool black: false
        readonly property bool known: ["vader","dual","lamzu","m650"].includes(kind)
        Image {
            id: photo
            visible: picture.known
            anchors.fill: parent
            objectName: "modelImage"
            fillMode: Image.PreserveAspectFit
            // Qt clips after decoding. Map the original crop into the reduced PNG.
            // Keep the receiver outside the Thorn crop and sampling independent of hover.
            readonly property rect crop: picture.kind==="lamzu" ? Qt.rect(67,48,252,442)
                : picture.black && picture.reverseSide ? Qt.rect(64,92,722,307)
                : picture.reverseSide ? Qt.rect(0,0,0,0)
                : picture.black ? Qt.rect(224,90,752,535)
                : picture.kind === "vader" ? Qt.rect(0,156,768,518)
                : picture.kind === "dual" ? Qt.rect(30,159,716,500) : Qt.rect(0,0,0,0)
            readonly property int fullHeight: picture.kind==="lamzu" ? 512
                : picture.black ? (picture.reverseSide ? 479 : 675) : 768
            readonly property real density: Window.window?.devicePixelRatio ?? 1
            readonly property real targetHeight: Math.max(1, height * density)
            readonly property int decoded: crop.height
                ? Math.min(fullHeight, 2 * Math.ceil(targetHeight * fullHeight / crop.height))
                : Math.ceil(2 * targetHeight)
            readonly property real ratio: decoded / fullHeight
            sourceSize.height: decoded
            sourceClipRect: crop.height
                ? Qt.rect(Math.round(crop.x * ratio), Math.round(crop.y * ratio),
                          Math.round(crop.width * ratio), Math.round(crop.height * ratio))
                : crop
            readonly property string stem: picture.kind==="m650" ? "m650"
                    : picture.kind==="lamzu" ? "thorn"
                    : picture.black ? (picture.reverseSide ? "dual-black-top" : "dual-black")
                    : picture.kind === "dual"
                    ? (picture.reverseSide ? "dual-rear" : "dual")
                    : !picture.reverseSide ? "vader"
                    : "back"
            source: visible ? Qt.resolvedUrl(hud.thorn || hud.pad.kind==="m650" ? "mouse.svg" : "controller.svg") : ""
            mipmap: true
            smooth: true
            scale: picture.hot ? 1 : .94
            Behavior on scale { enabled: hud.motion; NumberAnimation { duration: hud.duration } }
        }
        PadGlyph { visible: !picture.known || photo.status===Image.Error; anchors.centerIn: parent; width: Math.min(parent.width,parent.height); ink:hud.ink
            glyph: picture.kind==="m650" || picture.kind==="btmouse" ? "mouse" : "generic" }
    }
    component Status: Item {
        id: status
        required property var device
        height: 20
        objectName: "deviceStatus"
        property bool showForFocus: false
        readonly property string hint: hud.connectionText(device) + "\n" + hud.chargeText(device)
        readonly property int markSize: 16
        readonly property bool scaled: hud.hasScale(device)
        readonly property int gap: scaled && width<86 ? 2 : 4
        PadGlyph {
            id: connection
            objectName: "connection"
            glyph: hud.connectionGlyph(status.device)
            width: status.markSize
            ink: hud.ink
            anchors.verticalCenter: parent.verticalCenter
            Accessible.ignored: true
        }
        HoverHandler { id: overStatus; blocking: false }
        // Match WeatherLine and ClockBlock. Keep hints outside the narrow rail.
        Item {
            id: tipAnchor
            x: status.width + hud.inset + 10
            y: Math.round((status.height - hintPopup.implicitHeight) / 2) - 1
            width: 1
            height: 1
        }
        Controls.ToolTip {
            id: hintPopup
            objectName: "deviceStatusHint"
            popupType: Controls.Popup.Window
            parent: tipAnchor
            x: 0
            y: 0
            delay: 450
            visible: status.visible && status.enabled && hud.visible && hud.enabled
                && (overStatus.hovered || status.showForFocus)
            text: status.hint
        }
        Item {
            anchors.right: parent.right
            width: level.width + (symbol.visible ? status.markSize + status.gap : 0); height: parent.height
            PadGlyph {
                id:symbol; objectName: "batteryGlyph"
                visible: status.width >= connection.width + level.implicitWidth + status.markSize + 2*status.gap
                width: status.markSize; glyph: "battery"; ink: hud.ink; anchors.verticalCenter: parent.verticalCenter
                chargeFraction: level.text === "—" ? 0 : hud.hasScale(status.device)
                    ? status.device.level / status.device.steps : status.device.battery / 100
            }
            Ink {
                id: level; objectName: "charge"
                anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                text: hud.charge(status.device)
                font.pixelSize: status.scaled && status.width<86 ? 11 : hud.slim ? 12 : 13
            }
        }
    }

    DeviceGrid {
        id: tiles
        visible: !hud.expanded
        width: hud.width; height: implicitHeight
        theme: hud.theme; room: hud.room; motion: hud.motion
        devices: hud.pads.map((p,i)=>hud.tileForPad(p,i)).concat(phones.rows.map(p=>hud.tileForPhone(p)))
        details: hud.canOpen
        inspected: reading ? reader.index : -1
        reading: reader.visible
        onInspect: i => reader.begin(i)
        onActivate: (index,keyboard) => { hud.keyboard=keyboard; hud.open(index) }
    }

    Hit {
        id: pageButton
        objectName: "page"
        visible: !hud.expanded && tiles.pages > 1
        y: hud.collapsedHeight-tiles.footer; height: tiles.footer; width: hud.width
        text: (tiles.page+1)+" / "+tiles.pages
        Ink { anchors.centerIn: parent; text: parent.text }
        PadGlyph { glyph:"next"; ink:hud.ink; anchors.right: parent.right; anchors.rightMargin:hud.inset; y:7 }
        onClicked: { tiles.turn(1); reader.begin(-1) }
    }

    // The column never activates. Only a deliberate selection opens this
    // transient. Its key handler uses the grid's real, global item indices.
    Item {
        id: hintAnchor
        x: hud.width+10; y: hud.height/2; width: 1; height: 1
    }
    PlasmaCore.Dialog {
        id: reader
        objectName: "deviceInspector"
        type: PlasmaCore.Dialog.PopupMenu
        visualParent: hintAnchor
        location: PlasmaCore.Types.LeftEdge
        floating: 1
        hideOnWindowDeactivate: true
        property int index: -1
        property int action: 0
        readonly property bool footer: index === -1
        readonly property int first: tiles.page * tiles.slots * 2
        readonly property int limit: Math.min(hud.count,first+tiles.slots*2)
        readonly property var actions: [head,turn,finish].filter(control=>control.visible)
        readonly property var currentAction: hud.expanded ? actions[action] ?? head : null
        readonly property string caption: hud.expanded
            ? hud.label(hud.pad.kind)+" · "+(currentAction?.text ?? "")
            : footer ? (hud.ru ? "Страница " : "Page ")+pageButton.text : tiles.hintAt(index)
        function choose(i) {
            if (i!==-1 && !tiles.revealIndex(i)) return
            index=i
            action=0
            tiles.pointer=-1
        }
        function begin(i) {
            if (!tiles.paged || !hud.visible) return
            choose(i)
            show()
            requestActivate()
        }
        function move(step) {
            if (hud.expanded) {
                const n=actions.length
                if (n) action=(action+step+n)%n
                return
            }
            if (footer) choose(step>0 ? first : limit-1)
            else if (index+step<first || index+step>=limit) choose(-1)
            else choose(index+step)
        }
        function vertical(direction) {
            if (hud.expanded || footer) { move(direction); return }
            const i=index+2*direction
            choose(i>=0 && i<hud.count ? i : -1)
        }
        function use() {
            if (hud.expanded) {
                const item=currentAction
                if (item) item.click()
            } else if (footer) tiles.turn(1)
            else if (tiles.canActivate(index)) { hud.keyboard=true; hud.open(index) }
        }
        function leave() {
            if (!hud.expanded) { hide(); return }
            const saved=hud.chosen
            hud.back()
            choose(saved)
        }
        onVisibleChanged: if (!visible) { index=-1; action=0 }
        mainItem: Controls.Label {
            objectName: "deviceReader"
            width: Math.max(1,Math.min(256,Math.ceil(implicitWidth)))
            height: Math.max(1,Math.ceil(implicitHeight))
            text: reader.caption
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            Item {
                focus: true
                Keys.onTabPressed: reader.move(1)
                Keys.onBacktabPressed: reader.move(-1)
                Keys.onRightPressed: reader.move(1)
                Keys.onLeftPressed: reader.move(-1)
                Keys.onUpPressed: reader.vertical(-1)
                Keys.onDownPressed: reader.vertical(1)
                Keys.onSpacePressed: reader.use()
                Keys.onEnterPressed: reader.use()
                Keys.onReturnPressed: reader.use()
                Keys.onEscapePressed: reader.leave()
            }
        }
    }

    // Consume a wheel event before the viewport. Keep clicks with the buttons
    // and tiles. A mouse notch can carry both pixelDelta and angleDelta.
    MouseArea {
        anchors.fill: parent
        enabled: tiles.paged && !hud.expanded
        acceptedButtons: Qt.NoButton
        scrollGestureEnabled: true
        property real fraction: 0
        onExited: fraction=0
        onWheel: wheel => {
            const amount=wheel.angleDelta.y ? wheel.angleDelta.y/120 : wheel.pixelDelta.y/48
            wheel.accepted=!!amount
            if (!amount) return
            if (reader.visible) reader.hide()
            if (fraction*amount<0) fraction=0
            fraction+=amount
            if (Math.abs(fraction)>=1) {
                const next=tiles.page+(fraction<0 ? 1 : -1)
                if (next>=0 && next<tiles.pages) tiles.turn(fraction<0 ? 1 : -1)
                fraction=0
            }
        }
    }

    Item {
        id: detail
        Accessible.role: Accessible.Grouping
        Accessible.name: hud.expanded ? hud.label(hud.pad.kind) : ""
        Accessible.description: hud.expanded ? hud.describe(hud.pad) : ""
        NumberAnimation {
            id: appear; target:detail; property:"opacity"
            from:.45; to:1; duration:hud.duration; easing.type:Easing.OutCubic
        }
        visible: hud.expanded
        width: hud.width; height: hud.height
        Hit {
            id: head
            objectName: "back"; x: 2; y: 3; width: 36; height: 38
            // Keep the focus cue clear of the centered title at 134 dp.
            // Insets affect the background only, not the original hit target.
            leftInset: 8; rightInset: 8
            topInset: 9; bottomInset: 9
            text: hud.ru ? "Назад" : "Back"
            onClicked: hud.back()
            PadGlyph { glyph:"back"; anchors.centerIn: parent; ink:hud.ink; opacity:head.emphasis }
        }
        Ink {
            title: true; y: 3; height: 38; x: hud.slim ? 32 : 36
            width: parent.width-2*x; horizontalAlignment: Text.AlignHCenter
            text: hud.label(hud.pad.kind)
            fontSizeMode: Text.HorizontalFit; minimumPixelSize: 11
        }
        Picture {
            objectName: "heroArt"; x: hud.inset; y: 42; width: hud.inner; height: hud.artHeight
            kind: hud.pad.kind ?? ""; hot: true
            black: hud.isBlack(hud.pad,hud.chosen)
            reverseSide: hud.rear
        }
        Hit {
            id: turn
            objectName:"turn"
            x: hud.inset; y:42; width: hud.inner; height: hud.artHeight
            visible: hud.dual || hud.vader
            text: hud.rear ? (hud.ru ? "Вид спереди" : "Front view")
                : hud.isBlack(hud.pad,hud.chosen) ? (hud.ru ? "Вид сверху" : "Top view") : (hud.ru ? "Вид сзади" : "Rear view")
            onClicked: { hud.rear=!hud.rear; hud.reveal() }
        }
        Status {
            y: hud.footerY-25; x:hud.inset; width:hud.inner; device:hud.pad
        }
        Hit {
            id: finish
            objectName:"dualFinish"
            visible: hud.dual
            x: parent.width-38; y: 3; width: 36; height: 38
            text: hud.isBlack(hud.pad,hud.chosen) ? (hud.ru?"Показать белый корпус":"Show white finish")
                 : (hud.ru?"Показать чёрный корпус":"Show black finish")
            onClicked: hud.changeFinish()
            PadGlyph {
                glyph:"gear"; width:17; ink:hud.ink; anchors.centerIn:parent; opacity:finish.emphasis
                rotation: finish.hovered && hud.motion ? 18 : 0
                Behavior on rotation { enabled:hud.motion; NumberAnimation { duration:hud.duration } }
            }
        }
    }
}
