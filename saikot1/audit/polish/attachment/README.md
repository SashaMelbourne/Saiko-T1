# Panels at the screen edge

The left half shows the original outline when hovering over Game Mode. On the right, the highlight follows the panel's visible edge. Both views show the panel above a maximized window at 125% scale.

![Right edge on hover, before and after](game.png)

When a window is maximized, Plasma extends the panel background into its margins and removes some rounded corners. The widget area keeps its size. [PanelLight](../../../templates/PanelLight.qml.in) reads the current background's coordinates, dimensions and visible edges. When the panel moves, it recalculates the pointer position in background coordinates.

Both themes ran in separate KWin sessions. The first three rows show the panel before maximizing the window, above the maximized window and after closing it. The lower rows show the weather widget, tray and dock at the screen edge.

![Panels in Dark and Light](comparison.png)

The [transition test](../../../tst_panel_light.qml) compares highlight and background geometry as margins and transparency change. Run it from the project root.

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software /usr/lib/qt6/bin/qmltestrunner -input saikot1/tst_panel_light.qml
```
