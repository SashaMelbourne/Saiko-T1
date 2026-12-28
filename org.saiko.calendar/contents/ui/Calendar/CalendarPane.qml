pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC
import org.kde.kirigami as K
import "Dates.js" as Dates
import "../Language.js" as Lang

FocusScope {
    id: view
    required property var backend
    property var monthView: null
    property var configAction: null
    property var pinConfig: null
    property bool numbered: monthView?.showWeekNumbers ?? false
    property color accent: K.Theme.linkColor
    readonly property color ink: K.Theme.textColor
    // Week labels and selectable dates outside the month share the same
    // contrast budget over the lightest Dark and darkest Light popup.
    readonly property color muted: Qt.alpha(ink, .76)
    readonly property color contrast: ink.hslLightness > .5 ? "#161616" : "#fafafa"
    readonly property color marker: Qt.tint(ink, Qt.alpha(accent, .46))
    readonly property int px: Math.max(14, Math.min(18, Math.round(metrics.height * .82)))
    readonly property real scaleUnit: px / 14
    readonly property int pad: Math.min(20, Math.round(width * .036))
    readonly property bool small: width < 436 * scaleUnit || height < 356 * scaleUnit
    readonly property int bar: Math.max(30, Math.min(Math.round(38 * scaleUnit), Math.round(height / 10)))
    readonly property date today: backend?.today ?? new Date()
    property bool following: true
    property date localDate
    readonly property date selected: monthView?.currentDate ?? (following ? today : localDate)
    onTodayChanged: {
        if (!monthView && following && backend && (today.getFullYear() !== year || today.getMonth() !== month))
            backend.displayedDate = today
    }
    readonly property int year: backend?.year ?? selected.getFullYear()
    readonly property int month: (backend?.month ?? 1) - 1
    readonly property int first: (backend?.firstDayOfWeek ?? 1) % 7
    property int page: 0 // days, months, years
    property int cursorYear: year
    readonly property int firstYear: Math.floor((cursorYear - 1) / 12) * 12 + 1
    readonly property string heading: page === 2 ? firstYear + " – " + Math.min(9999,firstYear+11)
        : page === 1 ? String(cursorYear) : Dates.title(Lang.locale.standaloneMonthName(month, Locale.LongFormat))
    implicitWidth: Math.round(468 * scaleUnit)
    implicitHeight: Math.round(416 * scaleUnit)
    FontMetrics { id: metrics; font: K.Theme.defaultFont }

    function choose(value: date, auxiliary: string): void {
        if (!backend || value.getFullYear() < 1 || value.getFullYear() > 9999) return
        if (value.getMonth() !== month || value.getFullYear() !== year)
            backend.displayedDate = value
        if (monthView) {
            monthView.currentDate = value
            monthView.currentDateAuxilliaryText = auxiliary
        } else {
            localDate = value
            following = Dates.same(value, today)
        }
        page = 0
        body.forceActiveFocus(Qt.OtherFocusReason)
    }
    function reset(): void {
        choose(today, monthView?.todayAuxilliaryText || "")
    }
    function browse(amount: int): void {
        if (page) {
            cursorYear = Math.max(1, Math.min(9999, cursorYear + (page === 2 ? 12 : 1) * amount))
        } else {
            choose(Dates.inMonth(selected.getDate(), year, month + amount), "")
        }
    }
    function overview(): void {
        if (!page) cursorYear = year
        page = (page + 1) % 3
        body.forceActiveFocus(Qt.OtherFocusReason)
    }
    function pick(index: int): void {
        if (page === 2) {
            cursorYear = firstYear + index
            page = 1
        } else {
            choose(Dates.inMonth(selected.getDate(), cursorYear, index), "")
        }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Home) reset()
        else if (event.key === Qt.Key_PageUp) browse(-1)
        else if (event.key === Qt.Key_PageDown) browse(1)
        else if (page && event.key === Qt.Key_Escape) page--
        else { event.accepted = false; return }
        event.accepted = true
    }
    WheelHandler {
        property int delta: 0
        onWheel: event => {
            delta += event.angleDelta.y
            if (Math.abs(delta) >= 120) {
                view.browse(delta > 0 ? -1 : 1)
                delta = 0
            }
        }
    }

    component Label: Text {
        color: view.ink
        font.family: K.Theme.defaultFont.family
        font.pixelSize: view.px
        font.features: ({ "tnum": 1 })
        textFormat: Text.PlainText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    component Glyph: Image {
        required property string glyph
        width: Math.round(view.px * 1.28)
        height: width
        sourceSize: Qt.size(80, 80)
        source: Qt.resolvedUrl("icons/" + (view.ink.hslLightness > .5 ? "Dark/" : "Light/") + glyph + "-symbolic.svg")
        fillMode: Image.PreserveAspectFit
    }
    component Action: QQC.AbstractButton {
        id: action
        property string glyph: ""
        property bool picked: false
        width: view.bar
        height: view.bar
        padding: 0
        hoverEnabled: true
        Accessible.name: text
        background: Rectangle {
            radius: Math.min(11, height/2)
            color: action.down ? Qt.alpha(view.ink,.06) : action.picked ? Qt.alpha(view.ink,.05)
                : action.hovered ? Qt.alpha(view.ink,.035) : "transparent"
            border.width: action.visualFocus ? 1 : 0
            border.color: view.muted
            Behavior on color { ColorAnimation { duration: Math.min(K.Units.shortDuration, 100) } }
        }
        contentItem: Item {
            Glyph {
                anchors.centerIn: parent
                visible: !!action.glyph
                glyph: action.glyph || "arrow-down"
                opacity: action.picked || action.hovered ? 1 : .86
            }
            Label {
                anchors.centerIn: parent
                visible: !action.glyph
                text: action.text
                font.weight: Font.Medium
            }
        }
        QQC.ToolTip.text: text
        QQC.ToolTip.visible: !!glyph && hovered
        QQC.ToolTip.delay: 600
    }
    Item {
        id: headerRow
        anchors { top: parent.top; left: parent.left; right: parent.right; topMargin: view.pad * .7; margins: view.pad }
        height: view.bar
        Action {
            anchors { left: parent.left; right: controls.left; rightMargin: 3 }
            text: view.page === 0 ? Lang.pick("Выбрать месяц", "Choose month") : view.page === 1 ? Lang.pick("Выбрать год", "Choose year") : Lang.pick("К датам", "Back to dates")
            onClicked: view.overview()
            contentItem: Item {
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    x: 8
                    spacing: view.small ? 5 : 8
                    Label {
                        id: title
                        anchors.verticalCenter: parent.verticalCenter
                        text: view.heading
                        font.weight: Font.DemiBold
                        font.pixelSize: view.px + (view.small ? 3 : 6)
                        minimumPixelSize: 12
                        fontSizeMode: Text.HorizontalFit
                        width: Math.max(1, Math.min(implicitWidth, parent.parent.width - 16
                            - (yearLabel.visible ? yearLabel.width+parent.spacing : 0) - arrow.width - parent.spacing))
                    }
                    Label {
                        id: yearLabel
                        anchors.verticalCenter: parent.verticalCenter
                        color: view.muted
                        text: String(view.year)
                        visible: !view.page
                        font.pixelSize: title.font.pixelSize
                    }
                    Glyph {
                        id: arrow
                        anchors.verticalCenter: parent.verticalCenter
                        glyph: "arrow-down"
                        opacity: .7
                        width: view.px
                        rotation: view.page ? 180 : 0
                        Behavior on rotation { NumberAnimation { duration: Math.min(140,K.Units.shortDuration); easing.type: Easing.OutCubic } }
                    }
                }
            }
        }
        Row {
            id: controls
            anchors.right: parent.right
            spacing: 2
            Action {
                text: view.page === 2 ? Lang.pick("Предыдущие годы", "Previous years") : view.page ? Lang.pick("Предыдущий год", "Previous year") : Lang.pick("Предыдущий месяц", "Previous month")
                glyph: "arrow-left"
                onClicked: view.browse(-1)
            }
            Action {
                width: todayWidth.advanceWidth + (view.small ? 12 : 22)
                text: Lang.pick("Сегодня", "Today")
                TextMetrics { id: todayWidth; font.family: K.Theme.defaultFont.family; font.weight: Font.Medium; font.pixelSize: view.px; text: Lang.pick("Сегодня", "Today") }
                onClicked: view.reset()
            }
            Action {
                text: view.page === 2 ? Lang.pick("Следующие годы", "Next years") : view.page ? Lang.pick("Следующий год", "Next year") : Lang.pick("Следующий месяц", "Next month")
                glyph: "arrow-right"
                onClicked: view.browse(1)
            }
        }
    }
    Item {
        id: body
        anchors { left: headerRow.left; right: headerRow.right; top: headerRow.bottom; bottom: footer.top; topMargin: view.small ? 4 : 10; bottomMargin: view.small ? 4 : 10 }
        focus: true
        activeFocusOnTab: true
        Accessible.role: Accessible.Table
        Accessible.name: view.heading + " " + view.year
        readonly property real gutter: view.numbered ? width / 10 : 0
        readonly property real col: (width - gutter) / 7
        readonly property int cap: Math.min(view.bar, Math.round(height / 8))
        readonly property real row: (height - cap) / 6
        property int keyboardIndex: 0
        Keys.onPressed: event => {
            const key = event.key
            const stride = view.page ? 3 : 7
            const step = key === Qt.Key_Left ? -1 : key === Qt.Key_Right ? 1 :
                key === Qt.Key_Up ? -stride : key === Qt.Key_Down ? stride : 0
            if (step) {
                if (view.page) {
                    view.keyboardMode = true
                    const next = keyboardIndex + step
                    if (next < 0 || next >= 12) view.browse(next < 0 ? -1 : 1)
                    keyboardIndex = (next + 12) % 12
                } else {
                    const d = view.selected
                    view.choose(Dates.date(d.getFullYear(), d.getMonth(), d.getDate()+step), "")
                }
            } else if (view.page && [Qt.Key_Enter,Qt.Key_Return,Qt.Key_Space].includes(key)) {
                view.pick(keyboardIndex)
            } else {
                event.accepted = false
                return
            }
            event.accepted = true
        }
        Item {
            anchors.fill: parent
            visible: !view.page
            Repeater {
                model: 7
                delegate: Label {
                    required property int index
                    x: body.gutter + body.col * index
                    width: body.col
                    height: body.cap
                    horizontalAlignment: Text.AlignHCenter
                    text: Dates.title(Lang.locale.dayName((view.first+index)%7, Locale.ShortFormat))
                    font.pixelSize: view.px - 1
                    font.weight: Font.Medium
                    color: view.muted
                }
            }
            Repeater {
                model: view.numbered ? view.backend?.weeksModel ?? [] : []
                delegate: Label {
                    required property int index
                    required property var modelData
                    y: body.cap + body.row * index
                    width: body.gutter
                    height: body.row
                    horizontalAlignment: Text.AlignHCenter
                    text: String(modelData)
                    font.pixelSize: view.px - 2
                    color: view.muted
                }
            }
            Repeater {
                id: days
                model: view.backend?.daysModel ?? null
                delegate: QQC.AbstractButton {
                    id: cell
                    required property int index
                    required property var model
                    readonly property date day: Dates.date(model.yearNumber, model.monthNumber-1, model.dayNumber)
                    readonly property bool current: Dates.same(day, view.today)
                    readonly property bool picked: Dates.same(day, view.selected)
                    readonly property bool filled: current && picked
                    readonly property string secondary: model.subDayLabel || model.alternateDayNumber?.toString() || ""
                    readonly property int events: model.eventCount || 0
                    readonly property bool auxiliary: !!secondary && height > view.px * 2.45
                    x: body.gutter + body.col * (index % 7)
                    y: body.cap + body.row * Math.floor(index / 7)
                    width: body.col
                    height: body.row
                    padding: 0
                    hoverEnabled: true
                    focusPolicy: Qt.NoFocus
                    objectName: "date-" + model.yearNumber + "-" + model.monthNumber + "-" + model.dayNumber
                    text: day.toLocaleDateString(Lang.locale, Locale.LongFormat)
                    Accessible.name: text
                    Accessible.description: (model.subLabel || "") + (events ? Lang.pick(" Событий ", " Events ") + events : "")
                    Accessible.selected: picked
                    onClicked: view.choose(day, model.subLabel || "")
                    QQC.ToolTip.text: model.subLabel || ""
                    QQC.ToolTip.visible: hovered && !!model.subLabel
                    QQC.ToolTip.delay: 520
                    background: Item {
                        Rectangle {
                            anchors.centerIn: parent
                            width: Math.min(parent.width-3, parent.height-3, view.px*2.85)
                            height: width
                            radius: width/2
                            color: cell.filled ? view.marker : cell.down || cell.picked ? Qt.alpha(view.ink,.06)
                                : cell.hovered ? Qt.alpha(view.ink,.04) : "transparent"
                            border.width: cell.current && !cell.picked ? 1.5 : 0
                            border.color: view.marker
                            Behavior on color { enabled: !cell.current; ColorAnimation { duration: Math.min(K.Units.shortDuration,95) } }
                        }
                    }
                    contentItem: Item {
                        Label {
                            id: numeral
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: cell.auxiliary ? -view.px*.43 : -1
                            text: String(cell.model.dayNumber)
                            font.pixelSize: view.px + (view.small ? 1 : 3)
                            font.weight: cell.current || cell.picked ? Font.DemiBold : Font.Normal
                            color: cell.filled ? view.contrast : cell.model.isCurrent || cell.hovered || cell.picked || cell.current
                                ? view.ink : view.muted
                        }
                        Label {
                            visible: cell.auxiliary
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: parent.height / 2 + 2
                            width: parent.width - 6
                            text: cell.secondary
                            horizontalAlignment: Text.AlignHCenter
                            font.pixelSize: view.px - 4
                            color: cell.filled ? view.contrast : view.muted
                        }
                        Row {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: cell.auxiliary ? 1 : parent.height/2 + Math.min(parent.height*.28, view.px*.78)
                            spacing: 2
                            Repeater {
                                model: Math.min(3,cell.events)
                                delegate: Rectangle {
                                    width: 4; height: width; radius: width/2
                                    antialiasing: true
                                    color: cell.filled ? view.contrast : view.marker
                                }
                            }
                        }
                    }
                }
            }
        }
        Repeater {
            model: view.page ? 12 : 0
            delegate: Action {
                id: option
                required property int index
                x: index % 3 * body.width/3 + 3
                y: Math.floor(index/3) * body.height/4 + 3
                width: body.width/3 - 6
                height: body.height/4 - 6
                focusPolicy: Qt.NoFocus
                visible: view.page !== 2 || view.firstYear + index <= 9999
                picked: view.page === 1 ? view.year === view.cursorYear && view.month === index : view.year === view.firstYear+index
                text: view.page === 1 ? Dates.title(Lang.locale.standaloneMonthName(index,Locale.LongFormat)) : String(view.firstYear + index)
                onClicked: view.pick(index)
                Rectangle {
                    anchors.fill: parent
                    radius: 11
                    color: "transparent"
                    border.color: view.muted
                    visible: body.activeFocus && body.keyboardIndex === option.index && view.keyboardMode
                }
            }
        }
    }
    property bool keyboardMode: false
    onPageChanged: {
        body.keyboardIndex = page === 2 ? cursorYear - firstYear : month
        keyboardMode = false
    }
    Item {
        id: footer
        anchors { left: headerRow.left; right: headerRow.right; bottom: parent.bottom; bottomMargin: view.pad * .7 }
        height: view.bar
        Row {
            id: actions
            anchors.right: parent.right
            spacing: 2
            Action {
                visible: !!view.configAction?.enabled
                text: Lang.pick("Настроить календарь", "Configure calendar")
                glyph: "configure"
                onClicked: view.configAction.trigger()
            }
            Action {
                visible: !!view.pinConfig
                text: picked ? Lang.pick("Открепить", "Unpin") : Lang.pick("Закрепить", "Pin")
                glyph: "window-pin"
                picked: view.pinConfig?.pin ?? false
                onClicked: view.pinConfig.pin = !picked
            }
        }
        Label {
            id: weekLabel
            anchors { right: actions.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            font.pixelSize: view.px - (view.small ? 1 : 0)
            color: view.muted
            text: Lang.russian ? Dates.week(view.selected) + "-я неделя" : "Week " + Dates.week(view.selected)
        }
        Label {
            anchors { left: parent.left; leftMargin: 8; right: weekLabel.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
            font.weight: Font.Medium
            text: Dates.title(view.selected.toLocaleDateString(Lang.locale,
                view.small ? Lang.pick("ddd, d MMMM", "ddd, MMM d") : Lang.pick("dddd, d MMMM", "dddd, MMMM d")))
        }
    }
}
