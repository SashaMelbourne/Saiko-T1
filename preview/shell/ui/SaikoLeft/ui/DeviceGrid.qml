// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import "SaikoType.js" as T1

// Only the foreground. The panel owns its existing R24 backing surface.
FocusScope {
    id: grid
    objectName: "deviceGrid"
    required property var devices
    required property var theme
    required property int room
    readonly property color ink: T1.panelInk(theme)
    required property bool motion
    required property bool details
    property int pointer: -1
    property int inspected: -1
    property bool reading: false
    signal inspect(int index)
    function hintAt(index) { return tiles.itemAt(index)?.hint ?? "" }
    function canActivate(index) { return tiles.itemAt(index)?.interactive === true }
    function revealIndex(index) {
        if (index<0 || index>=devices.length) return false
        if (paged) page=Math.floor(index/(2*slots))
        return true
    }
    signal activate(int index, bool keyboard)
    readonly property real viewportOffset: Math.max(0,viewport.contentY-6)
    readonly property int firstDevice: 2 * (paged ? page * slots : Math.floor(viewportOffset/pitch))
    readonly property int rows: Math.ceil(devices.length/2)
    readonly property int inset: 12
    readonly property int gap: width < 160 ? 6 : 9
    readonly property real slotWidth: (width-2*inset-gap)/2
    readonly property int fullPitch: rows>2 ? Math.max(56, Math.min(84,Math.floor((room-12)/rows)))
        : Math.max(68,Math.min(90,Math.floor((room-12)/Math.max(1,rows))))
    // Keep complete pairs in the viewport. The 32 dp page control stays in
    // the same place on the final, shorter page, just like DeviceCard.
    readonly property int footer: 32
    readonly property bool paged: rows > 1 && rows*fullPitch+12 > room && room >= footer+12+48
    readonly property int slots: paged ? Math.max(1, Math.floor((room-footer-12)/fullPitch)) : Math.max(1, rows)
    readonly property int pages: Math.ceil(rows/slots)
    readonly property int pitch: paged ? Math.min(90,Math.floor((room-footer-12)/slots)) : fullPitch
    readonly property int body: rows ? Math.min(rows,slots)*pitch+12 : 0
    property int page: 0
    onPagesChanged: page=Math.max(0,Math.min(page,pages-1))
    onSlotsChanged: page=0
    implicitHeight: Math.min(room,body)

    function turn(direction) {
        if (pages <= 1) return
        pointer=-1
        page=(page+direction+pages)%pages
    }
    Accessible.role: Accessible.List
    Accessible.name: "Устройства"
    function bounded(p) {
        if (p.receiverOnly || p.online===false) return -1
        return Number.isInteger(p.battery) && p.battery>=0 && p.battery<=100 ? p.battery : -1
    }
    function steps(p) {
        return p.kind==="vader" && bounded(p)<0 && !p.receiverOnly && p.online!==false &&
            (p.steps===5 || p.steps===10) && Number.isInteger(p.level) && p.level>=0 && p.level<=p.steps ? p.level : -1
    }
    function estimated(p) {
        return Math.round(100*p.level/p.steps)+"%"
    }
    function label(p) {
        if (p.online===false) return "Не в сети"
        if (steps(p)>=0) return "Уровень заряда " + p.level + " из " + p.steps + " (" + estimated(p) + ")"
        if (bounded(p)<0) return "Заряд неизвестен"
        return "Заряд " + p.battery + "%" + (p.charging===true ? ", заряжается" : "")
    }
    function moveTo(i) {
        const f=tiles.itemAt(i)
        if (!f) return false
        revealIndex(i)
        f.forceActiveFocus(Qt.TabFocusReason)
        return true
    }
    Flickable {
        id: viewport
        objectName: "viewport"
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: grid.body
        interactive: contentHeight>height
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        onContentHeightChanged: returnToBounds()
        onHeightChanged: returnToBounds()
        Repeater {
            id: tiles
            model: grid.devices.length
            delegate: Item {
                id: tile
                required property int index
                readonly property var device: grid.devices[index] ?? ({})
                readonly property int level: grid.steps(device)
                readonly property int percentage: grid.bounded(device)
                readonly property bool phone: device.kind==="phone"
                readonly property bool fast: grid.pitch<74
                readonly property bool charging: percentage>=0 && device.charging===true
                readonly property bool hot: over.hovered || keyboardFocus
                readonly property bool interactive: !phone && grid.details
                readonly property bool keyboardFocus: grid.inspected===index || (!grid.reading && activeFocus && grid.pointer<0)
                function showDetail(keyboard) { if (interactive) grid.activate(index,keyboard) }
                readonly property alias popup: tip
                readonly property string hint: (device.model ?? "Устройство") + " · " + grid.label(device)
                    + (device.route && device.online!==false ? "\n"+device.route : "")
                objectName: "tile"+index
                x: grid.inset+(index%2)*(width+grid.gap)
                visible: !grid.paged || Math.floor(index/(2*grid.slots))===grid.page
                y: 6+(Math.floor(index/2)%grid.slots)*grid.pitch
                width: grid.slotWidth
                height: grid.pitch
                focusPolicy: Qt.TabFocus
                Accessible.role: interactive ? Accessible.Button : Accessible.ListItem
                Accessible.onPressAction: tile.interactive ? tile.showDetail(true) : grid.paged && grid.inspect(index)
                Keys.onReturnPressed: event=> { event.accepted=interactive; showDetail(true) }
                Keys.onEnterPressed: event=> { event.accepted=interactive; showDetail(true) }
                Keys.onSpacePressed: event=> { event.accepted=interactive; showDetail(true) }
                TapHandler {
                    enabled: tile.interactive || grid.paged
                    gesturePolicy: TapHandler.DragThreshold
                    onTapped: { if (tile.interactive) tile.showDetail(false); else grid.inspect(tile.index) }
                }
                Accessible.name: device.model ?? "Устройство"
                Accessible.description: grid.label(device)+(device.route && device.online!==false ? ". "+device.route : "")
                Keys.onLeftPressed: e=>e.accepted=index%2===1 && grid.moveTo(index-1)
                Keys.onRightPressed: e=>e.accepted=index%2===0 && grid.moveTo(index+1)
                Keys.onDownPressed: e=>e.accepted=grid.moveTo(index+2)
                Keys.onUpPressed: e=>e.accepted=grid.moveTo(index-2)
                onActiveFocusChanged: {
                    if (!activeFocus) return
                    grid.pointer=-1
                    if (!viewport.interactive) return
                    if (y<viewport.contentY) viewport.contentY=Math.max(0,y-6)
                    else if (y+height>viewport.contentY+viewport.height)
                        viewport.contentY=Math.min(grid.body-viewport.height,y+height+6-viewport.height)
                }
                HoverHandler {
                    id: over
                    cursorShape: tile.interactive || grid.paged ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onHoveredChanged: {
                        if (hovered) grid.pointer=tile.index
                        else if (grid.pointer===tile.index) grid.pointer=-1
                    }
                }
                Component.onDestruction: if (grid && grid.pointer===index) grid.pointer=-1
                readonly property bool pointing: visible && over.hovered && grid.pointer===index && !viewport.moving
                property bool dwell: false
                onPointingChanged: {
                    pause.stop()
                    dwell=false
                    if (pointing) pause.start()
                }
                Timer {
                    id: pause; interval:450; repeat:false
                    onTriggered: tile.dwell=tile.pointing
                }
                Rectangle {
                    anchors.fill: parent
                    visible: tile.keyboardFocus
                    objectName: "focusRing"+tile.index
                    color: "transparent"
                    radius: 12
                    border.color: grid.ink
                    border.width: visible ? 1 : 0
                }
                Item {
                    id: anchor
                    x: grid.width-tile.x+10
                    y: tile.height/2
                    width: 1; height: 1
                }
                Controls.ToolTip {
                    id: tip
                    objectName: "hint"+tile.index
                    parent: anchor
                    x: 0; y: -Math.round(implicitHeight/2)
                    popupType: Controls.Popup.Window
                    delay: 0
                    visible: !grid.reading && grid.visible && tile.visible && (tile.keyboardFocus || (tile.pointing && tile.dwell)) && !viewport.moving && tile.y+tile.height>viewport.contentY
                        && tile.y<viewport.contentY+viewport.height
                    text: tile.hint
                }
                Row {
                    id: header
                    objectName: "meter"+tile.index
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: tile.fast ? 1 : 4
                    spacing: 2
                    height: 18
                    opacity: tile.hot ? 1 : .93
                    Item {
                        id: signalIcon
                        width: 18; height: 14
                        anchors.verticalCenter: parent.verticalCenter
                        visible: mark.glyph!=="" && tile.width>=width+header.spacing+digits.implicitWidth
                            + ((tile.level>=0 || tile.percentage>=0) ? 16+header.spacing : 0)
                        PadGlyph {
                            id: mark; objectName: "signal"+tile.index
                            width:14
                            glyph: tile.charging ? "bolt" : (tile.device.transport ?? "")
                            ink:grid.ink
                        }
                    }
                    // Keep the hardware scale in the tooltip and accessible description.
                    PadGlyph {
                        objectName: "cell"+tile.index
                        visible: tile.level>=0 || (tile.percentage>=0 &&
                            tile.width>=digits.implicitWidth+width+header.spacing+(signalIcon.visible ? signalIcon.width+header.spacing : 0))
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16; glyph: "battery"; ink: grid.ink
                        chargeFraction: tile.level>=0 ? tile.level/tile.device.steps
                            : tile.percentage<0 ? 0 : tile.percentage/100
                    }
                    Text {
                        id: digits
                        objectName: "value"+tile.index
                        text: tile.level>=0 ? grid.estimated(tile.device)
                            : tile.percentage<0 ? "—" : tile.percentage+"%"
                        color: grid.ink
                        font.family: T1.interfaceFamily(grid.theme.uiFontMode)
                        font.weight: Font.Medium
                        font.pixelSize: tile.width<56 ? 11 : tile.width<63 ? 12 : 13
                        font.features: ({"tnum":1})
                        verticalAlignment: Text.AlignVCenter
                        height: 18
                        textFormat: Text.PlainText
                    }
                }
                Item {
                    id: art
                    objectName: "art"+tile.index
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: tile.width
                    y: header.y+header.height+(tile.fast ? 2 : 4)
                    height: tile.height-y-(tile.fast ? 5 : 8)
                    scale: tile.hot ? 1 : .945
                    opacity: tile.device.online===false ? .54 : 1
                    Behavior on scale { enabled: grid.motion; NumberAnimation { duration:100; easing.type:Easing.OutCubic } }
                    Image {
                        objectName: "img"+tile.index
                        id: photo
                        readonly property string artFile: tile.device.kind==="m650" ? "mouse.svg"
                            : tile.device.kind==="btmouse" ? "" : (tile.device.asset ?? "")
                        visible: artFile!==""
                        anchors.fill: parent
                        source: visible ? Qt.resolvedUrl(artFile) : ""
                        sourceSize.height: tile.device.kind==="m650"
                            ? Math.max(1,Math.ceil(2 * height * (Window.window?.devicePixelRatio ?? 1))) : -1
                        sourceClipRect: tile.device.kind==="lamzu" ? Qt.rect(67,48,252,442)
                            : tile.device.kind==="vader" ? Qt.rect(0,156,768,518)
                            : tile.device.kind==="dual" ? (tile.device.black ? Qt.rect(224,90,752,535) : Qt.rect(30,159,716,500))
                            : Qt.rect(0,0,0,0)
                        fillMode: Image.PreserveAspectFit
                        smooth: true; mipmap: true
                    }
                    PadGlyph {
                        visible: !photo.visible || photo.status===Image.Error
                        anchors.centerIn: parent
                        width: Math.min(art.height,art.width)
                        ink: grid.ink
                        glyph: tile.device.kind==="m650" || tile.device.kind==="btmouse" ? "mouse" : "generic"
                    }
                }
            }
        }
    }
}
