"""Portable menu icon and accent checks without touching the Plasma session."""
import base64
import json
from pathlib import Path
import shutil
import tempfile
import unittest

if __package__:
    from . import icon_accent, launchers
else:
    import icon_accent
    import launchers


class LauncherTest(unittest.TestCase):
    def test_existing_theme_names(self):
        with tempfile.TemporaryDirectory() as work:
            for suffix in ("", " Dark", " Light"):
                theme = Path(work) / ("Saiko-T1" + suffix.replace(" ", "-"))
                theme.mkdir()
                index = theme / "index.theme"
                old = f"[Icon Theme]\nName=Saiko Porcelain{suffix}\nInherits=local\n[Custom]\nName=keep\n"
                index.write_text(old)
                self.assertTrue(icon_accent.upgrade_name(theme))
                self.assertEqual(index.read_text(), old.replace("Saiko Porcelain", "Saiko T1"))
                self.assertFalse(icon_accent.upgrade_name(theme))
                index.write_text("[Icon Theme]\nName=Personal\n")
                self.assertFalse(icon_accent.upgrade_name(theme))
                self.assertEqual(index.read_text(), "[Icon Theme]\nName=Personal\n")
                index.unlink()
                index.symlink_to("custom")
                (theme/"custom").write_text(old)
                self.assertFalse(icon_accent.upgrade_name(theme))
                self.assertEqual(index.read_text(), old)

    def test_trash_places_upgrade(self):
        for theme in ('Saiko-T1-Dark', 'Saiko-T1-Light'):
            source = Path(__file__).resolve().parents[1] / theme
            with tempfile.TemporaryDirectory() as work:
                root = Path(work)
                for size in (22, 48):
                    folder = root / 'symbolic' / f'ui-{size}'
                    folder.mkdir(parents=True)
                    for key in ('user-trash', 'user-trash-full'):
                        rel = Path(f'{size}x{size}/places/{key}.png')
                        (root/rel).parent.mkdir(parents=True, exist_ok=True)
                        shutil.copyfile(source/rel, root/rel)
                        link = folder/(key+'.svg')
                        self.assertFalse((source/link.relative_to(root)).is_symlink())
                        self.assertFalse((source/link.relative_to(root)).exists())
                        if size == 22:
                            link.symlink_to(f'../places/{key}-symbolic.svg')
                        else:
                            encoded = base64.b64encode((root/rel).read_bytes()).decode()
                            link.write_text(f'<svg data-saikot1="places/{key}.png"><image href="data:image/png;base64,{encoded}"/></svg>')
                launchers.retire_trash_overrides(root)
                self.assertFalse(list((root/'symbolic').glob('ui-*/*.svg')))
                custom = root/'symbolic/ui-22/user-trash.svg'
                custom.symlink_to('custom.svg')
                custom_full = root/'symbolic/ui-48/user-trash-full.svg'
                custom_full.write_text('<svg/>')
                launchers.retire_trash_overrides(root)
                self.assertEqual(custom.readlink(), Path('custom.svg'))
                self.assertEqual(custom_full.read_text(), '<svg/>')

    def test_theme_buttons(self):
        for theme in ('Saiko-T1-Dark', 'Saiko-T1-Light'):
            source = Path(__file__).resolve().parents[1] / theme
            with tempfile.TemporaryDirectory() as work:
                root = Path(work)
                for file in ('index.theme', 'saikot1-palette.json'):
                    shutil.copyfile(source/file, root/file)
                for key, entry in launchers.BUTTONS.items():
                    originals = list(source.glob(f'*x*/apps/{key}.png'))
                    self.assertEqual(len(originals), 20)
                    for path in originals:
                        target = root/path.relative_to(source)
                        target.parent.mkdir(parents=True, exist_ok=True)
                        shutil.copyfile(path, target)
                        for alias in entry['aliases']:
                            link = path.with_name(alias+'.png')
                            self.assertEqual(link.readlink(), Path(path.name))
                            target.with_name(link.name).symlink_to(path.name)
                launchers.configure(root, {'ID':'arch'})
                self.assertEqual((root/'48x48/apps/distributor-logo.png').readlink(), Path('archlinux.png'))
                self.assertEqual((root/'48x48/apps/start-here.png').readlink(), Path('start-here-kde.png'))
                script = icon_accent.menu_refresh_script(root)
                for key in launchers.BUTTONS:
                    self.assertIn(json.dumps(key), script)
                for accent in [(164,48,70), (78,81,192), None]:
                    self.assertEqual(icon_accent.apply(root, accent), 100)
                    self.assertEqual(icon_accent.apply(root, accent), 0)
                for file in root.glob('*x*/apps/*.png'):
                    original = source/file.resolve().relative_to(root.resolve())
                    self.assertEqual(file.read_bytes(), original.read_bytes())

    def test_generic_logo(self):
        for system, key in [('arch','archlinux'), ('debian','debian'), ('fedora','fedora'),
                            ('cachyos','cachyos'), ('unknown',None)]:
            self.assertEqual(launchers.generic_names({'ID':system}).get('distributor-logo'), key)
