"""Simulate installation, an update and a launcher with custom artwork."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import shutil
import subprocess
import unittest
import shlex

if __package__:
    from . import game_icons as games
else:
    import game_icons as games


class SteamIcons(unittest.TestCase):
    def test_automatic_icons(self):
        src=Path(__file__).parent
        with TemporaryDirectory() as work:
            home=Path(work)
            data=home/"data"
            renderer=home/"game-render"
            headers=src.parent/games.THEMES[0]/"sources"
            flags=subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Gui"],text=True)
            subprocess.run(["g++","-std=c++20","-fPIC","-I",headers,src/"game.cpp",
                            "-o",renderer,*shlex.split(flags)],check=True)
            roots=[data/"icons"/n for n in games.THEMES]
            for root in roots:
                for size in games.SIZES:(root/f"{size}x{size}/apps").mkdir(parents=True)
                (root/"index.theme").write_text("[Icon Theme]")
                chart=root/"sources/artwork/Steam/chart.json"
                chart.parent.mkdir(parents=True)
                chart.write_text(json.dumps({"games":[{"appid":632470}]}))
            inputs=data/"icons/hicolor/256x256/apps"
            inputs.mkdir(parents=True)
            original=inputs/"steam_icon_730.png"
            art=headers.parent/"256x256/apps"
            shutil.copyfile(art/"helium.png",original)
            shutil.copyfile(original,inputs/"steam_icon_632470.png")
            self.assertEqual(games.sync(data,home,renderer),set(roots))
            self.assertFalse(games.sync(data,home,home/"must-not-run"))
            self.assertFalse((roots[0]/"64x64/apps/steam_icon_632470.png").exists())
            for root in roots:
                for side in games.SIZES:
                    apps=root/f"{side}x{side}/apps"
                    self.assertEqual((apps/"steam_app_730.png").readlink(),Path("steam_icon_730.png"))
                    self.assertEqual(int.from_bytes((apps/"steam_icon_730.png").read_bytes()[16:20],"big"),side)
            custom=roots[0]/"48x48/apps/steam_icon_730.png"
            custom.write_bytes(b"custom")
            other=roots[1]/"48x48/apps/steam_icon_730.png"
            before=other.read_bytes()
            shutil.copyfile(art/"cachyos.png",original)
            self.assertEqual(games.sync(data,home,renderer),set(roots))
            self.assertNotEqual(before,other.read_bytes())
            self.assertEqual(custom.read_bytes(),b"custom")
            self.assertEqual(original.read_bytes(),(art/"cachyos.png").read_bytes())
            self.assertFalse(games.sync(data,home,renderer))

            original.unlink()
            self.assertEqual(games.sync(data,home,renderer),set(roots))
            self.assertEqual(custom.read_bytes(),b"custom")
            self.assertFalse(other.exists())
            self.assertFalse(other.with_name("steam_app_730.png").is_symlink())
            self.assertTrue((inputs/"steam_icon_632470.png").is_file())
            self.assertFalse(games.sync(data,home,renderer))

    def test_only_custom_games_are_shipped(self):
        for theme in games.THEMES:
            root=Path(__file__).parents[1]/theme
            art=root/"sources/artwork/Steam"
            bundled=json.loads((art/"chart.json").read_text())["games"]
            expected={"steam_icon_"+str(row["appid"]) for row in bundled}
            self.assertEqual(len(expected),15)
            self.assertEqual({p.stem for p in art.glob("steam_icon_*")},expected)
            for size in games.SIZES:
                apps=root/f"{size}x{size}/apps"
                self.assertEqual({p.stem for p in apps.glob("steam_icon_[1-9]*.png")},expected)
