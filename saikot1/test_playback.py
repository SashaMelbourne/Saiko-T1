"""Install/restore fixtures. No live Plasma profile or wallpaper is accessed."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from desktop import playback


SCENE = (b"import QtQuick\r\nItem {\r\n"
         b"    readonly property bool playing: visible && !!Window.window && Window.window.visible\r\n"
         b"}\r\n")


class WallpaperGate(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.data = Path(work.name)
        self.base = self.data / "plasma/wallpapers"
        self.package = "org.saiko.test"
        self.ui = self.base / self.package / "contents/ui"
        self.ui.mkdir(parents=True)
        self.scene = self.ui / "Lake.qml"
        self.scene.write_bytes(SCENE)
        self.helper = self.ui / playback.HELPER

    def test_roundtrip(self):
        self.scene.chmod(0o640)
        self.assertEqual(playback.install(self.data), [self.package])
        self.assertTrue(self.helper.is_file())
        self.assertIn(playback.GUARD, self.scene.read_bytes())
        self.assertEqual(self.scene.stat().st_mode & 0o777, 0o640)
        self.assertEqual(playback.install(self.data), [])
        self.assertEqual(playback.restore(self.data), [self.package])
        self.assertEqual(playback.restore(self.data), [])
        self.assertFalse(self.helper.exists())
        self.assertEqual(self.scene.read_bytes(), SCENE)

    def test_edited_files_survive(self):
        playback.install(self.data)
        self.scene.write_bytes(self.scene.read_bytes().replace(b"visible &&", b"active &&"))
        self.helper.write_bytes(b"// custom")
        playback.restore(self.data)
        self.assertEqual(self.scene.read_bytes(), SCENE.replace(b"visible &&", b"active &&"))
        self.assertEqual(self.helper.read_bytes(), b"// custom")
        self.assertEqual(playback.install(self.data), [])

    def test_skip_other_packages_and_links(self):
        other = self.base / "org.other.demo/contents/ui"
        other.mkdir(parents=True)
        (other / "Lake.qml").write_bytes(SCENE)
        (self.base / "org.saiko.link").symlink_to(other.parent.parent, target_is_directory=True)
        self.scene.unlink()
        self.scene.symlink_to(other / "Lake.qml")
        (self.ui / "main.qml").write_bytes(SCENE.replace(b"readonly ", b""))
        self.assertEqual(playback.install(self.data), [])
        self.assertEqual(self.scene.read_bytes(), SCENE)
        self.assertTrue(self.scene.is_symlink())
        self.assertFalse((other / playback.HELPER).exists())

    def test_new_package_version(self):
        playback.install(self.data)
        self.scene.write_bytes(b"import QtQuick\nItem {}\n")
        playback.restore(self.data)
        self.assertEqual(self.scene.read_bytes(), b"import QtQuick\nItem {}\n")
        self.assertFalse(self.helper.exists())


if __name__ == "__main__":
    unittest.main()
