"""Exercise the compact Plasma monitor with deterministic sensor events."""
from pathlib import Path
import json
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).parent))
from fixture import make_widget

# Leave formatting, probe lifecycle and layout in the actual applet. Replace
# only the sensor backend and give the test handles to its data sources.
SENSOR = """import QtQuick
import org.kde.ksysguard.sensors as Sensors
QtObject {
    property string sensorId
    property int status: Sensors.Sensor.Status.Loading
    property var value: 0
    property real minimum: 0
    property real maximum: 0
    property int updateRateLimit
    property bool enabled: true
}
"""

TEST = """import QtQuick
import QtTest
import org.kde.ksysguard.sensors as Sensors
Item {
    id: screen
    width: 360; height: 540
    Widget { id: widget; expanded: false; visible: false }
    Loader {
        id: panel
        x: 10; y: 30
        sourceComponent: widget.preferredRepresentation
        width: widget.rowWidth; height: 22
    }
    Loader { id: card; active: false; y: 100; sourceComponent: widget.fullRepresentation }
    TestCase {
        name: "Temperatures"
        when: windowShown
        function test_language() {
            const russian = Qt.locale().name.startsWith("ru_")
            compare(widget.toolTipMainText, russian ? "Мониторинг системы" : "System Monitor")
            compare(widget.fmt(46.5, 1, "°C"), russian ? "46,5 °C" : "46.5 °C")
        }
        function test_history() {
            const cpu = widget.probes[2], gpu = widget.probes[3]
            const cpus = widget.cpuHistory, gpus = widget.gpuHistory
            cpu.status = gpu.status = Sensors.Sensor.Status.Ready
            for (let i=0; i<70; ++i) {
                cpu.value = i
                gpu.value = 100-i
                widget.recordLoad(i*1000)
            }
            verify(cpus === widget.cpuHistory && gpus === widget.gpuHistory)
            compare(cpus.length,60)
            compare(gpus.length,60)
            const at = (data, i) => data[(widget.historyOffset+i)%data.length]
            compare(at(cpus,0),10)
            compare(at(gpus,59),31)
            gpu.status = Sensors.Sensor.Status.Error
            widget.recordLoad(72000)
            compare(at(cpus,56),69)
            verify(Number.isNaN(at(cpus,57)) && Number.isNaN(at(cpus,58)))
            verify(Number.isNaN(at(gpus,59)))
            cpu.value = 5
            widget.recordLoad(200000)
            for (let i=0; i<59; ++i) verify(Number.isNaN(at(cpus,i)))
            compare(at(cpus,59),5)
            card.active = true
            function findPlot(parent) {
                if (parent instanceof Canvas) return parent
                for (const child of parent.children) {
                    const match = findPlot(child)
                    if (match) return match
                }
                return null
            }
            const plot = findPlot(card.item)
            compare(plot.offset,-1)
            widget.expanded = true
            compare(plot.offset,widget.historyOffset)
            widget.recordLoad(201000)
            compare(plot.offset,widget.historyOffset)
            waitForRendering(card.item)
            widget.expanded = false
            widget.recordLoad(202000)
            compare(plot.offset,-1)
            card.active = false
            cpu.status = gpu.status = Sensors.Sensor.Status.Loading
            cpu.value = gpu.value = 0
        }
        function test_monitor() {
            tryVerify(() => !!panel.item)
            const surface = panel.item.children[0]
            const row = panel.item.children[1]
            const cpu = widget.probes[0], gpu = widget.probes[1], load = widget.probes[2]
            compare(surface.height, 26)
            compare(surface.y + surface.height / 2, panel.height / 2)
            compare(row.x, 8)
            compare(panel.width - row.x - row.width, 8)
            mouseMove(screen, 320, 10)
            tryCompare(surface, "opacity", 0)
            mouseMove(panel.item, 25, 10)
            tryCompare(surface, "opacity", 1)
            mouseClick(panel.item, 25, 10)
            mouseMove(screen, 320, 10)
            tryCompare(widget, "expanded", true)
            tryCompare(panel.item, "containsMouse", false)
            tryCompare(surface, "opacity", 1)
            mouseMove(panel.item, panel.width - 25, 10)
            mouseClick(panel.item, panel.width - 25, 10)
            mouseMove(screen, 310, 80)
            tryCompare(widget, "expanded", false)
            tryCompare(panel.item, "containsMouse", false)
            tryCompare(surface, "opacity", 0)

            verify(Number.isNaN(widget.sample(load)))
            load.status = Sensors.Sensor.Status.Ready
            compare(widget.sample(load), 0)
            load.enabled = false
            verify(Number.isNaN(widget.sample(load)))
            for (const probe of [cpu, gpu]) {
                probe.status = Sensors.Sensor.Status.Ready
                verify(Number.isNaN(widget.temperature(probe)))
                probe.maximum = 120
                compare(widget.temperature(probe), 0)
                probe.maximum = 0
            }
            const dot = panel.item.children[2]
            const positions = () => [dot.x, ...Array.from(row.children, field =>
                Array.from(field.children, part => part.mapToItem(panel, 0, 0).x))]
            const initial = positions()
            const initialWidth = panel.width
            const baselineY = part => part.mapToItem(panel, 0, part.baselineOffset).y
            const baseline = baselineY(row.children[0].children[0])
            for (const [c,g] of [[48.2,48], [9.5,8], [99.9,99], [100,99], [99.9,100],
                                 [100.1,100], [99.9,99], [99.99,99.9], [123.4,112], [42.8,39]]) {
                cpu.value = c; gpu.value = g
                wait(45)
                compare(positions(), initial)
                compare(panel.width, initialWidth)
                for (const field of row.children) {
                    const [label, value, unit] = field.children
                    for (const part of [label, value, unit]) {
                        // Compact text shares one contrast budget on glass.
                        compare(part.opacity, 1)
                        compare(part.color, value.color)
                        compare(part.font.family, "Inter")
                        compare(part.font.weight, Font.Medium)
                        compare(part.fontInfo.family, label.fontInfo.family)
                        compare(part.fontInfo.pixelSize, widget.digitPx)
                        fuzzyCompare(baselineY(part), baseline, 0.01)
                    }
                    compare(value.horizontalAlignment, Text.AlignHCenter)
                    const inset = value.width - value.contentWidth
                    const gap = value.x + inset / 2 - label.x - label.contentWidth
                    const endGap = unit.x - (value.x + value.width - inset / 2)
                    verify(gap >= 0 && endGap >= 0)
                    if (c >= 10 && c < 100 && g >= 10 && g <= 99) {
                        // Two digits leave half a tabular digit on each side,
                        // plus the rounding of the caption and number widths.
                        const halfDigit = row.children[1].children[1].contentWidth / 4
                        fuzzyCompare(endGap, halfDigit, 0.51)
                        verify(gap >= halfDigit - .01 && gap < halfDigit + 1.5)
                    }
                    const left = label.mapToItem(panel.item,0,0).x
                    if (field.title === "CPU") {
                        verify(left >= 4)
                    } else {
                        const end = row.x + row.children[0].width
                        verify(left >= dot.x + dot.width + 3)
                        fuzzyCompare(dot.x + dot.width / 2, (end + left) / 2, 0.1)
                    }
                    verify(!value.truncated, JSON.stringify([field.title,value.text,value.width,value.contentWidth,value.implicitWidth,value.fontInfo.family]))
                    verify(value.contentWidth <= value.width + .01, JSON.stringify([field.title,value.text,value.width,value.contentWidth]))
                }
            }
            for (const probe of [cpu, gpu]) {
                probe.value = 0
                compare(widget.temperature(probe), 0)
                probe.status = Sensors.Sensor.Status.Error
                probe.value = 46
                verify(Number.isNaN(widget.temperature(probe)))
                probe.status = Sensors.Sensor.Status.Ready
                probe.value = 0
                wait(35)
                verify(Number.isNaN(widget.temperature(probe)))
                probe.value = undefined
                verify(Number.isNaN(widget.temperature(probe)))
            }
            for (const field of row.children) compare(field.valueText, "—")
            compare(positions(), initial)
        }
    }
}
"""


class MonitorTest(unittest.TestCase):
    def test_compact(self):
        for theme in ("Dark", "Light"):
            for scale in ("1", "1.25", "1.5", "1.75", "2"):
                with self.subTest(theme=theme, scale=scale), tempfile.TemporaryDirectory() as path:
                    self.run_qml(Path(path), theme, scale)

    def test_language_fallback(self):
        for locale in ("en_US.UTF-8", "de_DE.UTF-8"):
            with self.subTest(locale=locale), tempfile.TemporaryDirectory() as path:
                self.run_qml(Path(path), "Light", "1.25", locale)

    def run_qml(self, path, theme, scale, locale="ru_RU.UTF-8"):
        shutil.copytree(ROOT / "org.saiko.temps/contents/ui", path, dirs_exist_ok=True)
        make_widget(path)
        qml = path / "Widget.qml"
        qml.write_text(qml.read_text().replace("Sensors.Sensor {", "TestSensor {")
                       .replace("id: root", "id: root\n    readonly property var probes: [cpu,gpu,cpuLoad,gpuLoad]", 1))
        (path / "TestSensor.qml").write_text(SENSOR)
        (path / "tst_Monitor.qml").write_text(TEST)
        tokens = ROOT / "saikot1" / ("light" if theme == "Light" else "") / "tokens.json"
        shell = json.loads(tokens.read_text())["shell"]
        desktop = path / "data/plasma/desktoptheme"
        desktop.mkdir(parents=True)
        (desktop / shell).symlink_to(ROOT / shell, target_is_directory=True)
        (path / "plasmarc").write_text(f"[Theme]\nname={shell}\n")
        shutil.copyfile(ROOT / f"SaikoT1{theme}.colors", path / "kdeglobals")
        (path / "run").mkdir(mode=0o700)
        env = dict(PATH="/usr/bin:/bin", LANG=locale, HOME=path, XDG_CONFIG_HOME=path,
                   XDG_DATA_HOME=path / "data", XDG_CACHE_HOME=path / "cache",
                   XDG_RUNTIME_DIR=path / "run", QT_QPA_PLATFORM="offscreen", QT_SCALE_FACTOR=scale,
                   QT_QUICK_BACKEND="software", QT_QPA_PLATFORMTHEME="kde", QT_FORCE_STDERR_LOGGING="1",
                   DBUS_SESSION_BUS_ADDRESS="unix:path=/no-session", DBUS_SYSTEM_BUS_ADDRESS="unix:path=/no-system")
        result = subprocess.run(["/usr/lib/qt6/bin/qmltestrunner", "-input", "tst_Monitor.qml"],
                                cwd=path, env=env, text=True, capture_output=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
