#!/usr/bin/python3 -I
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the deployer against a disposable root and a fake Limine backend only."""
import contextlib
import importlib.util
import io
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch
import zlib


spec = importlib.util.spec_from_file_location("saikot1_boot", Path(__file__).with_name("system.py"))
boot = importlib.util.module_from_spec(spec)
spec.loader.exec_module(boot)

ORIGINAL = b"[Daemon]\nUseSimpledrm=1\nTheme=cachyos-bootanimation\n#Theme=fade-in\n"
TEMPLATE = (b"[Plymouth Theme]\nName=Default\nDescription=CachyOS\nModuleName=two-step\n"
            b"[two-step]\nImageDir=/usr/share/plymouth/themes/cachyos-bootanimation\n"
            b"BackgroundStartColor=0x000000\nBackgroundEndColor=0x000000\n")
MACHINE = "a" * 32
KERNELS = ["linux-cachyos", "linux-cachyos-lts", "linux-cachyos-eac"]


def put(path, data=b"fixture"):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    return path


def chunk(name, data):
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))


def frame(i):
    pixels = bytes([0, i, 0, 0, 255]) + bytes(300*1201-5)
    header = struct.pack(">IIBBBBB", 300, 300, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(pixels, 1)) + chunk(b"IEND", b""))


FRAMES = [frame(i) for i in range(60)]


class FakeDeployment(boot.Deployment):
    def __init__(self, base):
        root = base/"root"
        root.mkdir()
        super().__init__(root)
        assert not self.live
        put(root/"etc/os-release", b"ID=cachyos\n")
        put(root/"proc/cmdline", b"quiet splash")
        put(root/"etc/mkinitcpio.conf", b"HOOKS=(systemd plymouth filesystems)")
        put(root/"etc/limine-entry-tool.conf", b"ENABLE_UKI=no\nMKINITCPIO_FALLBACK=linux-cachyos-eac\n")
        put(root/"etc/default/limine", b'ESP_PATH="/boot"\n')
        put(root/"etc/machine-id", MACHINE.encode())
        put(root/boot.CONFIG, ORIGINAL)
        (root/"var/lib").mkdir(parents=True)
        for file in (boot.GENERATOR, boot.LIST, boot.SELECTOR, "/usr/bin/mkinitcpio",
                     "/usr/bin/limine-entry-tool", "/usr/bin/pacman", "/usr/lib/limine/limine-entry-tool",
                     "/usr/lib/plymouth/two-step.so",
                     "/usr/lib/initcpio/install/plymouth", "/usr/share/libalpm/scripts/limine-mkinitcpio-install"):
            put(root/file.lstrip("/"))
        self.stock = root/boot.THEMES/boot.STOCK
        put(self.stock/(boot.STOCK+".plymouth"), TEMPLATE)
        self.package_dir = base/"unprivileged"/"saikot1"
        descriptor = (TEMPLATE.replace(b"Default", b"Saiko T1")
                      .replace(b"Description=CachyOS", b"Description=Saiko T1 for CachyOS")
                      .replace(b"/cachyos-bootanimation", b"/saikot1")
                      .replace(b"0x000000", b"0x202020", 1).replace(b"0x000000", b"0x101010"))
        put(self.package_dir/"saikot1.plymouth", descriptor)
        for name in boot.INPUTS:
            put(self.stock/name)
            put(self.package_dir/name)
        for i, data in enumerate(FRAMES):
            put(self.package_dir/f"throbber-{i:02d}.png", data)
        self.paths = []
        for i, name in enumerate(KERNELS):
            module = root/"usr/lib/modules"/str(i)
            put(module/"pkgbase", name.encode())
            put(module/"vmlinuz")
            put(module/"modules.builtin")
            self.paths.append(root/"boot"/MACHINE/name/"initramfs")
        self.paths.append(self.paths[-1].with_name("initramfs-fallback"))
        self.calls = []
        self.actions = []
        self.generate(None)

    def generate(self, fault):
        theme = boot.selected(self.config.read_bytes())[1].decode()
        names = boot.FILES if theme == "saikot1" else boot.INPUTS | {boot.STOCK+".plymouth","throbber-00.png"}
        lines = ["/etc/plymouth/plymouthd.conf", "./usr/lib/plymouth/two-step.so"]
        lines += [f"{boot.THEMES}/{theme}/{name}" for name in sorted(names)]
        conf = [f"module_path: boot():/{path.relative_to(self.root/'boot')}#abcd" for path in self.paths]
        put(self.root/"boot/limine.conf", "\n".join(conf).encode())
        for path in self.paths:
            put(path, "\n".join(lines).encode())
            if fault == "generator":
                raise OSError("fake failure after first image")
        if fault == "missing":
            self.paths[-1].write_bytes(b"broken")
        if fault == "interrupt":
            raise KeyboardInterrupt

    def call(self, *args):
        if args == (boot.SELECTOR,):
            return boot.selected(self.config.read_bytes())[1] + b"\n"
        if args[0:2] == (boot.LIST, "--list") and Path(args[2]) in self.paths:
            return Path(args[2]).read_bytes()
        if args == (boot.GENERATOR,):
            self.calls.append(boot.selected(self.config.read_bytes())[1])
            return self.generate(self.actions.pop(0) if self.actions else None)
        raise AssertionError(f"Unexpected system command {args}")


class BootTests(unittest.TestCase):
    def setUp(self):
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
        stack.enter_context(contextlib.redirect_stderr(io.StringIO()))
        stack.enter_context(patch.object(boot.subprocess, "run", side_effect=AssertionError("real subprocess")))
        base = Path(stack.enter_context(tempfile.TemporaryDirectory())).resolve()
        self.d = FakeDeployment(base)
        self.package = self.d.package_dir

    def install(self):
        self.d.run("install", self.package)

    def assert_restored(self):
        self.assertEqual(self.d.config.read_bytes(), ORIGINAL)
        self.assertFalse(self.d.theme.exists())
        self.assertFalse(self.d.active.exists())
        for path in self.d.paths:
            self.assertNotIn(b"saikot1", path.read_bytes())

    def test_roundtrip(self):
        d = self.d
        d.run("plan", self.package)
        self.assertFalse(d.state.exists())
        initial = {p: p.read_bytes() for p in [d.config, d.root/"boot/limine.conf", *d.paths]}
        self.install()
        d.run("verify")
        self.install()
        self.assertEqual(len(d.calls), 1)
        self.assertEqual(set(p.name for p in d.theme.iterdir()), boot.FILES)
        self.assertEqual(d.theme.stat().st_mode & 0o777, 0o755)
        self.assertEqual(d.state.stat().st_mode & 0o777, 0o700)
        backup, = d.state.glob("backup-*")
        for path, data in initial.items():
            self.assertEqual((backup/path.relative_to(d.root)).read_bytes(),data)
        d.run("restore")
        self.assert_restored()
        self.assertTrue(backup.is_dir())
        self.assertEqual(len(d.calls), 2)

    def test_preserve_other_config_and_recovery_without_splash(self):
        self.install()
        self.d.config.write_bytes(self.d.config.read_bytes()+b"ShowDelay=3\n")
        (self.d.root/"proc/cmdline").write_bytes(b"quiet")
        self.d.run("restore")
        self.assertEqual(self.d.config.read_bytes(), ORIGINAL+b"ShowDelay=3\n")

    def test_partial_failure_and_interruption(self):
        for fault in ("generator", "missing", "interrupt"):
            with self.subTest(fault=fault):
                self.d.actions = [fault]
                with self.assertRaisesRegex(boot.Refuse, boot.ui("rollback verified", "возврат проверен")):
                    self.install()
                self.assert_restored()

    def test_recover_after_second_failure(self):
        d = self.d
        d.actions = ["generator", "generator"]
        with self.assertRaisesRegex(boot.Refuse, boot.ui("Do not reboot", "Не перезагружайтесь")):
            self.install()
        self.assertTrue(d.active.exists() and d.theme.exists())
        d.paths[-1].unlink()
        d.run("restore")
        self.assert_restored()

    def test_foreign_files_protected(self):
        marker = put(self.d.theme/"mine")
        with self.assertRaises(boot.Refuse):
            self.install()
        self.assertEqual(marker.read_bytes(), b"fixture")
        self.assertFalse(self.d.calls)

    def test_tamper_detected(self):
        self.install()
        put(self.d.theme/"bullet.png", b"changed")
        for action in ("verify", "restore"):
            with self.assertRaises(boot.Refuse):
                self.d.run(action)
        self.assertTrue(self.d.active.exists())
        self.assertEqual(len(self.d.calls), 1)

    def test_bad_image_or_frame_or_descriptor(self):
        for file in ("throbber-00.png","bullet.png","saikot1.plymouth"):
            p = self.package/file
            data = p.read_bytes()
            p.write_bytes(data[:-1]+b"!")
            with self.assertRaises(boot.Refuse):
                self.install()
            p.write_bytes(data)
        self.d.paths[-1].write_bytes(b"invalid")
        with self.assertRaises(boot.Refuse):
            self.install()
        self.assertFalse(self.d.calls)
        self.assert_restored()

    def test_links_and_fifo(self):
        source = self.package/"entry.png"
        target = self.package.parent/"outside"
        source.rename(target)
        for kind in ("symlink", "hardlink", "fifo"):
            if kind == "fifo":
                os.mkfifo(source)
            elif kind == "symlink":
                source.symlink_to(target)
            else:
                source.hardlink_to(target)
            with self.assertRaises(boot.Refuse):
                self.install()
            source.unlink()
        target.rename(source)
        link = self.package.parent.parent/"alias"
        link.symlink_to(self.package.parent)
        with self.assertRaises(OSError):
            self.d.run("install",link/"saikot1")
        self.assertFalse(self.d.calls)

    def test_unsafe_esp_recovery(self):
        self.install()
        image = self.d.paths[0]
        image.unlink()
        image.symlink_to(self.d.config)
        with self.assertRaises(boot.Refuse):
            self.d.run("restore")
        self.assertEqual(len(self.d.calls), 1)
        self.assertIn(b"Theme=saikot1",self.d.config.read_bytes())

    def test_refuse_unsupported_stack(self):
        for name, value in (("etc/limine-entry-tool.conf", b"ENABLE_UKI=yes"),
                            ("etc/limine-entry-tool.conf", b"ENABLE_UKI=no\nMKINITCPIO_FALLBACK=no"),
                            ("etc/mkinitcpio.conf", b"HOOKS=(systemd filesystems)"),
                            ("proc/cmdline", b"quiet"),
                            (boot.CONFIG, ORIGINAL+b"Theme=another\n")):
            path = self.d.root/name
            old = path.read_bytes()
            path.write_bytes(value)
            with self.assertRaises(boot.Refuse):
                self.install()
            path.write_bytes(old)
        put(self.d.root/"var/lib/pacman/db.lck")
        with self.assertRaises(boot.Refuse):
            self.install()
        self.assertFalse(self.d.calls)
        self.assert_restored()


if __name__ == "__main__":
    unittest.main(verbosity=2)
