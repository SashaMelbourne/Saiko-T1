// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "../SaikoLeft/ui" as Panel
import "../ActionIcon.js" as ActionIcon
import QtQuick.Controls.Basic as C
import org.kde.kirigami as K
import org.kde.kitemmodels as Models
import org.kde.plasma.private.kicker as Kicker
import org.kde.kworkspace as Workspace
import "SaikoType.js" as T1

FocusScope {
    id: view
    required property var launcher
    required property var prefs
    property bool study: false
    required property bool contrast
    required property string fontMode
    required property var anchorButton
    signal dismiss()
    signal useNative()
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    function tr2(ru,en) { return russian ? ru : en }
    readonly property string family: T1.interfaceFamily(fontMode)
    readonly property bool mono: family === T1.monoFamily
    readonly property bool light: prefs?.theme === "light" && prefs?.leftBrightText !== true
    readonly property color ink: T1.panelInk(prefs ?? {})
    readonly property int feedback: (prefs?.motion ?? 100) > 0 ? K.Units.shortDuration : 0
    readonly property var rootModel: launcher?.rootModel ?? null
    readonly property var favorites: rootModel?.favoritesModel ?? null
    readonly property int all: rootModel?.showFavoritesPlaceholder === false ? 0 : 1
    property int category: 1
    property int serial: 0
    readonly property bool filtering: query.text.trim().length > 0
    readonly property int current: filtering ? all : category
    readonly property bool pinned: current === 0 && all === 1
    readonly property var entries: {
        const epoch = serial
        if (!rootModel || rootModel.count <= current || current < 0) return null
        return pinned ? favorites : rootModel.modelForRow(current)
    }
    readonly property int rail: mono ? 190 : 170
    // Width follows the actual visible rail. Cap against the screen that owns
    // the anchor, even when the transient window currently has no screen.
    readonly property int tile: mono ? 124 : 118
    readonly property int pitch: room >= 396 ? 108 : room >= 360 ? 96 :
                                room >= 330 ? 86 : room >= 280 ? 104 : 90
    readonly property bool shortScreen: pitch <= 96
    readonly property bool dense: pitch < 96
    readonly property real railBody: anchorButton?.width || 174
    readonly property real hostWidth: anchorButton?.Screen.width || 1024
    readonly property real lead: Math.max(10, (anchorButton?.x || 16) - 6)
    readonly property int wanted: railBody <= 156 ? 3 : railBody >= 244 ? 5 : 4
    readonly property int columns: Math.max(1,Math.min(wanted,Math.floor((hostWidth-lead-rail-48)/tile)))
    // The tray and readings belong to Shell. Fit without changing their masks.
    readonly property var host: anchorButton?.parent ?? null
    readonly property int room: Math.floor((host?.playerBottom || host?.bottomY || host?.height || 900)
                                                  - (anchorButton?.y || 0) + 4)
    readonly property int rowCount: Math.max(2, Math.min(4,Math.floor((room-72)/pitch)))
    readonly property int catStep: rowCount >= 4 ? 36 : rowCount === 3 ? Math.floor((pitch*3+2)/10) : (dense ? 30 : 26)
    readonly property int barHeight: 40
    readonly property int rowTop: barHeight + 10
    readonly property real iconCenter: anchorButton ? anchorButton.inset + 6 : 28
    readonly property real nativeX: iconCenter - 10
    implicitWidth: rail + 14 + tile*columns
    implicitHeight: Math.ceil(results.y + pitch * rowCount + 2)
    focus: true

    Workspace.SessionManagement { id: session }
    Kicker.SimpleFavoritesModel { id: settingsApp; favorites: ["systemsettings.desktop"] }
    Models.KSortFilterProxyModel {
        id: proxy
        sourceModel: view.pinned ? null : view.entries
        // Preserve the user's order for pinned items. A search always uses
        // the complete catalogue, including while a category is selected.
        sortRoleName: "compactName"
        sortCaseSensitivity: Qt.CaseInsensitive
        isSortLocaleAware: true
        sortOrder: Qt.AscendingOrder
        sortColumn: 0
        filterRoleName: "compactName"
        filterCaseSensitivity: Qt.CaseInsensitive
        filterString: query.text.trim()
    }
    Connections {
        target: view.rootModel
        ignoreUnknownSignals: true
        function onRefreshed() { view.serial++; view.select(view.all,false) }
    }
    function initial() {
        results.currentIndex = 0
        results.positionViewAtBeginning()
        results.keyMode = false
    }
    function reset() {
        category = all
        query.ring = false
        query.clear()
        if (cats) cats.contentY = 0
        initial()
    }
    function start() {
        if (!Window.window?.visible) return
        query.forceActiveFocus(Qt.MouseFocusReason)
        query.ring = false
        if (view.study) console.log("CAT session",session.state,power.enabled)
        if (view.study) console.log("CAT layout",railBody,hostWidth,columns,rowCount,room)
        if (view.study) console.log("CAT start",rootModel?.count,entries?.count,results.count,family,feedback,view.width,view.height)
        if (!rootModel?.showAllApps || !entries) useNative()
        else if (study) Qt.callLater(auditOrder)
    }
    function auditOrder() {
        if (!study || !results.count) return
        const names = []
        for (let i=0; i<results.count; ++i) {
            if (pinned) names.push((results.itemAtIndex(i) as C.AbstractButton)?.text ?? entries.data(entries.index(i,0),Qt.DisplayRole))
            else names.push(proxy.data(proxy.index(i,0),proxy.sortRole))
        }
        console.log("CAT sorted", current, JSON.stringify(names))
    }
    function select(row,keyboard) {
        category = row
        query.clear()
        initial()
        if(!keyboard) { query.forceActiveFocus(Qt.MouseFocusReason); query.ring=false }
        if (view.study) { console.log("CAT select",row,entries?.count); Qt.callLater(auditOrder) }
    }
    function sourceIndex(idx) { return pinned ? entries.index(idx,0) : proxy.mapToSource(proxy.index(idx,0)) }
    function run(idx) {
        if(!entries || idx<0 || idx>=results.count) return
        const src = sourceIndex(idx)
        const item = results.itemAtIndex(idx)
        if (!src.valid || !item?.enabled || src.row<0 || src.row>=entries.count) return
        if (view.study) console.log("CAT launch",idx,src.row,pinned ? entries.data(src,Qt.DisplayRole) : proxy.data(proxy.index(idx,0),proxy.sortRole))
        const success = entries.trigger(src.row,"",null)
        if (view.study) console.log("CAT triggered",success)
        if (success) dismiss()
    }
    function back() {
        if (query.text) { query.clear(); query.forceActiveFocus(Qt.ShortcutFocusReason) }
        else dismiss()
    }
    function resultFocus(i) {
        if (!results.count) return
        results.currentIndex = Math.max(0,Math.min(results.count-1,i))
        results.forceActiveFocus(Qt.TabFocusReason)
        results.keyMode = true
        results.positionViewAtIndex(results.currentIndex, GridView.Contain)
    }
    function jump(row,dir) {
        for(let i=1;i<=repeater.count;i++){
            const item=repeater.itemAt((row+i*dir+repeater.count)%repeater.count)
            if(item?.visible && item.enabled){
                item.forceActiveFocus(Qt.TabFocusReason)
                cats.contentY=Math.max(0,Math.min(Math.max(0,cats.contentHeight-cats.height),item.y - 20))
                return
            }
        }
    }
    Keys.onPressed: event=>{
        if (query.activeFocus && query.inputMethodComposing) return
        if(event.key === Qt.Key_Escape) back()
        else if(event.key === Qt.Key_Menu || event.key === Qt.Key_F10) useNative()
        else if(event.modifiers & Qt.ControlModifier && event.key === Qt.Key_F) {
            query.forceActiveFocus(Qt.ShortcutFocusReason); query.selectAll()
        } else if(!query.activeFocus && event.text.trim() && !(event.modifiers & (Qt.ControlModifier|Qt.AltModifier|Qt.MetaModifier))) {
            query.forceActiveFocus(Qt.ShortcutFocusReason)
            query.insert(query.cursorPosition,event.text)
        } else return
        event.accepted = true
    }
    component Symbol: K.Icon {
        width: 18; height: width
        isMask: true
        color: view.ink
        animated: false
        roundToIconSize: false
    }
    component Surface: SaikoButtonSurface {
        light: view.light
        radius: 10
        solid: view.contrast
        shortDuration: view.feedback
    }
    component Command: C.AbstractButton {
        id: cmd
        property string glyph
        property bool logo: false
        width: 36; height: 36
        y: -3
        padding: 0
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: text
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Surface {
            control: cmd
            opacity: !cmd.logo || cmd.hovered || cmd.down || cmd.visualFocus ? 1 : 0
        }
        contentItem: Item {
            Symbol { anchors.centerIn: parent; opacity: cmd.enabled ? 1 : .56; visible: !cmd.logo; source: cmd.glyph }
            Panel.SaikoMark {
                visible: cmd.logo
                anchors.centerIn: parent
                ink: view.anchorButton?.markInk ?? view.palette.link
            }
        }
        C.ToolTip.visible: hovered && !!text && !down
        C.ToolTip.delay: 750
        C.ToolTip.text: text
    }
    Command {
        id: mark
        x: Math.round(view.nativeX-width/2)
        text: view.tr2("Свернуть меню · Удерживайте для Kickoff (F10)","Close menu · Hold for Kickoff (F10)")
        logo: true
        onPressAndHold: view.useNative()
        onClicked: view.dismiss()
    }
    Item {
        id: search
        x: mark.x + mark.width + 10
        y: -3
        height: 36
        width: settings.x - x - 10
        C.AbstractButton {
            id: inputBase
            anchors.fill: parent
            focusPolicy: Qt.NoFocus
            hoverEnabled: true
            onClicked: query.forceActiveFocus(Qt.MouseFocusReason)
            background: Surface {
                control: inputBase
                focusVisible: query.activeFocus && query.ring
            }
        }
        Symbol { x: 11; anchors.verticalCenter: parent.verticalCenter; source: "search"; width: 17 }
        TextInput {
            id: query
            property bool ring: false
            x: 38; width: search.width - x - (clear.visible ? 36 : 8)
            height: parent.height
            font.family: view.family; font.pixelSize: T1.result.size
            verticalAlignment: TextInput.AlignVCenter
            color: view.ink; selectByMouse: true
            activeFocusOnTab: true
            Accessible.name: view.tr2("Поиск приложений","Search applications")
            clip: true
            onActiveFocusChanged: if (!activeFocus) ring = true
            TapHandler { onTapped: query.ring = false }
            onTextChanged: {
                if (view.filtering) view.category = view.all
                Qt.callLater(view.initial)
            }
            Keys.onPressed: ev=>{
                if (query.inputMethodComposing) return
                if (ev.isAutoRepeat && (ev.key === Qt.Key_Return || ev.key === Qt.Key_Enter)) { ev.accepted=true; return }
                if (ev.key === Qt.Key_Down) view.resultFocus(0)
                else if (ev.key === Qt.Key_Return || ev.key === Qt.Key_Enter) {
                    if (view.filtering) view.run(0)
                    else view.resultFocus(0)
                }
                else if (ev.key === Qt.Key_Escape) view.back()
                else if (ev.key === Qt.Key_Up || (ev.key === Qt.Key_Left && !text)) view.jump(view.category-1,1)
                else return
                ev.accepted=true
            }
            SaikoText {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                text: view.tr2("Поиск приложений","Search applications")
                visible: !query.text && !query.preeditText
                textRole: T1.result
                font.family: view.family
                color: view.ink
                opacity: .76
            }
        }
        Command {
            id: clear
            x: parent.width - 32; y: 4; width: 28; height:28
            glyph:"edit-clear"
            visible: query.text.length>0
            text: view.tr2("Очистить","Clear")
            onClicked: {query.clear();query.forceActiveFocus(Qt.MouseFocusReason)}
        }
    }
    Command {
        id: settings
        x: power.x-44; glyph: "configure"
        text: view.tr2("Параметры системы","System settings")
        enabled: settingsApp.count>0
        onClicked: if(settingsApp.trigger(0,"",null))view.dismiss()
    }
    Command {
        id: power
        x: view.width-36; glyph: "system-shutdown-symbolic"
        enabled: session.state === Workspace.SessionManagement.Ready &&
            (session.canShutdown || session.canReboot || session.canLogout)
        text: enabled ? view.tr2("Питание и сеанс","Power and session")
                      : view.tr2("Действия сеанса недоступны","Session actions unavailable")
        onEnabledChanged: if (view.study) console.log("CAT power enabled", enabled)
        onClicked: {if (view.study) console.log("CAT prompt");view.dismiss();session.requestLogoutPrompt()}
    }
    Flickable {
        id: cats
        x: 0; y: view.rowTop
        width: view.rail
        height: view.pitch*view.rowCount
        contentHeight: sections.implicitHeight
        contentWidth: width
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        C.ScrollBar.vertical: C.ScrollBar {
            id: categoryScroll
            width: 5
            visible: size < 1
            contentItem: Rectangle {
                radius: 2
                color: view.ink
                opacity: categoryScroll.pressed || categoryScroll.hovered ? .72 : .48
            }
        }
        Flow {
            id: sections
            width: cats.width
            spacing: 2
            Repeater {
                id: repeater
                model: view.rootModel
                delegate: C.AbstractButton {
                    id: category
                    required property int index
                    required property var model
                    property bool sep: !!model.isSeparator || !model.display
                    width: cats.width
                    height: view.catStep - 2
                    visible: !sep
                    padding: 0
                    text: index === view.all ? view.tr2("Все приложения","All applications") : model.display ?? ""
                    checked: index===view.current
                    onVisualFocusChanged: if (visualFocus) {
                        if (y < cats.contentY) cats.contentY = y
                        else if (y+height > cats.contentY+cats.height) cats.contentY = y+height-cats.height
                    }
                    enabled: !model.disabled && !sep
                    hoverEnabled: true
                    focusPolicy: Qt.StrongFocus
                    Accessible.name: text
                    HoverHandler {cursorShape: Qt.PointingHandCursor}
                    onClicked: view.select(index,visualFocus)
                    Keys.onPressed: ev=>{
                        if(ev.key===Qt.Key_Up) view.jump(index,-1)
                        else if(ev.key===Qt.Key_Down) view.jump(index,1)
                        else if(ev.key===Qt.Key_Right) view.resultFocus(0)
                        else if(ev.key===Qt.Key_Enter || ev.key===Qt.Key_Return){view.select(index,true);view.resultFocus(0)}
                        else return
                        ev.accepted=true
                    }
                    background: Surface {
                        control: category
                        role: "tertiary"
                        radius: 9
                        opacity: view.contrast || category.checked || category.hovered || category.visualFocus ? 1 : 0
                    }
                    contentItem: Item {
                        opacity: category.enabled ? 1 : .56
                        Symbol {
                            x: 10; anchors.verticalCenter: parent.verticalCenter
                            source: category.index===view.all ? "view-list-icons" : category.model.decoration
                        }
                        SaikoText {
                            id: label
                            anchors.verticalCenter: parent.verticalCenter
                            x: 38
                            width: parent.width-x-4
                            font.family: view.family
                            textRole: category.checked ? T1.action : T1.navigation
                            color: view.ink
                            text: category.text
                        }
                    }
                    Component.onCompleted: if(view.study) console.log("CAT category",index,text,sep,model.decoration)
                }
            }
        }
    }
    GridView {
        id: results
        x: view.rail+14
        y: cats.y
        width: view.width-x
        height: view.pitch*view.rowCount
        cellWidth: Math.floor(width/view.columns)
        cellHeight: view.pitch
        snapMode: GridView.SnapToRow
        highlightMoveDuration: view.feedback
        // The proxy may re-sort after a model reset even at column -1.
        // Favorites have their own user-defined ordering and stable row IDs.
        model: view.pinned ? view.favorites : proxy
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        property bool keyMode: false
        keyNavigationEnabled: true
        activeFocusOnTab: true
        onActiveFocusChanged: keyMode=activeFocus
        onCountChanged: if(!count) keyMode=false
        onCurrentIndexChanged: if(view.study && keyMode) console.log("CAT key",currentIndex)
        onMovementEnded: if(view.study) console.log("CAT scroll",contentY)
        onWidthChanged: if (activeFocus && currentIndex>=0) Qt.callLater(()=>view.resultFocus(results.currentIndex))
        Keys.onPressed: ev=>{
            if(ev.key===Qt.Key_Left && currentIndex%view.columns===0)view.jump(view.current-1,1)
            else if(ev.key===Qt.Key_Home) view.resultFocus(0)
            else if(ev.key===Qt.Key_End) view.resultFocus(count-1)
            else if(ev.key===Qt.Key_PageDown) view.resultFocus(currentIndex + view.rowCount * view.columns)
            else if(ev.key===Qt.Key_PageUp) view.resultFocus(currentIndex - view.rowCount * view.columns)
            else if(ev.key===Qt.Key_Up && currentIndex<view.columns)query.forceActiveFocus(Qt.TabFocusReason)
            else if([Qt.Key_Return,Qt.Key_Enter,Qt.Key_Space].includes(ev.key)) {
                if (!ev.isAutoRepeat) view.run(currentIndex)
            }
            else return
            ev.accepted=true
        }
        C.ScrollBar.vertical: C.ScrollBar {
            id: scrolling
            width: 5; policy: C.ScrollBar.AsNeeded; visible: size < 1
            contentItem: Rectangle { radius: 2; color: view.ink; opacity: scrolling.pressed ? .58 : .25 }
        }
        delegate: C.AbstractButton {
            id: cell
            required property int index
            required property var model
            readonly property bool onKey: activeFocus && results.keyMode
            width: results.cellWidth-4
            height: results.cellHeight-3
            enabled: !model.disabled && !model.isSeparator
            focusPolicy: Qt.NoFocus
            hoverEnabled: true
            padding: 0
            text: model.compactName || model.display || ""
            Accessible.name: text
            Accessible.description: model.description ?? ""
            HoverHandler {cursorShape: Qt.PointingHandCursor}
            background: Surface {
                control: cell
                role: "tertiary"
                focusVisible: cell.onKey
                opacity: view.contrast || cell.onKey || cell.hovered || cell.down ? 1 : 0
            }
            contentItem: Item {
                opacity: cell.enabled ? 1 : .56
                K.Icon {
                    id: icon
                    x: Math.round((parent.width-width)/2)
                    y: view.dense ? 3 : view.shortScreen ? 5 : 7
                    width: view.dense ? 28 : view.shortScreen ? 32 : 38
                    height: width
                    source: ActionIcon.source(cell.model)
                    animated: false
                    roundToIconSize: false
                    K.Theme.inherit:false
                    K.Theme.textColor: view.ink
                    color: view.ink
                }
                SaikoText {
                    id: name
                    x: 6
                    y: view.dense ? 31 : view.shortScreen ? 38 : 47
                    width: parent.width-x-6
                    height: view.dense ? 48 : 52
                    textRole: view.dense ? T1.caption : T1.navigation
                    font.family: view.family
                    color: view.ink
                    text: cell.text
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignTop
                    maximumLineCount: 3
                    wrapMode: Text.WordWrap
                }
            }
            C.ToolTip.visible: hovered && name.truncated
            C.ToolTip.delay: 550
            C.ToolTip.text: text
            onClicked: view.run(index)
        }
    }
    Column {
        visible: !results.count
        anchors.centerIn: results
        width: results.width-24
        spacing: 12
        Symbol { visible: !view.contrast; width: 32; source: "search"; anchors.horizontalCenter: parent.horizontalCenter }
        SaikoText {
            id: emptyHint
            visible: !view.contrast
            width: parent.width; color: view.ink
            textRole: T1.title; font.family: view.family
            horizontalAlignment: Text.AlignHCenter
            text: view.filtering ? view.tr2("Приложения не найдены","No matching applications") : view.tr2("Здесь пока нет приложений","No applications here yet")
        }
        C.AbstractButton {
            id: restore
            width: Math.min(view.contrast ? 310 : 196,parent.width); height: view.contrast ? 62 : 36
            Accessible.description: emptyHint.text
            anchors.horizontalCenter: parent.horizontalCenter
            text: view.filtering ? view.tr2("Очистить поиск","Clear search") : view.tr2("Все приложения","All applications")
            focusPolicy: Qt.StrongFocus
            hoverEnabled: true
            background: Surface { id: resetSurface; control: restore; role: view.contrast ? "secondary" : "primary" }
            contentItem: SaikoText {
                font.family: view.family; textRole:T1.action
                color: resetSurface.foreground
                maximumLineCount: 2
                text: view.contrast ? emptyHint.text + "\n" + restore.text : restore.text
                horizontalAlignment: Text.AlignHCenter
            }
            onClicked: view.select(view.all,false)
        }
    }
}
