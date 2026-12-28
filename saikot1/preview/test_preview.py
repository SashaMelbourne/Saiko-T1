"""Isolated build and Qt Quick checks. No clipboard, user session or display needed."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import preview


class PreviewTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name)
        cls.env = dict(os.environ, HOME=temp.name, XDG_CONFIG_HOME=str(cls.root/"config"),
                       XDG_CACHE_HOME=str(cls.root/"cache"), XDG_DATA_HOME=str(cls.root/"data"),
                       XDG_STATE_HOME=str(cls.root/"state"), XDG_RUNTIME_DIR=temp.name,
                       QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
                       DBUS_SESSION_BUS_ADDRESS="unix:path="+temp.name+"/no-bus",
                       DBUS_SYSTEM_BUS_ADDRESS="unix:path="+temp.name+"/no-system")
        for key in ("WAYLAND_DISPLAY", "DISPLAY", "QT_STYLE_OVERRIDE", "QT_QPA_GENERIC_PLUGINS",
                    "DBUS_STARTER_ADDRESS", "SESSION_MANAGER", "QML_IMPORT_PATH"):
            cls.env.pop(key, None)
        if not preview.install(cls.root/"data"):
            raise unittest.SkipTest("Missing Qt Quick, KIO or KF6WindowSystem development files")
        cls.runner = cls.root/"data/saiko-t1/preview/saikot1-preview"

    def test_published(self):
        for name in ("Main.qml", "Document.qml", "Movie.qml", "saikot1-dolphin.so"):
            self.assertTrue((self.runner.parent/name).is_file())

    def test_paths_and_disguised_files(self):
        binary = self.root/"binary.txt"
        binary.write_bytes(b"head\0\x00\x01")
        playlist = self.root/"list.mp4"
        playlist.write_text("#EXTM3U\nhttps://example.invalid/a.ts\n")
        image = self.root/"fake.png"
        image.write_text("<svg/>")
        link = self.root/"link.png"
        link.symlink_to(image)
        for value in (self.root, binary, playlist, image, link, "/dev/null", "smb://host/file.txt",
                      "https://example.invalid/clip.mp4", "relative.pdf"):
            with self.subTest(path=value):
                result = subprocess.run([self.runner, value], env=self.env, cwd=self.root, timeout=5,
                                        capture_output=True)
                self.assertIn(result.returncode, (2, 3), result.stderr)

    def shown(self, path):
        with subprocess.Popen([self.runner, path], env=self.env, cwd=self.root, stderr=subprocess.PIPE) as proc:
            try:
                _, errors = proc.communicate(timeout=1.2)
                self.fail(f"preview exited early with {proc.returncode}, {errors!r}")
            except subprocess.TimeoutExpired:
                proc.terminate()
                _, errors = proc.communicate(timeout=3)
        self.assertNotIn(b".qml:", errors, errors)

    def test_text(self):
        f = self.root/"Текст #1.txt"
        f.write_text("<b>plain text</b>\n" + "Пример\n"*23000)
        self.shown(f)

    def test_picture(self):
        image = preview.HERE.parent/"kit/examples/GreenFeathers.webp"
        if not image.exists():
            self.skipTest("Optional example file unavailable")
        self.shown(image)

    def test_pdf(self):
        sample = Path("/usr/share/doc/glm/manual.pdf")
        if not sample.exists():
            self.skipTest("Optional PDF fixture unavailable")
        self.shown(sample)

    @unittest.skipUnless(shutil.which("ffmpeg"), "ffmpeg required to create sample")
    def test_video(self):
        clip = self.root/"clip.mp4"
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "testsrc2=size=480x300:rate=15",
                        "-t", "1", "-c:v", "mpeg4", str(clip)], env=self.env, timeout=10, check=True)
        self.shown(clip)


if __name__ == "__main__":
    unittest.main()
