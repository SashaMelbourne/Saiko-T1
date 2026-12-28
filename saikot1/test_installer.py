"""Check the Desktop archive, launcher and frontend without changing a real profile."""
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

from distribution import compatibility, links, update

HERE = Path(__file__).resolve().parent
DIST = HERE/"distribution"


class InstallerTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="Проверка Saiko T1 ")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.env = dict(HOME=tmp.name, LANG="C.UTF-8", PATH="/usr/bin", QT_QPA_PLATFORM="offscreen",
                        DBUS_SESSION_BUS_ADDRESS="unix:path=/no-session",
                        DBUS_SYSTEM_BUS_ADDRESS="unix:path=/no-system")

    def test_links(self):
        source = self.root/"release"
        source.mkdir()
        (source/"assets").mkdir()
        (source/"assets/icon").write_text("image")
        (source/"dir").symlink_to("assets")
        (source/"assets/alias").symlink_to("../assets/icon")
        links.make_index(source)
        work = self.root/"copy"
        links.prepare(source, work)
        self.assertFalse(work.exists())
        for name in ("dir", "assets/alias"):
            link = source/name
            target = os.readlink(link)
            link.unlink()
            link.write_text(target)
        links.prepare(source, work)
        self.assertEqual((work/"dir/alias").read_text(), "image")
        self.assertTrue((work/"dir").is_symlink())
        self.assertFalse((source/"dir").is_symlink())
        (source/"dir").write_text("other")
        with self.assertRaises(ValueError):
            links.prepare(source, self.root/"bad")
        for name, target in [("../dir", "foo"), ("dir", "../outside"), ("a", "/absolute")]:
            with self.assertRaises(ValueError):
                links.validate(name, target)

    def test_upload(self):
        shutil.copy2(DIST/"upload.sh", self.root/"install.sh")
        data = io.BytesIO()
        with tarfile.open(fileobj=data, mode="w:gz") as archive:
            script = b'echo "$1" > "$HOME/result"'
            info = tarfile.TarInfo("install.sh")
            info.size = len(script)
            archive.addfile(info, io.BytesIO(script))
        part = self.root/"saiko-t1.part000"
        part.write_bytes(data.getvalue())
        (self.root/"SHA256SUMS").write_text(hashlib.sha256(data.getvalue()).hexdigest()+"  saiko-t1.part000\n")
        cmd = ["bash", self.root/"install.sh", "--light"]
        subprocess.run(cmd, check=True, env=self.env)
        self.assertEqual((self.root/"result").read_text(), "--light\n")
        (self.root/"result").unlink()
        part.write_bytes(b"corrupt")
        self.assertNotEqual(subprocess.run(cmd, env=self.env, capture_output=True).returncode, 0)
        self.assertFalse((self.root/"result").exists())
        self.assertFalse(list((self.root/".cache").glob("saikot1-unpack.*")))
        digest = hashlib.sha256(data.getvalue()).hexdigest()
        header = (DIST/"upload.sh").read_text().replace("payload=''", f"payload='{digest}'")
        setup = self.root/"Один файл.sh"
        setup.write_bytes(header.encode()+b"__SAIKOT1_ARCHIVE__\n"+data.getvalue())
        subprocess.run(["bash", setup, "--dark"], check=True, env=self.env)
        self.assertEqual((self.root/"result").read_text(), "--dark\n")
        setup.write_bytes(setup.read_bytes()[:-1])
        broken = subprocess.run(["bash", setup, "--light"], env=self.env, capture_output=True)
        self.assertNotEqual(broken.returncode, 0)
        self.assertEqual((self.root/"result").read_text(), "--dark\n")

    @patch.dict(os.environ, LC_ALL="C.UTF-8")
    def test_distribution_notice(self):
        release = "platform.freedesktop_os_release"
        for distro in ("cachyos", "arch"):
            with patch(release, return_value={"ID": distro}):
                self.assertEqual(compatibility.distribution_notice(), "")
                self.assertIn(distro, compatibility.distribution_notice(check=True))
        for info in ({"ID": "ubuntu", "VERSION_ID": "26.04"},
                     {"ID": "nixos", "VERSION_ID": "26.11"},
                     {"ID": "fedora", "VERSION_ID": "45", "VARIANT_ID": "kde"}):
            with patch(release, return_value=info), patch.dict(os.environ, XDG_CURRENT_DESKTOP="KDE"):
                self.assertEqual(compatibility.distribution_notice(), "")
                self.assertIn("Detected", compatibility.distribution_notice(check=True))
        with patch(release, return_value={"ID": "ubuntu", "VERSION_ID": "26.04"}), \
                patch.dict(os.environ, XDG_CURRENT_DESKTOP="ubuntu:GNOME"):
            self.assertIn("Only Kubuntu", compatibility.distribution_notice())
        bazzite = {"ID": "bazzite", "VERSION_ID": "45", "VARIANT": "KDE"}
        with patch(release, return_value=bazzite), patch.dict(os.environ, self.env, clear=True):
            self.assertIn("--bazzite --check", compatibility.distribution_notice())
            os.environ["SAIKOT1_BAZZITE_BUILD"] = "1"
            self.assertIn("toolchain active", compatibility.distribution_notice(check=True))
        for info in ({"ID": "ubuntu", "VERSION_ID": "24.04"},
                     {"ID": "fedora", "VERSION_ID": "45", "VARIANT_ID": "workstation"},
                     {"ID": "fedora", "VERSION_ID": "44", "VARIANT_ID": "kde"},
                     {"ID": "nixos", "VERSION_ID": "26.05"}, dict(bazzite, VARIANT="GNOME")):
            with patch(release, return_value=info):
                self.assertIn("unsupported", compatibility.distribution_notice())
        with patch(release, return_value={"ID": "other", "ID_LIKE": "arch"}):
            self.assertIn("unsupported", compatibility.distribution_notice(check=True))
        with patch(release, side_effect=OSError):
            self.assertIn("Could not identify", compatibility.distribution_notice())

    def test_release_check(self):
        release = {"draft": False, "prerelease": False, "tag_name": "v1.10.0",
                   "assets": [{"name": update.SETUP, "state": "uploaded", "size": 6,
                               "browser_download_url": update.asset_url("1.10.0"),
                               "digest": "sha256:" + "a"*64}]}
        def response(url):
            self.assertEqual(url, "https://api.github.com/repos/SashaMelbourne/Saiko-T1/releases/latest")
            return io.BytesIO(json.dumps(release).encode())
        with patch.object(update, "request", side_effect=response), \
                patch.object(update, "installed", return_value=["1.9.9"]*2) as local:
            self.assertEqual(update.latest()["version"], "1.10.0")
            local.return_value = ["1.10.0"]*2
            self.assertNotIn("version", update.latest())
            local.return_value = ["1.6.1"]*2
            release["assets"][0]["browser_download_url"] = "https://example.org/setup"
            with self.assertRaises(ValueError):
                update.latest()
            release["tag_name"] = "v1.10.0-rc1"
            with self.assertRaises(ValueError):
                update.latest()

    def test_verified_installer(self):
        digest = "sha256:" + hashlib.sha256(b"tested").hexdigest()
        with patch.dict(os.environ, self.env, clear=True), patch.object(update, "request") as get:
            get.return_value = io.BytesIO(b"tested")
            received = []
            path = update.download("1.6.2", digest, 6, received.append)
            self.assertEqual(received[-1], 100)
            for bad in (b"tamper", b"test", b"tested!"):
                get.return_value = io.BytesIO(bad)
                with self.assertRaises(ValueError):
                    update.download("1.6.2", digest, 6, received.append)
                self.assertEqual(path.read_bytes(), b"tested")
                self.assertEqual(list(path.parent.iterdir()), [path])

    def test_dialog(self):
        flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "Qt6Widgets", "Qt6Test"], text=True).split()
        subprocess.run(["g++", "-std=c++20", "-fPIC", DIST/"test_setup.cpp", "-o", self.root/"check", *flags], check=True)
        (self.root/"stub-backend").touch()
        (self.root/"saikot1").mkdir()
        (self.root/"saikot1/kit").symlink_to(HERE/"kit")
        (self.root/"saikot1/desktop").symlink_to(HERE/"desktop")
        (self.root/"saikot1/install.py").write_text("""
from pathlib import Path
import sys
print("::saikot1::3 Checking dependencies", flush=True)
print("::saikot1::")
print("::saikot1::oops invalid")
print("::saikot1::101 out of range")
print("::saikot1::-1 negative")
print("::saikot1::42")
print("::saikot1::25 Copying files")
if not Path("args").exists():
    Path("args").touch()
    sys.exit("failed")
Path("args").write_text(" ".join(sys.argv[1:]))
""")
        for locale in ("en_US.UTF-8", "ru_RU.UTF-8", "de_DE.UTF-8"):
            with self.subTest(locale=locale):
                (self.root/"args").unlink(missing_ok=True)
                subprocess.run([self.root/"check"], env=dict(self.env, LANG=locale),
                               cwd=self.root, timeout=30, check=True)

    def test_languages(self):
        for env, ru in (({}, False), ({"LANG": "ru_RU.UTF-8"}, True), ({"LANG": "ru_KZ"}, True),
                        ({"LANG": "de_DE.UTF-8", "LANGUAGE": "ru"}, False),
                        ({"LANG": "ru", "LC_MESSAGES": "fr_FR.UTF-8"}, False),
                        ({"LC_ALL": "C", "LC_MESSAGES": "ru"}, False),
                        ({"LC_ALL": "ru_RU.UTF-8", "LC_MESSAGES": "C"}, True)):
            with self.subTest(env=env):
                child = self.env | env
                with patch.dict(os.environ, child, clear=True), patch.object(compatibility, "system", return_value={"ID":"arch"}):
                    self.assertIn("Обнаружена" if ru else "Detected", compatibility.distribution_notice(check=True))
                help_text = subprocess.check_output([sys.executable, "-B", HERE/"install.py", "--help"], env=child, text=True)
                self.assertIn("обновить обе темы" if ru else "update an installed Desktop", help_text)
                result = subprocess.run(["bash", DIST/"upload.sh", "--check"], env=child, capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Проверяю файлы" if ru else "Checking Saiko T1 files", result.stdout)
                if not ru:
                    self.assertNotRegex(help_text + result.stdout, "[А-Яа-яЁё]")

    def test_update_isolated(self):
        # The KCM uses isolated mode, which excludes the script directory.
        for name in ("update.py", "language.py"):
            shutil.copy2(DIST/name, self.root/name)
        result = subprocess.check_output([sys.executable, "-I", "-B", self.root/"update.py", "--local"],
                                         env=self.env, cwd=HERE.parent, text=True)
        self.assertEqual(json.loads(result)["package"], update.versions(HERE.parent)[0])

    def test_installed_language(self):
        target = self.root/"desktop"
        target.mkdir()
        shutil.copy2(DIST/"language.py", target/"language.py")
        for name in ("engine.py", "optics.py"):
            shutil.copy2(HERE/"desktop"/name, target/name)
        for cwd, stmt in [(target, "import optics"), (self.root, "from desktop import optics")]:
            for locale, expected in (("ru_RU.UTF-8", "Да"), ("en_US.UTF-8", "Yes"), ("C.UTF-8", "Yes")):
                script = stmt + '; print(optics.ui("Yes", "Да"))'
                output = subprocess.check_output([sys.executable, "-B", "-c", script],
                                                 cwd=cwd, env=dict(self.env, LANG=locale), text=True)
                self.assertEqual(output.strip(), expected)

    def test_cli(self):
        subprocess.run([sys.executable, "-B", __file__, "cli"], env=self.env, check=True)

    def test_session_needs_kwin_effects(self):
        with patch.dict(os.environ, self.env, clear=True):
            import install as app
        error = subprocess.CalledProcessError(2, ["qdbus6"])
        with patch.object(app, "run") as run:
            run.side_effect = ["Version=262", "org.kde.plasma.desktop", error]
            with self.assertRaisesRegex(SystemExit, "KWin"):
                app.check_session()
            run.assert_called_with(app.QDBUS, "org.kde.KWin", "/Effects",
                                   "org.freedesktop.DBus.Properties.Get", "org.kde.kwin.Effects", "listOfEffects")
            run.side_effect = ["Version=262", "org.kde.plasma.desktop", "blur"]
            app.check_session()
            run.side_effect = error
            with self.assertRaisesRegex(SystemExit, "systemd"):
                app.check_session()

    def test_plasma_extras(self):
        from runner.install import MODULE, plasma_extras
        module = self.root/MODULE
        module.mkdir(parents=True)
        meta = module/"qmldir"
        for text in ("", "SearchField 2.0 SearchField.qml", "prefer :/qt/qml/org/kde/plasma/extras/"):
            meta.write_text(text)
            with self.assertRaises(RuntimeError):
                plasma_extras(self.root)
        meta.write_text("prefer :/qt/qml/org/kde/plasma/extras/\nSearchField 2.0 SearchField.qml")
        self.assertEqual(plasma_extras(self.root)[0], module)

    def test_readonly_union(self):
        with patch.dict(os.environ, self.env, clear=True):
            import install as app
        base = self.root/"store"
        css = base/"contents/css"
        css.mkdir(parents=True)
        (base/"metadata.json").write_text('{"name":"Breeze"}')
        (css/"style.css").write_text("/* stock */")
        for source in (base/"metadata.json", css/"style.css"):
            source.chmod(0o444)
        for folder in (css, css.parent, base):
            self.addCleanup(folder.chmod, 0o755)
            folder.chmod(0o555)
        target = self.root/"union/styles/saiko-t1"
        with patch.object(app, "HAS_UNION", True), patch.object(app, "UNION_BASE", base), \
                patch.object(app, "DATA", self.root):
            app.install_union()
            local = target/"contents/css/style.css"
            self.assertTrue(local.read_text().startswith("/* stock */\n"))
            self.assertEqual(json.loads((target/"metadata.json").read_text())["name"], "Saiko T1")
            local.chmod(0o444)
            local.parent.chmod(0o555)
            app.install_union()
            local.unlink()
            local.symlink_to(css/"style.css")
            with self.assertRaisesRegex(ValueError, "link preserved"):
                app.install_union()
        self.assertEqual((css/"style.css").read_text(), "/* stock */")
        self.assertEqual(json.loads((base/"metadata.json").read_text())["name"], "Breeze")

    def test_nixos_login_plugin_path(self):
        from windows.widgets import plugin_environment
        login = self.root/"plasma-workspace/env/65-saiko-t1.sh"
        manager = self.root/"environment.d/65-saiko-t1.conf"
        with patch.dict(os.environ, self.env, clear=True):
            plugin_environment(self.root, True)
            self.assertFalse(login.exists())
            os.environ["SAIKOT1_NIX_TOOLS"] = "/nix/store/tools"
            for _ in range(2):
                plugin_environment(self.root, True)
            self.assertTrue(os.access(login, os.X_OK))
            result = subprocess.check_output(["sh", "-c", '. "$1" && echo "$QT_PLUGIN_PATH"', "sh", login],
                                             env=dict(self.env, QT_PLUGIN_PATH="/keep"), text=True)
            self.assertEqual(result.strip(), f"{self.root}/.local/lib/qt6/plugins:/keep")
            plugin_environment(self.root, False)
            self.assertFalse(login.exists())
            plugin_environment(self.root, True)
            login.write_text("# user content")
            with self.assertRaises(ValueError):
                plugin_environment(self.root, True)
            plugin_environment(self.root, False)
            self.assertEqual(login.read_text(), "# user content")
            self.assertFalse(manager.exists())

    def test_nixos_krunner(self):
        import runner
        with patch.dict(os.environ, self.env, clear=True), patch.object(runner, "reload_unit"):
            qml, drop, text = runner.paths(self.root, self.root)
            self.assertNotIn("QML2_IMPORT_PATH", text)
            os.environ["SAIKOT1_NIX_TOOLS"] = "/nix/store/tools"
            qml.mkdir(parents=True)
            (qml/".saikot1").touch()
            runner.sync(self.root, self.root, True)
            for key in ("QML_IMPORT_PATH", "QML2_IMPORT_PATH"):
                self.assertIn(f'Environment="{key}={qml}"', drop.read_text())
            runner.sync(self.root, self.root, False)
            self.assertFalse(drop.exists())

    def test_restore_watcher(self):
        with patch.dict(os.environ, self.env, clear=True):
            import install as app
        for active in (False, True):
            for enabled in (False, True):
                for failed in (False, True):
                    with self.subTest(active=active, enabled=enabled, failed=failed), \
                            patch.object(app.subprocess, "call", side_effect=[int(not active), int(not enabled)]), \
                            patch.object(app, "run") as run, patch.object(app, "_restore") as restore:
                        if failed:
                            restore.side_effect = RuntimeError("failed switch")
                            with self.assertRaises(RuntimeError):
                                app.restore()
                        else:
                            app.restore()
                        restore.assert_called_once_with()
                        expected = ["stop"] if active else []
                        if active and enabled and failed:
                            expected.append("start")
                        self.assertEqual([x.args for x in run.call_args_list],
                                         [("systemctl", "--user", action, app.WATCH) for action in expected])

    @patch.dict(os.environ, LC_ALL="ru_RU.UTF-8")
    def test_plasma_dialog_probe(self):
        with patch.dict(os.environ, self.env, clear=True):
            import install as app
        ready = "qml: SAIKOT1_DIALOG_READY\n"
        warning = "Member visible of the object PlasmaQuick::Dialog overrides a member of the base object."
        with patch.object(app.shutil, "which", return_value="/usr/bin/qml6") as which, \
                patch.object(app.subprocess, "run") as run:
            for code, output, expected in (
                (0, warning + "\n" + ready, "Qt предупреждает"),
                (0, "Other Qt warning\n" + ready, "без предупреждения"),
                (0, "", "не удалось"),
                (1, ready, "не удалось"),
            ):
                with self.subTest(code=code, output=output):
                    run.return_value = subprocess.CompletedProcess([], code, output)
                    self.assertIn(expected, app.check_plasma_dialog())
            self.assertEqual(run.call_args.kwargs["env"]["QT_QPA_PLATFORM"], "offscreen")
            self.assertFalse(Path(run.call_args.kwargs["cwd"]).exists())
            run.side_effect = subprocess.TimeoutExpired("qml6", 6)
            self.assertIn("не завершилась", app.check_plasma_dialog())
            run.side_effect = OSError()
            self.assertIn("не удалось", app.check_plasma_dialog())
            which.return_value = None
            run.reset_mock()
            self.assertIn("qml6", app.check_plasma_dialog())
            run.assert_not_called()


def cli():
    import install as app
    import profile_switch as profile
    assert app.STATE.is_relative_to(Path.home()) and os.getenv("DBUS_SESSION_BUS_ADDRESS") == "unix:path=/no-session"
    with patch.object(app, "preflight"), patch.object(app, "check_plasma_dialog", return_value="probe") as probe, \
            patch.object(app, "install_assets") as assets, \
            patch.object(app, "watch"), patch.object(profile, "selected", return_value=profile.LIGHT), \
            patch.object(app, "run") as run:
        with patch("platform.freedesktop_os_release", return_value={"ID": "ubuntu"}), \
                patch("sys.stdout", new_callable=io.StringIO) as out:
            app.main(["--check"])
            assert "ubuntu is unsupported" in out.getvalue()
        assets.assert_not_called()
        probe.assert_called_once_with()
        assert not app.STATE.exists()
        app.main(["--install-only", "--keep-layout"])
        app.main(["--install-only"])
        assert profile.read(profile.PREFERENCES) == {"keep":True}
        run.assert_not_called()
        profile.put(profile.ACTIVE, {"variant":profile.LIGHT})
        app.main(["--light"])
        run.assert_not_called()
        with unittest.TestCase().assertRaises(SystemExit):
            app.main(["--dark"])
        run.assert_any_call("plasma-apply-lookandfeel", "--keep-auto", "--apply", profile.DARK)
        probe.assert_called_once_with()
        assets.reset_mock()
        run.reset_mock()
        check = unittest.TestCase()
        with check.assertRaisesRegex(SystemExit, "not installed"):
            app.main(["--update"])
        for theme in update.THEMES:
            path = app.DATA/"plasma/look-and-feel"/theme/"metadata.json"
            path.parent.mkdir(parents=True)
            profile.put(path, {"KPlugin":{"Id":theme, "Version":"1.6.1"}})
        with check.assertRaises(SystemExit):
            app.main(["--update", "--t1-layout"])
        with patch.object(update, "installed", return_value=["99.0.0"]*2), \
                check.assertRaisesRegex(SystemExit, "older"):
            app.main(["--update"])
        assets.assert_not_called()
        with patch.object(app, "watch", side_effect=RuntimeError), check.assertRaises(RuntimeError):
            app.main(["--update"])
        assert update.installed() == ["1.6.1"]*2
        assets.reset_mock()
        with patch.object(app, "enable", side_effect=AssertionError):
            app.main(["--update"])
        assets.assert_called_once_with(updating=True)
        run.assert_not_called()
        assert update.installed() == update.versions(app.ROOT)
        assert profile.read(profile.PREFERENCES) == {"keep":True}
        assert profile.read(profile.ACTIVE) == {"variant":profile.LIGHT}


if __name__ == "__main__":
    if sys.argv[1:] == ["cli"] and os.getenv("DBUS_SESSION_BUS_ADDRESS") == "unix:path=/no-session":
        cli()
    else:
        unittest.main()
