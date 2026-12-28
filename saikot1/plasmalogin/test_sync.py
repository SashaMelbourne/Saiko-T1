"""Offline material/rollback tests. No display, login service or elevated account."""
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch, Mock

from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/"desktop")]
import configure
import engine
import login_scene as publisher
import select_scene as client


class TestLogin(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        self.state=self.root/"state"
        self.package=self.root/"package"
        self.package.mkdir()
        self.runtime=self.root/"runtime"
        self.stock=self.root/"original"
        self.stock.write_bytes(b"upstream")
        self.custom=self.package/"saikot1-greeter"
        self.custom.touch()
        (self.package/"stock.sha256").write_text(hashlib.sha256(self.stock.read_bytes()).hexdigest())
        self.uid=os.getuid()
        configure.configure(self.state,self.uid,os.getgid())
        self.folder=self.state/"scene"
        marker = patch.object(publisher, "SATURATION", self.package/"glass-saturation")
        marker.start()
        self.addCleanup(marker.stop)
        self.photo=self.root/"unpublished name.png"
        Image.new("RGB",(8,12),(90,120,240)).save(self.photo)

    def publish(self,theme="light",**values):
        return publisher.publish(theme,dict(engine.DEFAULTS,**values),self.photo,self.folder)

    def choose(self):
        return client.choose(self.runtime,self.stock,self.package,self.state)

    def test_upgrade_preserves_same_owner_and_scene(self):
        old = self.root / "saiko-porcelain-login"
        (self.folder/"active").write_bytes(b"prepared scene")
        self.state.rename(old)
        configure.configure_upgrade(self.state, self.uid, os.getgid())
        self.assertFalse(old.exists())
        self.assertEqual((self.folder/"active").read_bytes(), b"prepared scene")
        configure.configure_upgrade(self.state, self.uid, os.getgid())

    def test_upgrade_rejects_another_owner_or_link(self):
        old = self.root / "saiko-porcelain-login"
        self.state.rename(old)
        with self.assertRaises(ValueError):
            configure.configure_upgrade(self.state, self.uid+1, os.getgid())
        self.assertFalse(self.state.exists())
        real = old.rename(self.root/"elsewhere")
        old.symlink_to(real, target_is_directory=True)
        with self.assertRaises(ValueError):
            configure.configure_upgrade(self.state, self.uid, os.getgid())
        self.assertTrue(real.is_dir())

    def test_glass_saturation(self):
        publisher.SATURATION.touch()
        for join,level in ((False,0), (True,160), (False,77)):
            publisher.publish("dark",dict(engine.DEFAULTS,windowSaturation=level),
                              self.photo,self.folder,join_clock=join)
            self.assertEqual(self.choose(),self.custom)
            text = (self.runtime/"visual.ini").read_text()
            self.assertIn(f"windowSaturation={level}\n",text)
            self.assertEqual("joinClock=1" in text,join)
        raw = (self.folder/"active").read_bytes()
        for bad in (raw[:-1],raw[:-1]+bytes([161]),raw+b"X"):
            with self.assertRaises(ValueError):
                client.material(bad)

    def test_roundtrip(self):
        self.assertEqual(self.choose(),self.stock)
        self.publish("light",glass=113,opticalGlass=False,glassDepth=35,refraction=60,
                     glassBlur=84,glint=False,reflections=31,motion=0)
        self.assertEqual(self.choose(),self.custom)
        self.assertEqual((self.runtime/"visual.ini").read_text(),
            "[Material]\nlight=1\nglass=113\nopticalGlass=0\nglassDepth=35\nrefraction=60\n"
            "glassBlur=84\nreflections=31\nglint=0\nmotion=0\n")
        with Image.open(self.runtime/"wall.ppm") as img:
            self.assertEqual(img.size,(8,12))
            self.assertEqual(img.getpixel((0,0)),(90,120,240))
        self.assertEqual((self.folder/"active").stat().st_size,13)
        for file in self.folder.iterdir():
            self.assertNotIn(str(self.root).encode(), file.read_bytes())
            self.assertEqual(file.stat().st_mode & 0o777, 0o640)

    def test_shared_progress_profile_and_fallback(self):
        opts = dict(engine.DEFAULTS, splash=True, motion=100)
        ui = self.root/"plasma/wallpapers/org.saiko.t1.glass/contents/ui"
        ui.mkdir(parents=True)
        (ui/"LoginBackdrop.qml").touch()
        probe = lambda: publisher.can_join_clock(opts, self.photo, self.root)
        (self.package/"clock-handoff").touch()  # v10 must not keep its clock up
        (self.package/"login-progress").touch()  # v11 finishes the whole zoom before KSplash
        self.assertEqual(publisher.HANDOFF.name, "login-depth")
        with patch.object(publisher, "HANDOFF", self.package/"login-depth"):
            self.assertFalse(probe())
            publisher.HANDOFF.touch()
            self.assertFalse(probe())
            shader = self.root/"kwin/effects/saikot1scale/contents/shaders/login.frag"
            shader.parent.mkdir(parents=True)
            shader.touch()
            with patch.object(subprocess, "check_output", side_effect=["org.saiko.t1.light", "KSplashQML", "true", "true"]):
                self.assertTrue(probe())
            with patch.object(subprocess, "check_output", side_effect=["org.saiko.t1.light", "KSplashQML", "true", "false"]):
                self.assertFalse(probe())
            with patch.object(subprocess, "check_output", side_effect=["org.saiko.t1.dark", "KSplashQML", "false"]):
                self.assertFalse(probe())
            with patch.object(subprocess, "check_output", return_value="org.kde.breeze.desktop"):
                self.assertFalse(probe())
        publisher.publish("dark", opts, self.photo, self.folder, join_clock=True)
        self.assertEqual(self.choose(), self.custom)
        self.assertEqual((self.folder/"active").stat().st_size, 13)
        self.assertIn("joinClock=1", (self.runtime/"visual.ini").read_text())
        self.publish("light")
        self.assertEqual(self.choose(), self.custom)
        self.assertNotIn("joinClock", (self.runtime/"visual.ini").read_text())

    def test_dark_light_leave_reenter(self):
        for theme in ("dark","light","breeze","dark",""):
            self.publish(theme)
            if theme in ("light","dark"):
                self.assertEqual(self.choose(),self.custom)
                self.assertIn("light="+str(int(theme=="light")),(self.runtime/"visual.ini").read_text())
            else:
                self.assertEqual(self.choose(),self.stock)
                self.assertFalse(any(self.folder.iterdir()))
                self.assertFalse(any(self.runtime.iterdir()))

    def test_slider_does_not_rewrite_photo(self):
        self.publish()
        with patch.object(publisher,"write_bitmap",side_effect=AssertionError):
            self.publish(motion=130)
        self.assertEqual(self.choose(),self.custom)
        self.assertIn("motion=130",(self.runtime/"visual.ini").read_text())

    def test_pixel_worker_failure_cannot_publish_partial_rows(self):
        self.publish()
        def partial(*args, stdout, **kwargs):
            stdout.write(b"incomplete")
            raise subprocess.TimeoutExpired("bitmap", 30)
        Image.new("RGB",(31,44),(40,30,20)).save(self.photo)
        with patch.object(publisher.subprocess, "run", side_effect=partial):
            with self.assertRaises(subprocess.TimeoutExpired):
                self.publish()
        self.assertFalse(any(self.folder.iterdir()))
        self.assertTrue(self.publish())
        self.assertEqual(self.choose(), self.custom)

    def test_strips_preserve_rgb_and_orientation(self):
        from PIL import ImageOps
        for mode, orientation in (("RGB", 1), ("RGBA", 6), ("L", 8)):
            with self.subTest(mode=mode):
                photo = Image.linear_gradient("L").resize((137, 259)).convert(mode)
                exif = Image.Exif()
                exif[274] = orientation
                photo.save(self.photo, exif=exif)
                with Image.open(self.photo) as original:
                    expected = ImageOps.exif_transpose(original).convert("RGB")
                self.assertTrue(self.publish())
                self.assertEqual((self.folder/"pixels").read_bytes(),
                                 publisher.SIZE.pack(*expected.size) + expected.tobytes())

    def test_missing_and_new_wallpaper(self):
        self.publish()
        self.photo.unlink()
        self.publish()
        self.assertEqual(self.choose(),self.custom)
        self.assertTrue((self.runtime/"wall.ppm").read_bytes().startswith(b"P6\n1 1\n"))
        self.assertIsNone(publisher.image_key("https://example.org/a.png"))
        self.assertIsNone(publisher.image_key("file://remote/a.jpg"))

    def test_upgrade_falls_back(self):
        self.publish()
        self.stock.write_bytes(b"upgraded")
        self.assertEqual(self.choose(),self.stock)
        self.assertFalse(self.runtime.exists())

    def test_profile_invalid_or_missing(self):
        for bad in (b"",b"SP01"+bytes([255])*9,b"abc",b"x"*4096):
            self.publish()
            (self.folder/"active").write_bytes(bad)
            self.assertEqual(self.choose(),self.stock)

    def test_bitmap_rejected(self):
        for bad in (b"png",struct.pack(">HH",4000,10),b"\0"*4,struct.pack(">HH",1,1)+b"x"*4):
            self.publish()
            (self.folder/"pixels").write_bytes(bad)
            self.assertEqual(self.choose(),self.stock)

    def test_fail_closed_to_original(self):
        self.publish()
        (self.state/"owner").write_text(str(self.uid+1))
        self.assertEqual(self.choose(),self.stock)
        (self.state/"owner").write_text(str(self.uid))
        (self.folder/"active").chmod(0o666)
        self.assertEqual(self.choose(),self.stock)
        (self.folder/"active").unlink()
        (self.folder/"active").symlink_to(self.photo)
        self.assertEqual(self.choose(),self.stock)
        publisher.withdraw(self.folder)
        self.assertTrue(self.photo.exists())

    def test_config_ownership(self):
        configure.configure(self.state,self.uid,os.getgid())
        with self.assertRaises(ValueError):
            configure.configure(self.state,self.uid+1,os.getgid())
        self.publish()
        configure.disable(self.state)
        self.assertEqual(self.choose(),self.stock)
        self.assertFalse(self.state.exists())
        self.assertFalse(self.publish())

    def test_existing_profile_survives_upgrade(self):
        self.publish("light", glass=101, refraction=38, reflections=57)
        paths = (self.state/"owner", self.folder/"active", self.folder/"pixels")
        before = {p: (p.stat().st_ino, p.read_bytes()) for p in paths}
        # An in-place pacman upgrade only replaces files under /usr. The
        # installer revalidates the existing state with the same desktop UID.
        configure.configure(self.state, self.uid, os.getgid())
        self.assertEqual(before, {p: (p.stat().st_ino, p.read_bytes()) for p in paths})
        self.assertEqual(self.choose(), self.custom)
        visual = (self.runtime/"visual.ini").read_text().splitlines()
        for field in ("light=1", "glass=101", "refraction=38", "reflections=57"):
            self.assertIn(field, visual)

    def test_package_contains_clock_sources(self):
        out = self.root/"source"
        subprocess.run(["bash", HERE/"package.sh", out], check=True, stdout=subprocess.DEVNULL)
        archive = out/"saikot1-visuals.tar.gz"
        build = (out/"PKGBUILD").read_text()
        self.assertIn(hashlib.sha256(archive.read_bytes()).hexdigest(), build)
        fields = dict(line.split("=", 1) for line in build.splitlines() if line.startswith(("pkgver=", "pkgrel=")))
        self.assertIn(f'$name-{fields["pkgver"]}-{fields["pkgrel"]}-x86_64.pkg.tar.zst',
                      (HERE/"setup.sh").read_text())
        with tarfile.open(archive) as source:
            notice = "saikot1/optics/LICENSE.cutefish"
            self.assertEqual(source.extractfile(notice).read(), (HERE.parents[1]/notice).read_bytes())
            self.assertIn("BSD-3-Clause", build)
            self.assertIn("usr/share/licenses/$pkgname/LICENSE.cutefish", build)
            for name in ("LoginBackdrop.qml", "GlassProfile.qml", "GlassClock.qml", "ClockDate.qml", "Inter-SemiBold.ttf", "Inter-Regular.ttf",
                         "LICENSE.Inter", "clock.frag", "glass.glsl", "glass.vert"):
                item = Path("saikot1/surfaces/glass/contents/ui")/name
                self.assertEqual(source.extractfile(str(item)).read(), (HERE.parents[1]/item).read_bytes())
            prepare = source.extractfile("saikot1/plasmalogin/prepare.py").read()
            for path in ("sddm/theme/LoginGlyph.qml", "plasmalogin/LoginAction.qml"):
                self.assertEqual(source.extractfile("saikot1/"+path).read(),
                                 (HERE.parent/path).read_bytes())
                self.assertIn(("qml/"+Path(path).name).encode(), prepare)
            self.assertIn(b"qml/GlassClock.qml", prepare)
            self.assertIn(b"qml/clock.frag.qsb", prepare)
            self.assertIn(b"qml/glass.vert.qsb", prepare)
            for name in ("Glass.qml", "GlassClock.qml", "FormGlass.qml"):
                folder = ("sddm/theme" if name == "FormGlass.qml" else "surfaces/glass/contents/ui")
                qml = source.extractfile("saikot1/"+folder+"/"+name).read()
                self.assertIn(b'vertexShader: Qt.resolvedUrl("glass.vert.qsb")', qml)

    def test_glass_stages_link_on_gles_and_desktop(self):
        # A successful standalone bake did not catch the GLES 100/300
        # mismatch between Qt's default vertex stage and our fragments.
        qsb = next((shutil.which(cmd) for cmd in ("qsb6", "/usr/lib/qt6/bin/qsb", "qsb")
                    if shutil.which(cmd)), None)
        linker = shutil.which("glslangValidator") or shutil.which("glslang")
        if not (qsb and linker):
            self.skipTest("Requires Qt Shader Tools and glslang")
        glass = HERE.parent/"surfaces/glass/contents/ui"
        shaders = [glass/"glass.vert", glass/"clock.frag", glass/"crystal.frag",
                   glass/"lens.frag", HERE.parent/"sddm/theme/form.frag"]
        def run(*args):
            result = subprocess.run(args, cwd=self.root, capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for shader in shaders:
            batch = ["-b"] if shader.suffix == ".vert" else []
            run(qsb, *batch, "--glsl", "300 es,330,150", "-o", shader.name+".qsb", shader)
        for api in ("300es", "150", "330"):
            for frag in shaders[1:]:
                run(qsb, "-x", "glsl,"+api, "-o", frag.name, frag.name+".qsb")
            for batch in ([], ["-b"]):
                run(qsb, *batch, "-x", "glsl,"+api, "-o", "glass.vert", "glass.vert.qsb")
                for frag in shaders[1:]:
                    with self.subTest(api=api, batch=bool(batch), fragment=frag.name):
                        run(linker, "-l", "glass.vert", frag.name)

    def test_input_logic_unchanged(self):
        source=(HERE/"prepare.py").read_text()
        self.assertNotIn("onLoginRequest",source)
        self.assertNotIn("passwordBox.text",source)
        self.assertNotIn("GreeterProxy",source)
        self.assertNotIn("Authenticator",source)
        self.assertNotIn("border.width", (HERE.parent/"sddm/theme/FormGlass.qml").read_text())

    def test_desktop_service(self):
        import desktop
        import surfaces
        import accent
        daemon=Mock()
        daemon.mode="normal"
        daemon.shellowner=True
        daemon.kwinowner=None
        daemon.pref=engine.DEFAULTS.copy()
        daemon.lastError=""
        daemon.surfaces=lambda enabled: desktop.Desktop.surfaces(daemon,enabled)
        daemon.report.side_effect=AssertionError
        original=publisher.publish
        withdraw=publisher.withdraw
        with patch.object(publisher,"available",return_value=True), \
             patch.object(publisher,"withdraw",side_effect=lambda:withdraw(self.folder)), \
             patch.object(publisher,"publish",side_effect=lambda t,p,f,**kw:original(t,p,f,self.folder,**kw)), \
             patch.object(accent,"wallpaper",return_value=self.photo),patch.object(surfaces,"sync",return_value={}):
            for variant in ("light","dark",""):
                daemon.theme=variant
                desktop.Desktop.sync(daemon)
                self.assertEqual(self.choose(), self.custom if variant else self.stock)
            daemon.theme="light"
            for enabled in (True,False,True):
                daemon.pref["loginScreen"]=enabled
                desktop.Desktop.sync(daemon)
                self.assertEqual(self.choose(),self.custom if enabled else self.stock)

if __name__=="__main__":
    unittest.main()
