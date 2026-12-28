"""Regression tests for panel setup and old weather icon migration."""
from pathlib import Path
import hashlib
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree as ET
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import icon_accent
import install


class PanelSetup(unittest.TestCase):
    def test_helpers_follow_moved_applets(self):
        # Replace just Plasma's containment lookup. Exercise the generated
        # delegates (including their destruction) with real Qt objects.
        with patch.object(sys, "path", [str(HERE.parent/"widgets/tests"), *sys.path]):
            from fixture import make_widget
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)
            shutil.copytree(HERE.parent/"org.saiko.paneltype/contents/ui", path, dirs_exist_ok=True)
            make_widget(path)
            qml = path/"Widget.qml"
            source = qml.read_text().replace("Plasmoid.configuration", "null")
            qml.write_text(source[:source.index("    readonly property var host:")] + """
    property var host: null
    property var roles: []
    Item {
        id: forecast
        property Item compactRepresentationItem: weatherCode
        Item {
            id: weatherCode
            Text { text: "18 °C"; fontSizeMode: Text.Fit; font: Qt.font({pointSize: 9}) }
        }
    }
    Item {
        id: dummy
        property var plasmoid: null
        property var visibleLayout: ({contentItem: cells})
        property Item compactRepresentationItem: weatherSlot
        Item {
            id: cells
            Item {
                property Item item: keyboardSlot
                Item {
                    id: keyboardSlot
                    property string itemId: "org.kde.plasma.keyboardlayout"
                    Text { text: "RU"; fontSizeMode: Text.Fit; font.pointSize: 22 }
                }
            }
        }
        Item {
            id: weatherSlot
            Text { text: "18 °C"; fontSizeMode: Text.Fit; font.pixelSize: 1024 }
        }
    }
    function applet(name: string): var {
        if (name === "org.saiko.weather") return roles.includes(name) ? forecast : null
        return roles.includes(name.slice("org.kde.plasma.".length)) ? dummy : null
    }
    function instances(type) {
        return Array.from(data).filter(o => o instanceof Instantiator && o.object instanceof type).length
    }
""" + source[source.index("    // The weather applet"):])
            (path/"tst_roles.qml").write_text("""import QtQuick
import QtTest
Item {
    Widget { id: panel }
    TestCase {
        name: "PanelRoles"
        when: windowShown
        function test_label_sizes() {
            failOnWarning(/Both point size and pixel size set/)
            panel.roles = ["systemtray", "weather"]
            const layout = panel.layoutCode
            const weather = panel.temperature
            tryCompare(layout.fontInfo, "pixelSize", panel.textPx)
            tryCompare(weather.fontInfo, "pixelSize", panel.textPx)
            panel.roles = []
            compare(layout.font.pointSize, 22)
            compare(weather.font.pixelSize, 1024)
            panel.roles = ["org.saiko.weather"]
            const forecast = panel.temperature
            tryCompare(forecast.fontInfo, "pixelSize", panel.textPx)
            panel.roles = []
            compare(forecast.font.pointSize, 9)
        }
        function test_moving() {
            for (const roles of [[], ["digitalclock","weather"], ["systemtray"], ["icontasks","kickoff"],
                                 ["kickoff"], ["calendar","digitalclock"], []]) {
                panel.roles = roles
                const has = name => roles.includes(name)
                const events = has("digitalclock") || has("systemtray")
                tryCompare(panel, "roles", roles)
                compare(!!panel.pulse, events)
                compare(panel.instances(PanelDetails), Number(events))
                compare(panel.instances(PanelCalendar), Number(has("digitalclock")) + Number(has("calendar")))
                compare(panel.instances(PanelWeather), Number(has("weather")))
                compare(panel.instances(DockStartup), Number(has("icontasks")))
                compare(panel.instances(DockPreviews), Number(has("icontasks")))
                compare(panel.instances(PopupStyle), Number(has("kickoff") || has("systemtray")))
            }
        }
    }
}""")
            for variant in ("Dark", "Light"):
                shutil.copyfile(HERE.parent/f"SaikoT1{variant}.colors", path/"kdeglobals")
                result = subprocess.run(["/usr/lib/qt6/bin/qmltestrunner", "-input", "tst_roles.qml"],
                    cwd=path, text=True, capture_output=True, timeout=15,
                    env=dict(PATH="/usr/bin", LANG="C.UTF-8", HOME=path, XDG_CONFIG_HOME=path, XDG_RUNTIME_DIR=path,
                             QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
                             DBUS_SESSION_BUS_ADDRESS="unix:path=/no-session", DBUS_SYSTEM_BUS_ADDRESS="unix:path=/no-system"))
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_standalone_packages(self):
        with patch.object(sys, "path", [*sys.path, str(HERE.parent)]):
            import widgets
            from design import package
        with tempfile.TemporaryDirectory() as work, patch.object(widgets, "PACKAGES", Path(work)):
            package.package_widget(Path(work))
            widgets.build()
            packages = {"org.saiko.trayicons": "Saiko-T1-Tray.plasmoid",
                        "org.saiko.paneltype": "org.saiko.paneltype.plasmoid"}
            for name, archive in packages.items():
                with ZipFile(Path(work)/archive) as data:
                    for file, entry in widgets.files(HERE.parent/name):
                        if entry == "metadata.json" or file.suffix in (".qml", ".js", ".svg"):
                            self.assertEqual(data.read(entry), file.read_bytes(), entry)

    def test_hover_clearance_in_both_shells(self):
        for shell in ("saiko-t1-dock", "saiko-t1-dock-light"):
            for variant in ("", "translucent", "solid", "opaque"):
                with self.subTest(shell=shell, variant=variant):
                    frame = ET.parse(HERE.parent / shell / variant / "widgets/panel-background.svg")
                    for side in ("left", "right"):
                        hint = frame.find(f".//*[@id='north-hint-{side}-margin']")[0]
                        # Plasma adds the grid gap, capped by the 22px icon slot.
                        self.assertEqual(min(int(hint.get("width")) + 4, (36 - 22) / 2), (36 - 26) / 2)

    def test_only_stock_popup_gets_automatic_size(self):
        for size in (None,(560,400),(560,590),(700,400),(810,670)):
            with self.subTest(size=size), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                config = "[Containments][9]\nplugin=org.kde.panel\n" \
                         "[Containments][9][General]\nAppletOrder=10;11\n" \
                         "[Containments][9][Applets][10]\nplugin=org.kde.plasma.kickoff\n" \
                         "[Containments][9][Applets][11]\nplugin=org.kde.plasma.icontasks\n"
                if size:
                    config += "[Containments][9][Applets][10][Configuration]\n" \
                              f"popupWidth={size[0]}\npopupHeight={size[1]}\n"
                (root/"plasma-org.kde.plasma.desktop-appletsrc").write_text(config)
                plan, = install.panel_plan(root)
                self.assertEqual(plan.get("autoLauncher"), 10 if size in (None,(560,400)) else -2)
                self.assertEqual(len(plan["values"]), 2 if size==(560,400) else 0)

    def test_native_corners_ownership_and_build(self):
        key = ("kwinrc", "Plugins", "saikot1cornersEnabled")
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            with patch.object(install, "HOME", root), patch.object(install, "LOCAL", root), \
                    patch.object(install, "kwin_build", return_value="new"):
                plugin = install.corners_path()
                plugin.parent.mkdir(parents=True)
                stamp = root/"corners.sha256"
                plugin.write_bytes(b"packaged")
                digest = hashlib.sha256(plugin.read_bytes()).hexdigest()
                self.assertNotIn(key, install.keys(root))
                for suffix in ("", " old"):
                    stamp.write_text(digest + suffix + "\n")
                    self.assertTrue(install.managed_corners(require_current=False))
                    self.assertNotIn(key, install.keys(root))
                stamp.write_text(digest + " new\n")
                self.assertEqual(install.keys(root)[key], "true")
                (root/"kwinrc").write_text("[Plugins]\nsaikot1cornersEnabled=false\n")
                self.assertNotIn(key, install.keys(root))
                plugin.write_bytes(b"local")
                install.install_corners()
                self.assertFalse(install.managed_corners(require_current=False))
                self.assertEqual(plugin.read_bytes(), b"local")
                custom = root/"custom"
                plugin.rename(custom)
                plugin.symlink_to(custom)
                stamp.write_text(hashlib.sha256(custom.read_bytes()).hexdigest() + " new\n")
                self.assertFalse(install.managed_corners())
                install.install_corners()
                self.assertTrue(plugin.is_symlink())
                self.assertEqual(custom.read_bytes(), b"local")

    def test_helper_on_standalone_widgets(self):
        for kind in ("temps", "gaming", "player"):
            with self.subTest(kind=kind), tempfile.TemporaryDirectory() as work:
                config = Path(work)
                applets = config / "plasma-org.kde.plasma.desktop-appletsrc"
                for helper in (False, True):
                    applets.write_text(
                        "[Containments][9]\nplugin=org.kde.panel\n"
                        "[Containments][9][General]\nAppletOrder=10" + (";11" if helper else "") + "\n"
                        f"[Containments][9][Applets][10]\nplugin=org.saiko.{kind}\n"
                        "[Containments][9][Applets][11]\nplugin=org.saiko.paneltype\n"
                    )
                    record, = install.panel_plan(config)
                    self.assertEqual(record["id"], 9)
                    self.assertEqual(record["add"], not helper)
                    self.assertTrue(record["top"])

    @unittest.skipUnless(shutil.which("node"), "workspace scripting tests require Node.js")
    def test_layout_transaction(self):
        subprocess.run(["node", str(HERE / "test_layout.cjs")], check=True)

    def test_session_icons(self):
        for name in ("Saiko-T1-Light", "Saiko-T1-Dark", "Saiko-Liquid-Glass"):
            source = HERE.parent / name
            if name == "Saiko-Liquid-Glass" and not source.exists():
                continue  # Optional standalone icon pack.
            with self.subTest(theme=name), tempfile.TemporaryDirectory() as work:
                pack = Path(work).resolve()
                shutil.copy2(source / "index.theme", pack / "index.theme")
                actions = pack / "symbolic/actions"
                actions.mkdir(parents=True)
                for master in icon_accent.SLEEP_MASTERS:
                    shutil.copy2(source / "symbolic/actions" / master, actions / master)
                moon, snow = icon_accent.SLEEP_MASTERS
                self.assertNotEqual((actions/moon).read_bytes(), (actions/snow).read_bytes())
                for alias in icon_accent.HIBERNATE_ALIASES:
                    (actions / alias).symlink_to(moon)
                for alias, (old, _) in icon_accent.SESSION_FILE_LINKS.items():
                    (actions/old).write_text("my file action")
                    (actions/alias).symlink_to(old)
                edited = actions / "system-reboot.svg"
                edited.write_text("<svg><style></style><path id='custom'/></svg>")
                self.assertEqual(icon_accent.upgrade_session_icons(source, pack), 10)
                for alias in icon_accent.HIBERNATE_ALIASES:
                    self.assertEqual((actions/alias).readlink(), Path(snow))
                for alias, (old, master) in icon_accent.SESSION_FILE_LINKS.items():
                    self.assertEqual((actions/old).read_text(), "my file action")
                    self.assertFalse((actions/master).is_symlink())
                    self.assertTrue((actions/alias).samefile(actions/master))
                    self.assertEqual((actions/master).read_bytes(),
                                     (source/"symbolic/actions"/master).read_bytes())
                custom = actions/"system-lock-screen.svg"
                custom.write_text("custom lock")
                redirect = actions/"system-save-session-symbolic.svg"
                redirect.unlink()
                redirect.symlink_to("custom.svg")
                self.assertEqual(icon_accent.upgrade_session_icons(source, pack), 0)
                self.assertEqual(custom.read_text(), "custom lock")
                self.assertEqual(redirect.readlink(), Path("custom.svg"))
                self.assertIn("custom", edited.read_text())

    def test_weather_aliases(self):
        for palette in ("Light", "Dark"):
            source = HERE.parent / f"Saiko-T1-{palette}"
            with self.subTest(palette=palette), tempfile.TemporaryDirectory() as work:
                pack = Path(work).resolve()
                (pack / "index.theme").write_bytes((source / "index.theme").read_bytes())
                actions = pack / "symbolic/actions"
                actions.mkdir(parents=True)
                paste = actions / "edit-paste-in-place.svg"
                paste.write_text("untouched")
                master = actions / "mark-location.svg"
                alias = actions / "mark-location-symbolic.svg"
                for file in (master, alias):
                    file.symlink_to(paste.name)
                self.assertEqual(icon_accent.upgrade_location_icon(source, pack), 2)
                self.assertFalse(master.is_symlink())
                self.assertEqual(alias.readlink(), Path(master.name))
                self.assertEqual(alias.read_bytes(), (source / "symbolic/actions" / master.name).read_bytes())
                self.assertEqual(paste.read_text(), "untouched")
                self.assertEqual(icon_accent.upgrade_location_icon(source, pack), 0)
                master.write_text("custom")
                alias.unlink()
                alias.symlink_to("custom.svg")
                self.assertEqual(icon_accent.upgrade_location_icon(source, pack), 0)
                self.assertEqual(master.read_text(), "custom")
                self.assertEqual(alias.readlink(), Path("custom.svg"))


if __name__ == "__main__":
    unittest.main()
