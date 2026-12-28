pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import QtTest
import org.kde.plasma.components as PC
import org.kde.plasma.extras as Extras
import "../org.saiko.paneltype/contents/ui" as SaikoT1

Item {
    width: 316; height: 190
    Extras.SearchField { id: search; width: 304; height: 40 }
    SaikoT1.PopupStyle {
        id: style
        tray: null
        launcher: QtObject {
            property var searchField: search
            property var contentArea: QtObject {
                objectName: "favoritesGridView"
                property var view: gridView
            }
        }
    }
    // Kickoff gives a one-line caption a two-line slot to keep tile heights equal.
    GridView {
        id: gridView
        y: 58; width: 300; height: 122
        cellWidth: 118; cellHeight: 112
        model: ["Firefox", "Рабочий\nстол"]
        delegate: T.ItemDelegate {
            required property string modelData
            readonly property var view: GridView.view
            readonly property var dragIconItem: iconItem
            readonly property var titleItem: label
            width: view.cellWidth
            implicitHeight: implicitContentHeight + topPadding + bottomPadding
            topPadding: 8; bottomPadding: 8
            contentItem: ColumnLayout {
                spacing: 4
                Item {
                    id: iconItem
                    implicitWidth: 48; implicitHeight: 48
                    Layout.alignment: Qt.AlignHCenter | Qt.AlignBottom
                }
                PC.Label {
                    id: label
                    Layout.alignment: Qt.AlignHCenter | Qt.AlignTop
                    Layout.fillWidth: true
                    Layout.preferredHeight: lineCount === 1 ? implicitHeight * 2 : implicitHeight
                    text: parent.parent.modelData
                    font.pixelSize: 16
                    maximumLineCount: 2
                    wrapMode: Text.Wrap
                }
            }
        }
    }
    TestCase {
        name: "Kickoff"
        when: windowShown
        function test_search() {
            for (const ink of ["#ededed", "#202020"]) {
                search.color = ink
                search.forceActiveFocus(Qt.TabFocusReason)
                tryCompare(search.background, "opacity", 0)
                compare(style.queryFill.border.width, 0)
                compare(style.queryFill.light, ink === "#202020")
                verify(style.queryFill.opacity > 0 && style.queryFill.opacity < .3)
                keyClick(Qt.Key_F)
                compare(search.text, "f")
                search.clear()
            }
        }
        function test_grid() {
            tryCompare(style.favorites, "count", 2)
            for (let i=0; i<2; ++i) {
                const row = gridView.itemAtIndex(i)
                const label = row.titleItem
                tryCompare(label, "lineCount", i + 1)
                tryCompare(row, "height", gridView.cellHeight)
                const top = row.dragIconItem.mapToItem(row, 0, 0).y
                const bottom = row.height - label.mapToItem(row, 0, label.contentHeight).y
                verify(Math.abs(top - bottom) <= 1, top + " vs " + bottom)
            }
            style.launcher.contentArea.objectName = "favoritesListView"
            tryCompare(style.favorites, "count", 0)
            tryCompare(gridView.itemAtIndex(0), "topPadding", 8)
            style.launcher.contentArea.objectName = "favoritesGridView"
        }
    }
}
