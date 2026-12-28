"""Apply a version-specific visual-only delta to a private upstream source tree."""
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
GLASS = HERE.parent/"surfaces/glass/contents/ui"
SDDM = HERE.parent/"sddm/theme"


def once(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f"Unexpected Plasma Login source at {old!r}")
    return source.replace(old, new)


def prepare(src):
    ui = src/"src/frontend/greeter/qml"
    cmake = ui.parent/"CMakeLists.txt"
    source = (ui/"Main.qml").read_text()
    # Leave the upstream Login, user selection, event handling and OSK intact.
    start = source.index("        DropShadow {")
    end = source.index("        QQC2.StackView {", start)
    source = source[:start]+"""        LoginSurface {
            id: scene
            anchors.fill: parent
            active: loginScreenRoot.uiVisible
            clockEnabled: PlasmaLogin.Settings.showClock
            users: mainStack.currentItem?.userList ?? null
            controls: footer
        }

"""+source[end:]
    source = once(source, "height: root.height + Kirigami.Units.gridUnit * 3",
        """// RejectPasswordAnimation owns the stack's transform, even at rest.
            readonly property real restY: Math.round(Math.min(290, Math.max(0, (root.height - 620) * .74)))
            y: restY + scene.departure.formY
            // On narrow displays the last action row and the keyboard
            // controls share columns. Reserve the actual footer height.
            height: root.height - restY - (root.width < 760
                ? footer.implicitHeight + 2 * footer.anchors.margins : 0)""")
    source = once(source, "id: userListComponent", "id: userListComponent\n                saikot1: scene")
    source = once(source, "showUsernamePrompt: true", "showUsernamePrompt: true\n                saikot1: scene")
    # Breeze's visual placeholder also reads the name role into a QString.
    source = once(source, 'realName: ""', 'realName: ""\n                        name: ""')
    source = once(source, "zoomFactor: 1.5", "zoomFactor: 1.04")
    source = source.replace("duration: Kirigami.Units.veryLongDuration", "duration: scene.fade")
    source = source.replace("duration: Kirigami.Units.longDuration", "duration: scene.fade")
    if source.count("BreezeComponents.ActionButton {") != 10:
        raise ValueError("Unexpected action list in Plasma Login")
    source = source.replace("BreezeComponents.ActionButton {", """LoginAction {
                        surface: scene""")
    lower = """opacity: loginScreenRoot.uiVisible ? scene.departure.formAlpha : 0
            Behavior on opacity {
                enabled: !scene.departure.leaving
                NumberAnimation { duration: scene.fade }
            }"""
    source = once(source, """opacity: loginScreenRoot.uiVisible ? 1 : 0
            Behavior on opacity {
                OpacityAnimator {
                    duration: scene.fade
                }
            }""", lower)
    source = once(source, """mainStack.opacity = 0;
            footer.opacity = 0;""", "scene.departure.leaving = true;")
    source = once(source, "function onLoginFailed() {", """function onLoginFailed() {
            scene.departure.leaving = false;""")
    source = once(source, "id: footer", """id: footer
            transform: Translate { y: scene.departure.formY }
            """ + lower + """
            visible: opacity > 0
            spacing: 8
            anchors.margins: scene.narrow ? 6 : 16""")
    (ui/"Main.qml").write_text(source)
    login = ui/"Login.qml"
    text = once(login.read_text(), "import QtQuick 2.15", "import QtQuick 2.15\nimport QtQuick.Templates as T")
    text = once(text, "id: root", """id: root
    required property Item saikot1
    property Binding avatarOrigin: Binding { target: root.userList; property: "transformOrigin"; value: Item.Bottom }
    property Binding avatarScale: Binding { target: root.userList; property: "scale"; value: root.saikot1.narrow ? .70 : .84 }""")
    for item in ("userNameInput", "passwordBox"):
        text = once(text, "id: "+item, "id: "+item+"""
            Layout.preferredHeight: root.saikot1.narrow ? 38 : 44
            leftPadding: 17
            color: "#ffffff"
            placeholderTextColor: "#e5ffffff"
            background: FormGlass {
                surface: root.saikot1
                focused: parent.activeFocus
                emphasis: focused ? .32 : .08
            }""")
    text = once(text, "id: passwordBox", """id: passwordBox
            Repeater {
                model: passwordBox.children.filter(c => c instanceof RowLayout)
                delegate: Repeater {
                    required property var modelData
                    model: modelData.children.filter(c => c instanceof T.ToolButton)
                    delegate: Item {
                        id: eye
                        required property var modelData
                        Binding {
                            target: eye.modelData
                            property: "contentItem"
                            value: LoginGlyph {
                                side: 20
                                glyph: eye.modelData.icon.name
                            }
                        }
                        // InlineActionIcon uses implicitHeight for its width.
                        // Its parent row already reserves 1 px on each side.
                        Binding { target: eye.modelData; property: "implicitHeight"; value: passwordBox.height - 2 }
                    }
                }
            }""")
    text = once(text, "Layout.preferredHeight: passwordBox.implicitHeight", """Layout.preferredHeight: root.saikot1.narrow ? 38 : 44
            // The upstream button supplies a localized label instead
            // of an arrow on accounts without a password.
            display: T.AbstractButton.TextOnly
            LoginGlyph {
                anchors.centerIn: parent
                glyph: loginButton.icon.name
                visible: glyph.length > 0
            }
            background: FormGlass {
                surface: root.saikot1
                focused: parent.visualFocus
                emphasis: parent.hovered ? .8 : .20
            }""")
    text = once(text, "SessionButton {", """SessionButton {
        indicator: LoginGlyph {
            side: 16
            glyph: "go-down"
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
        }
        background: FormGlass {
            surface: root.saikot1
            focused: parent.visualFocus
            emphasis: parent.hovered ? .72 : .13
        }""")
    login.write_text(text)
    for path in (GLASS/"Glass.qml", GLASS/"GlassProfile.qml", GLASS/"LoginBackdrop.qml", GLASS/"GlassClock.qml", GLASS/"ClockDate.qml", GLASS/"Cachy.svg",
                 GLASS/"Inter-Regular.ttf", GLASS/"Inter-SemiBold.ttf",
                 SDDM/"FormGlass.qml", SDDM/"LoginGlyph.qml", SDDM/"LoginDeparture.qml",
                 HERE/"LoginAction.qml", HERE/"LoginSurface.qml"):
        shutil.copyfile(path,ui/path.name)
    (ui/"Features.js").write_text(".pragma library\nvar shaderReady = true\n")
    qsb = shutil.which("qsb6") or "/usr/lib/qt6/bin/qsb"
    for shader in (GLASS/"glass.vert", GLASS/"crystal.frag", GLASS/"clock.frag", SDDM/"form.frag"):
        batchable = ["-b"] if shader.suffix == ".vert" else []
        subprocess.run([qsb,*batchable,"--glsl","300 es,330,150","-o",ui/(shader.name+".qsb"),shader],check=True)
    text = once(cmake.read_text(),"    qml/Main.qml", """    qml/Main.qml
    qml/LoginSurface.qml
    qml/GlassProfile.qml
    qml/LoginBackdrop.qml
    qml/LoginDeparture.qml
    qml/LoginGlyph.qml
    qml/LoginAction.qml
    qml/Glass.qml
    qml/GlassClock.qml
    qml/ClockDate.qml
    qml/FormGlass.qml""")
    cmake.write_text(once(text,"    qml/faces/.face.icon","""    qml/Cachy.svg
    qml/Features.js
    qml/Inter-Regular.ttf
    qml/Inter-SemiBold.ttf
    qml/glass.vert.qsb
    qml/form.frag.qsb
    qml/crystal.frag.qsb
    qml/clock.frag.qsb
    qml/faces/.face.icon"""))


if __name__ == "__main__":
    prepare(Path(sys.argv[1]))
