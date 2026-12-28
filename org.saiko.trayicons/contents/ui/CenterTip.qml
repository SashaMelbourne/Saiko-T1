pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.components as PC3

// Keep Plasma's solid in-window frame, input handling and system delay.
// The tray's label adds the inner padding needed by its rounded corners.
PC3.ToolTip {
    id: tip
    y: -implicitHeight - 8
    contentItem: CompactTip { heading: tip.text }
}
