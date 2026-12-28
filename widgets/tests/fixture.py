"""Use ordinary Loaders in place of the desktop shell in the offscreen tests."""
def make_widget(path):
    ui = (path/"main.qml").read_text()
    ui = "\n".join(l for l in ui.splitlines() if not l.strip().startswith("Plasmoid."))
    ui = ui.replace("root.Plasmoid.containment", "null")
    stub = """Item {
    property Item compactRepresentationItem: null
    property Component fullRepresentation
    property Component compactRepresentation
    property Component preferredRepresentation
    property string toolTipMainText
    property string toolTipSubText
    property bool expanded: true
    property int toolTipTextFormat
    property Item toolTipItem
"""
    (path/"Widget.qml").write_text(ui.replace("PlasmoidItem {",stub))
