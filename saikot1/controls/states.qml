pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PlasmaComponents
import org.kde.ksvg as KSvg
import org.kde.plasma.extras as PlasmaExtras
import "private" as Priv
Window {
    id: root
    width: 640; height: 220; visible:true
    Rectangle {anchors.fill: parent; color: "#171717"}
    // Exercise the real bindings on a small synthetic Kickoff sidebar.
    PopupStyle { tray: null; launcher: QtObject { property var sideBar: sidebar } }
    Item {
        id: sidebar
        property int preferredSideBarWidth: 340
        property var view: QtObject { property var contentItem: columns }
        KSvg.SvgItem {
            x: 216; y: 108; width: 1; height: 96
            imagePath: "widgets/line"
            elementId: "vertical-line"
        }
        Item {
            id: columns
            x: 8; y: 112
            Repeater {
                model: 8
                Item {
                    required property int index
                    property bool isSeparator: true
                    y: index * 11
                    KSvg.SvgItem {
                        width: 200; height: 1
                        imagePath: "widgets/line"
                        elementId: "horizontal-line"
                    }
                }
            }
            Item {
                property bool isCategoryListItem: true
                property var background: highlight
                x: 220
                PlasmaExtras.Highlight { id:highlight; width: 160; height:36; active:false; hovered:true }
            }
        }
    }
    // Normal, hover, keyboard focus, focus + hover, focus + checked.
    Grid {
      x: 8; y: 8; columns: 5; spacing: 8
      Repeater {
        model: 10
        Item {
          id: box
          required property int index
          width: 116; height: 40
          readonly property int n: index%5
          Priv.RaisedButtonBackground {
            anchors.fill: parent; visible:box.index<5
            pressed: false; checked:box.n===4; hovered:box.n===1||box.n===3; focused:box.n>=2
          }
          Priv.FlatButtonBackground {
            anchors.fill: parent; visible:box.index>=5
            pressed: false; checked:box.n===4; hovered:box.n===1||box.n===3; focused:box.n>=2
          }
        }
      }
    }
    Timer {interval: 450; running:true; onTriggered:root.contentItem.grabToImage(img=>{img.saveToFile("states.png");Qt.quit()})}
}
