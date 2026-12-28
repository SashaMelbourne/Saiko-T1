"""Generate the light KDE color scheme and Plasma Look and Feel package."""
from configparser import ConfigParser
import json
from pathlib import Path
import re
import shutil
import subprocess
from tempfile import TemporaryDirectory

SCHEME = "SaikoT1Light"
PACKAGE = "org.saiko.t1.light"
SOURCE = Path(__file__).resolve().parents[1]


def _config():
    config = ConfigParser(interpolation=None)
    config.optionxform = str
    return config


def _scheme(project: Path, tokens: dict):
    colors = tokens["color"]
    # Plasma's logout prompt always draws an 85% black veil. It takes both
    # labels and monochrome icons from the Complementary group.
    dark = json.loads((SOURCE / "tokens.json").read_text())["color"]

    def rgb(key):
        return ",".join(map(str, bytes.fromhex(colors[key].removeprefix("#"))))

    # Both Breeze variants use the same inactive/disabled color effects.
    # Start with the vendored file so a build never depends on the active theme.
    config = _config()
    with (SOURCE / "base/BreezeDark.colors").open(encoding="utf-8") as source:
        config.read_file(source)
    config["General"] = {"Name": tokens["name"], "ColorScheme": SCHEME}
    config["ColorEffects:Disabled"].update(IntensityEffect="0", IntensityAmount="0",
        ContrastEffect="1", ContrastAmount=str(tokens["alpha"]["disabledContrast"]))
    config["KDE"]["frameContrast"] = str(tokens["window"]["frameContrast"])
    backgrounds = {
        "Button": ("window", "selection"),
        "Complementary": ("window", "header"),
        "Header": ("header", "window"),
        "Header][Inactive": ("header", "window"),
        "Selection": ("selection", "window"),
        "Tooltip": ("tooltip", "window"),
        "View": ("canvas", "canvas"),
        "Window": ("window", "alternate"),
    }
    for role, (base, alternate) in backgrounds.items():
        colors = dark if role == "Complementary" else tokens["color"]
        config["Colors:" + role].update(
            BackgroundNormal=rgb(base), BackgroundAlternate=rgb(alternate),
            ForegroundNormal=rgb("secondary" if role == "Header][Inactive" else "text"),
            ForegroundInactive=rgb("secondary"), ForegroundActive=rgb("accentText"),
            ForegroundLink=rgb("link"), ForegroundVisited=rgb("visited"),
            ForegroundPositive=rgb("success"), ForegroundNeutral=rgb("warning"),
            ForegroundNegative=rgb("danger"),
            DecorationFocus=rgb("accent" if role == "Tooltip" else "secondary"),
            DecorationHover=rgb("secondary"),
        )
    colors = tokens["color"]
    config["WM"].update(
        activeBackground=rgb("header"), inactiveBackground=rgb("header"),
        activeForeground=rgb("text"), inactiveForeground=rgb("secondary"),
        activeBlend=rgb("text"), inactiveBlend=rgb("secondary"),
    )
    with (project / (SCHEME + ".colors")).open("w", encoding="utf-8") as output:
        output.write("# Based on KDE Breeze, LGPL-2.0-or-later. See saikot1/base/BreezeDark.colors.\n")
        config.write(output, space_around_delimiters=False)


def build(project: Path, tokens: dict):
    """Build project-local files only, leaving installation to the caller."""
    project = project.resolve()
    contents = project / PACKAGE / "contents"
    splash = contents / "splash"
    splash.mkdir(exist_ok=True, parents=True)
    _scheme(project, tokens)
    metadata = {
        "KPackageStructure": "Plasma/LookAndFeel",
        "KPlugin": {
            "Id": PACKAGE, "Name": tokens["name"], "Version": "1.6.3",
            "License": "LGPL-2.0-or-later",
            "Description": "Frosted glass, dark text and matte icons for Plasma 6",
            "Description[ru]": "Молочное стекло, тёмный текст и матовые значки для Plasma 6",
        },
    }
    (contents.parent / "metadata.json").write_text(
        json.dumps(metadata, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    defaults = _config()
    defaults["kdeglobals][KDE"] = {"widgetStyle": SCHEME}
    defaults["kdeglobals][General"] = {"ColorScheme": SCHEME}
    defaults["kdeglobals][Icons"] = {"Theme": tokens["icons"]}
    defaults["ksplashrc][KSplash"] = {"Theme": PACKAGE}
    defaults["plasmarc][Theme"] = {"name": tokens["shell"]}
    defaults["kwinrc][org.kde.kdecoration2"] = {
        "library": "org.kde.kwin.aurorae.v2",
        "theme": "__aurorae__svg__" + SCHEME,
    }
    with (contents / "defaults").open("w", encoding="utf-8") as output:
        defaults.write(output, space_around_delimiters=False)
    template = (SOURCE / "templates/Splash.qml.in").read_text(encoding="utf-8")
    source = re.sub(r"@([a-zA-Z]+)\.([a-zA-Z]+)@", lambda m: str(tokens[m[1]][m[2]]), template)
    (splash / "Splash.qml").write_text(source, encoding="utf-8")
    _previews(project, contents, tokens)
    # Both Global Theme tiles show the same native Plasma session and framing.
    sample = SOURCE / "kit/examples/desktop-light.png"
    if sample.is_file():
        (contents / "previews").mkdir(parents=True, exist_ok=True)
        shutil.copyfile(sample, contents / "previews/preview.png")


# A static desktop sample for the theme chooser. The sample wallpaper is not
# written to defaults. The separate splash preview renders the actual component.
_SAMPLE = """
import QtQuick
import org.kde.kirigami as Kirigami
Window {
    id: screen
    width: 600; height: 338; visible: true
    readonly property var spec: @SPEC@
    readonly property color ink: spec.color.text
    readonly property color pane: spec.color.panel
    Image {
        anchors.fill: parent; fillMode: Image.PreserveAspectCrop
        source: "@WALL@"; sourceSize.width: 1200
    }
    component Glass: Rectangle {
        color: Qt.alpha(screen.pane, screen.spec.alpha.panel)
        radius: height/2
        border.color: Qt.alpha(screen.spec.color.shine, screen.spec.panelOptics.top)
        border.width: 1
    }
    component Caption: Text {
        font.family: screen.spec.type.label; font.pixelSize: 11
        font.weight: screen.spec.type.weight; color: screen.ink
    }
    Glass {
        x: 10; y: 9; width: 56; height: 24
        Caption { anchors.centerIn: parent; text: "12:45" }
    }
    Glass {
        anchors.horizontalCenter: parent.horizontalCenter
        y: 9; width: 56; height: 24
        Row {
            anchors.centerIn: parent; spacing: 5
            Repeater {
                model: 3
                Rectangle {
                    required property int index
                    height: 5; width: index === 0 ? 14 : 5
                    color: index === 0 ? screen.spec.color.accent : Qt.alpha(screen.ink, 0.35)
                    radius: height/2
                }
            }
        }
    }
    Glass {
        x: 500; y: 9; width: 90; height: 24
        Row {
            anchors.centerIn: parent; spacing: 6
            Repeater {
                model: ["network-wireless-signal-excellent", "audio-volume-high", "battery-full", "go-down"]
                Kirigami.Icon {
                    required property string modelData
                    source: modelData; width: 14; height: 14; isMask: true; color: screen.ink
                }
            }
        }
    }
    Glass {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom; anchors.bottomMargin: 12
        width: apps.width + 20; height: 54
        color: Qt.alpha(screen.pane, screen.spec.alpha.dock)
        Row {
            id: apps
            spacing: 9; anchors.centerIn: parent
            Repeater {
                model: @APPS@
                Image {
                    required property string modelData
                    source: modelData; width: 40; height: 40; mipmap: true
                }
            }
        }
    }
    Splash { id: boot; anchors.fill: parent; stage: 4; visible: false }
    Timer {
        interval: Math.max(300, boot.motion + 100); running: true
        onTriggered: screen.contentItem.grabToImage(result => {
            if (!result.saveToFile("preview.png")) Qt.exit(1)
            boot.visible = true
            boot.grabToImage(image => Qt.exit(image.saveToFile("splash.png") ? 0 : 1), Qt.size(300, 169))
        })
    }
}
"""


def _previews(project: Path, contents: Path, tokens: dict):
    # Package-only builds can use the checked-in previews without Qt or artwork.
    runner = shutil.which("qml6") or shutil.which("qml-qt6") or shutil.which("/usr/lib/qt6/bin/qml")
    wallpaper = project / "wallpapers/Still/04-Turquoise.png"
    icons = project / tokens["icons"] / "96x96/apps"
    if not (icons / "cachyos.png").is_file():
        icons = project / "Saiko-T1/96x96/apps"
    apps = [icons / (name + ".png") for name in
            ("cachyos", "dolphin", "firefox", "konsole", "telegram-desktop")]
    if not runner or not wallpaper.is_file() or not all(p.is_file() for p in apps):
        return
    qml = (_SAMPLE.replace("@SPEC@", json.dumps(tokens, ensure_ascii=False))
           .replace("@WALL@", wallpaper.as_uri())
           .replace("@APPS@", json.dumps([p.as_uri() for p in apps])))
    with TemporaryDirectory(prefix="saikot1-light-preview-") as directory:
        root = Path(directory)
        env = dict(HOME=directory, QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="kde",
                   QT_QUICK_BACKEND="software", QT_SCALE_FACTOR="1", LANG="C.UTF-8",
                   DBUS_SESSION_BUS_ADDRESS="unix:path=" + str(root / "offline"),
                   DBUS_SYSTEM_BUS_ADDRESS="unix:path=" + str(root / "offline"))
        for key in ("CONFIG_HOME", "DATA_HOME", "CACHE_HOME", "STATE_HOME", "RUNTIME_DIR"):
            (root / key).mkdir(mode=0o700)
            env["XDG_" + key] = str(root / key)
        shutil.copyfile(project / (SCHEME + ".colors"), root / "CONFIG_HOME/kdeglobals")
        shutil.copyfile(contents / "splash/Splash.qml", root / "Splash.qml")
        (root / "Preview.qml").write_text(qml, encoding="utf-8")
        subprocess.run([runner, "--quit-after", "3500", "Preview.qml"],
                       cwd=root, env=env, check=True, timeout=8)
        (contents / "previews").mkdir(exist_ok=True)
        for file in ("preview.png", "splash.png"):
            shutil.copyfile(root / file, contents / "previews" / file)
