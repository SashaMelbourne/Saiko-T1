// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import "../Usage" as UI
import "../Usage/SaikoType.js" as T1
import "../Usage/UsageTheme.js" as Theme

// Present the most recent completed game session. No sensors, files or APIs
// are accessed here: the parent supplies a validated, locally sourced snapshot.
// A graph exists only when the producer supplies time-ordered sampled means.
Item {
    id: root
    objectName: "gamingHistoryCard"
    property var snapshot: ({})
    property bool light: false
    property bool showSurface: false
    property bool embedded: false
    property bool russian: Qt.locale().name.startsWith("ru")
    readonly property var historyPalette: Theme.palette(light)
    readonly property color ink: historyPalette.ink
    readonly property color muted: historyPalette.secondary
    readonly property real dpr: Window.window?.devicePixelRatio ?? Screen.devicePixelRatio ?? 1
    readonly property int pad: embedded ? 12 : width < 180 ? 12 : 14
    readonly property bool complete: valid(snapshot?.seconds,1,604800)
    readonly property bool hasFps: complete && valid(snapshot?.fps,1,10000)
    readonly property bool hasLow: hasFps && valid(snapshot?.low,1,10000)
    readonly property bool hasThrottle: complete && valid(snapshot?.throttle,0,604800000)
    readonly property bool hasCpu: complete && valid(snapshot?.cpu,-30,180)
    readonly property bool hasGpu: complete && valid(snapshot?.gpu,-30,180)
    readonly property bool hasThermals: hasCpu || hasGpu
    readonly property bool thermalHero: !hasFps && hasThermals
    readonly property string traceName: hasFps ? "FPS" : hasCpu ? "CPU" : hasGpu ? "GPU" : ""
    readonly property var samples: hasFps ? series(snapshot?.fpsSeries) : hasCpu ? series(snapshot?.cpuSeries,-30,180) : hasGpu ? series(snapshot?.gpuSeries,-30,180) : []
    readonly property bool hasChart: complete && samples.length >= 2
    readonly property string titleText: complete && typeof snapshot?.gameName === "string" && snapshot.gameName.trim().length ? snapshot.gameName.trim() : tr("Сессия","Session")
    readonly property string dateText: complete && typeof snapshot?.ended === "string" ? snapshot.ended.slice(0,40) : ""
    readonly property string durationText: complete ? duration(snapshot.seconds) : "—"
    implicitWidth: 183
    implicitHeight: width
    width: implicitWidth
    height: implicitHeight
    clip: true
    Accessible.role: Accessible.StaticText
    Accessible.name: !complete ? tr("Нет игровых сессий","No game sessions") : titleText + ", " + dateText + ", " + durationText + ", " + (hasFps ? Math.round(snapshot.fps) + " FPS" : tr("FPS нет данных","FPS unavailable")) + ", CPU " + temperature(snapshot.cpu) + ", GPU " + temperature(snapshot.gpu)

    function tr(a: string, b: string): string { return russian ? a : b }
    function valid(n, low, high): bool { return typeof n === "number" && Number.isFinite(n) && n >= low && n <= high }
    function temperature(n): string { return valid(n,-30,180) ? Math.round(n) + "°" : "—" }
    function duration(n): string {
        let m=Math.floor(n/60), h=Math.floor(m/60)
        if(h) return h+tr("ч ","h ")+(m%60)+tr("м","m")
        if(m) return m+tr(" мин"," min")
        return Math.floor(n)+tr(" с"," s")
    }
    function series(v, minimum=0, maximum=10000): var {
        if(!Array.isArray(v)||v.length<2||v.length>120||!v.every(n=>valid(n,minimum,maximum)))return []
        return v.slice()
    }
    function throttleText(n): string { return n===0 ? tr("Троттлинга нет","No throttling") : tr("Троттлинг ","Throttling ") + (n/1000).toLocaleString(Qt.locale(russian?"ru_RU":"en_US"),'f',1) + tr(" с"," s") }

    component Label: UI.SaikoText { color: root.muted; textRole: T1.caption; renderType: Text.NativeRendering }
    component Value: UI.SaikoText { color: root.ink; textRole: T1.heading; font.features: ({"tnum":1}); renderType: Text.NativeRendering }
    component Divider: Rectangle { width: parent.width; height: 1 / root.dpr; color: root.ink; opacity: Theme.dividerAlpha; antialiasing: false }

    UI.SaikoSurface { anchors.fill: parent; radius: Theme.radii.dock; visible: root.showSurface; color: Qt.alpha(root.historyPalette.popup,root.historyPalette.popupAlpha) }

    Item {
        id: content
        x: root.pad; y: root.embedded ? 0 : Math.round((root.height-height)/2)
        width: root.width-2*root.pad; height: root.embedded ? Math.max(0,root.height-4) : Math.min(root.height-2*root.pad, 183-2*root.pad+Math.min(42,Math.max(0,root.width-183)))
        visible: root.complete

        Row {
            id: meta; width: parent.width; height: root.embedded?16:20; spacing: 6
            UI.SaikoText {
                objectName:"gameTitle"; text: root.embedded ? root.dateText : root.titleText; textRole:root.embedded?T1.caption:T1.title; color:root.embedded?root.muted:root.ink; renderType:Text.NativeRendering
                width: Math.max(0, parent.width-sessionDuration.width-(sessionDuration.visible ? 6 : 0)); height:parent.height
            }
            Label { id:sessionDuration; objectName:"sessionDuration"; text:root.hasFps||root.thermalHero?root.durationText:""; visible:root.hasFps||root.thermalHero; height:parent.height; width:visible?Math.ceil(durationMeasure.advanceWidth):0 }
        }
        TextMetrics { id:durationMeasure; text:sessionDuration.text; font:sessionDuration.font
        }
        Label { id:ended; objectName:"sessionEnded"; y:meta.height+1; text:root.dateText; width:parent.width; height:16; visible:!root.embedded && text.length>0 }

        Item {
            id:hero; objectName:"hero"; y: ended.visible ? ended.y+ended.height+6 : meta.height+6
            width:parent.width; height:41
            Value { id:primary; objectName:"primaryValue"; text:root.hasFps?Math.round(root.snapshot.fps):root.thermalHero?root.temperature(root.hasCpu?root.snapshot.cpu:root.snapshot.gpu):root.durationText; textRole:T1.query; width: root.thermalHero ? Math.floor((parent.width-12)/2) : Math.round(parent.width*.64); height:26; fontSizeMode:Text.HorizontalFit; minimumPixelSize:17 }
            Label { y:primary.height+1; text:root.hasFps?root.tr("Средний FPS","Average FPS"):root.thermalHero?(root.hasCpu?"CPU":"GPU")+root.tr(" · макс."," · peak"):root.tr("Длительность","Duration"); width:primary.width; height:14 }
            Value { id:secondary; objectName:"secondaryValue"; anchors.right:parent.right; text:root.hasFps?(root.hasLow?Math.round(root.snapshot.low):"—"):root.thermalHero&&root.hasCpu ? root.temperature(root.snapshot.gpu) : "—"; horizontalAlignment:Text.AlignRight; textRole:root.thermalHero?T1.query:T1.heading; width:parent.width-primary.width-(root.thermalHero?12:8); height:26 }
            Label { y:primary.height+1; x:secondary.x; text:root.hasFps?"1% low":root.thermalHero&&root.hasCpu?"GPU"+root.tr(" · макс."," · peak"):"FPS"; horizontalAlignment:Text.AlignRight; width:secondary.width; height:14 }
        }
        Item {
            id:spark; objectName:"fpsChart"; y:hero.y+hero.height+3; width:parent.width; height:Math.max(0,memories.y-y-5); visible:root.hasChart && height>=12
            Label { visible:root.thermalHero; text:root.traceName; textRole:T1.micro; width:27; height:14; anchors.verticalCenter:parent.verticalCenter }
            Canvas {
                id: chartCanvas
                x:root.thermalHero ? 30 : 0; y:0; width:parent.width-x; height:parent.height
                onPaint: {
                    const c=getContext("2d"); c.clearRect(0,0,width,height)
                    const pts=root.samples;if(pts.length<2)return
                    const a=Math.min(...pts), b=Math.max(...pts), d=b-a
                    c.strokeStyle=root.historyPalette.accent; c.lineWidth=1.5; c.lineJoin="round"; c.lineCap="round"
                    c.beginPath()
                    for(let i=0;i<pts.length;i++) {let x=1+(width-2)*i/(pts.length-1),y=d?1+(height-2)*(1-(pts[i]-a)/d):height/2; if(i)c.lineTo(x,y);else c.moveTo(x,y)}
                    c.stroke()
                }
                Connections { target:root;function onSamplesChanged(){chartCanvas.requestPaint()} function onLightChanged(){chartCanvas.requestPaint()} }
                Component.onCompleted: requestPaint()
                onVisibleChanged: if(visible) requestPaint()
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
            }
        }
        Label { id: status; objectName:"throttleStatus"; visible:!root.hasChart && root.hasFps && root.hasThrottle && memories.y>hero.y+hero.height+15; y:hero.y+hero.height+4; width:parent.width; text:root.hasThrottle ? root.throttleText(root.snapshot.throttle):""; color:root.snapshot?.throttle>0?root.historyPalette.warning:root.muted; textRole:T1.micro; height:14 }

        Item {
            id:memories; objectName:"temperatureGroup"; anchors.bottom:parent.bottom; width:parent.width; height:40
            Divider { y:0 }
            Row {
                id:temps; y:7; width:parent.width; height:33; spacing:12
                Repeater {
                    model: root.hasFps || !root.thermalHero ? [{label:"CPU"+root.tr(" · макс."," · peak"),value:root.temperature(root.snapshot?.cpu),warn:false},{label:"GPU"+root.tr(" · макс."," · peak"),value:root.temperature(root.snapshot?.gpu),warn:false}] : [{label:"FPS",value:"—",warn:false},{label:root.tr("Троттлинг","Throttling"),value:root.hasThrottle?(root.snapshot.throttle/1000).toLocaleString(Qt.locale(root.russian?"ru_RU":"en_US"),'f',1)+root.tr(" с"," s"):"—",warn:root.hasThrottle&&root.snapshot.throttle>0}]
                    delegate: Item {
                        required property var modelData
                        width: (temps.width-temps.spacing)/2; height:temps.height
                        Label { text: modelData.label; height:14; width:parent.width; textRole:T1.micro }
                        Value { objectName: modelData.label+"Value"; y:14; text:modelData.value; width:parent.width; height:19; textRole:T1.measurement; color:modelData.warn?root.historyPalette.warning:root.ink }
                    }
                }
            }
        }
    }
    Column {
        anchors.centerIn:parent; width:Math.max(0,parent.width-2*root.pad); spacing:6; visible:!root.complete
        UI.SaikoText { width:parent.width; horizontalAlignment:Text.AlignHCenter; text:root.tr("Нет сессий","No sessions"); textRole:T1.heading;color:root.ink }
        Label { width:parent.width; horizontalAlignment:Text.AlignHCenter; text:root.tr("После первой игры","After your first game") }
    }
    readonly property var metrics: ({width:width,height:height,dpr:dpr,padding:pad,heroY:hero.y+content.y,heroHeight:hero.height,tempY:memories.y+content.y,tempHeight:memories.height,chartHeight:spark.visible?spark.height:0,chartY:spark.y+content.y})
}
