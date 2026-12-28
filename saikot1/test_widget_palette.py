"""Exercise the actual workspace script against disposable Plasma-style widget objects."""
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

if __package__:
    from .widget_palette import sync
else:
    from widget_palette import sync


HERE = Path(__file__).parent
DARK = json.loads((HERE / "tokens.json").read_text())
LIGHT = json.loads((HERE / "light/tokens.json").read_text())
PLUGIN = "org.kde.plasma.fifteenpuzzle"
NODE = shutil.which("node")


_HOST = r"""
const fixture = JSON.parse(process.argv[1]);
let result;
function print(x) { result = x; }
const check = require("node:assert/strict");
function ConfigFile(parent, group) {
    this.path = (parent.path || [parent]).concat(group);
    this.deleteEntry = key => {
        const [file, section, container, subgroup, id, config, appearance] = this.path;
        check.deepEqual([file, section, subgroup, config, appearance],
            ["plasma-org.kde.plasma.desktop-appletsrc", "Containments", "Applets", "Configuration", "Appearance"]);
        const widget = fixture.find(w => String(w.host) === container && String(w.id) === id);
        delete widget.config[key];
    };
}
function host(id) {
    return {id, widgets: () => fixture.filter(w => w.host === id).map(w => ({
        type: w.type, id: w.id,
        get configKeys() { return Object.keys(w.config); },
        readConfig(key, fallback) { return w.config[key] ?? fallback; },
        writeConfig(key, value) {
            check.deepEqual(this.currentConfigGroup, ["Appearance"]);
            check.ok(["boardColor","numberColor"].includes(key));
            w.config[key] = value;
        },
        reloadConfig() { ++w.reloads; },
    }))};
}
function desktops() { return [host(1)]; }
function panels() { return [host(2)]; }
"""


class PaletteTest(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)
        self.layout = self.path / "plasma-org.kde.plasma.desktop-appletsrc"
        self.state = {"other": True}
        self.items = []

    def add(self, host=1, plugin=PLUGIN, **config):
        self.items.append(dict(host=host, type=plugin, id=len(self.items)+10, config=config, reloads=0))
        with self.layout.open("a") as out:
            out.write(f"plugin={plugin}\n")

    def shell(self, script):
        js = _HOST + script + "\nconsole.log(JSON.stringify([result,fixture]));"
        text = subprocess.check_output([NODE, "-e", js, json.dumps(self.items)], text=True, timeout=6)
        result, self.items = json.loads(text)
        return result

    def test_idle_and_unavailable(self):
        self.add(plugin="org.kde.plasma.notes")
        self.assertTrue(sync(self.state, DARK, self.fail, self.path))
        self.add()
        self.assertFalse(sync(self.state, DARK, lambda _: "not ready", self.path))
        self.assertEqual(self.state, {"other": True})

    @unittest.skipUnless(NODE, "requires Node.js for the workspace scripting fixture")
    def test_switch_add_move_and_restore(self):
        self.add(boardSize=6, showNumerals=False)
        self.assertTrue(sync(self.state, DARK, self.shell, self.path))
        self.add(host=2, boardColor="51,51,51", numberColor="255,255,255")
        self.assertTrue(sync(self.state, DARK, self.shell, self.path))
        self.assertEqual([w["reloads"] for w in self.items], [1, 1])
        self.items[0]["host"] = 2
        self.assertTrue(sync(self.state, LIGHT, self.shell, self.path))
        for w in self.items:
            self.assertEqual(w["config"]["boardColor"], LIGHT["color"]["selection"])
            self.assertEqual(w["config"]["numberColor"], LIGHT["color"]["text"])
        self.assertTrue(sync(self.state, None, self.shell, self.path))
        self.assertEqual(self.items[0]["config"], {"boardSize": 6, "showNumerals": False})
        self.assertEqual(self.items[1]["config"], {"boardColor": "51,51,51", "numberColor": "255,255,255"})
        self.assertEqual(self.state, {"other": True})

    @unittest.skipUnless(NODE, "requires Node.js for the workspace scripting fixture")
    def test_preserve_manual_choices(self):
        self.add(useImage=True, imagePath="example.png")
        self.add(numberColor="#bbbbbb")
        self.add(boardColor="99,88,77")
        self.add(plugin="org.kde.plasma.binaryclock")
        self.add()
        self.assertTrue(sync(self.state, DARK, self.shell, self.path))
        self.assertEqual([w["reloads"] for w in self.items], [0, 0, 0, 0, 1])
        self.items[-1]["config"]["numberColor"] = "#9eab33"
        self.assertTrue(sync(self.state, LIGHT, self.shell, self.path))
        self.assertEqual(self.items[-1]["reloads"], 1)
        self.assertTrue(sync(self.state, None, self.shell, self.path))
        self.assertEqual(self.items[-1]["config"], {"numberColor": "#9eab33"})


if __name__ == "__main__":
    unittest.main()
