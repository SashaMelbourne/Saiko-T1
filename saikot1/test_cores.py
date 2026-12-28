"""Restrict all affinity writes to temporary, owned child processes."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from gaming import cores


class Detection(unittest.TestCase):
    def test_name_and_identity_share_one_stat(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root/"stat").write_text("55 (game (foo) ) test) R 12 " + "0 "*17 + "105 0")
            born, parent, name = cores.task_info(root)
            self.assertEqual((born, parent), (105, 12))
            self.assertEqual(name, "game (foo) ) test")
            self.assertEqual(cores.role(root, "/app.slice/", {name}, name), "game")

    def test_topology(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            self.assertFalse(cores.topology(root))
            for path, data in [("cpu_atom/cpus", "1,3-4"), ("cpu_core/cpus", "0,2"),
                               ("system/cpu/online", "0-3")]:
                (root/path).parent.mkdir(parents=True)
                (root/path).write_text(data)
            self.assertEqual(cores.topology(root), {"game": {0, 2}, "background": {1, 3}})
            (root/"cpu_atom/cpus").write_text("0,1")
            self.assertFalse(cores.topology(root))

    def test_launcher_and_desktop(self):
        games = cores.GAMES
        steam = "/app.slice/app-steam@abc.service"
        epic = r"/app.slice/app-epic\x2dgames\x2dlauncher@abc.service"
        for name in ("steam", "kwin_wayland", "pipewire", "pipewire-pulse", "wireplumber",
                     "Xwayland", "wineserver", "plasmashell", "steam.exe", "gameoverlayui"):
            self.assertIsNone(cores.classify(name, "", steam, games))
        self.assertIsNone(cores.classify("Dolphin", "", "/background.slice/plasma-dolphin.service", games))
        self.assertIsNone(cores.classify("WebKitWebProces", "", "/app.slice/app-browser", games))
        self.assertEqual(cores.classify("WebKitWebProces", "", epic, games), "background")
        self.assertEqual(cores.classify("steamwebhelper", "", steam, games), "background")
        self.assertIsNone(cores.classify("FortniteClient-", "", epic, games))
        self.assertEqual(cores.classify("example", "/mnt/steamapps/common/Test/play", steam, games), "game")
        self.assertEqual(cores.classify("example", "/usr/bin/wine64-preloader", steam, games,
                                        r"Z:\Game\Test-Win64-Shipping.exe"), "game")
        self.assertIsNone(cores.classify("wine64", "/usr/bin/wine64", steam, games))

    def test_epic_client_without_exe_link(self):
        epic = r"/app.slice/app-epic\x2dgames\x2dlauncher@abc.service"
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)
            game = rb"Z:\Games\FortniteClient-Win64-Shipping.exe"
            helper = rb"Z:\Games\FortniteClient-Win64-Shipping_EAC_EOS.exe"
            for name in ("GameThread", "FortniteClient-"):
                (path/"comm").write_text(name+"\n")
                (path/"cmdline").write_bytes(game+b"\0")
                self.assertEqual(cores.role(path, epic, cores.GAMES), "game")
                (path/"cmdline").write_bytes(helper+b"\0"+game+b"\0")
                self.assertIsNone(cores.role(path, epic, cores.GAMES))
                (path/"cmdline").write_bytes(b"other.exe\0"+game)
                self.assertIsNone(cores.role(path, epic, cores.GAMES))

    def test_rules(self):
        with tempfile.TemporaryDirectory() as folder:
            rules = Path(folder)/"linux-native"
            rules.mkdir()
            (rules/"example.rules").write_text('# Game\n{"name":"Sample", "type":"Game"}\n'
                                                '{"name":"helper", "type":"Service"}\n')
            names = cores.game_names(Path(folder))
            self.assertIn("sample", names)
            self.assertNotIn("helper", names)


CHILD = """
import os, threading, sys
event = threading.Event()
print(os.getpid(), flush=True)
for command in sys.stdin:
    if command.strip() == 'fork':
        pid = os.fork()
        if not pid:
            import time
            time.sleep(20)
            os._exit(0)
        print(pid, flush=True)
    elif command.strip() == 'join':
        os.kill(pid, 15)
        os.waitpid(pid, 0)
        print(0, flush=True)
    else:
        thread = threading.Thread(target=event.wait, daemon=True)
        thread.start()
        print(thread.native_id, flush=True)
"""


@unittest.skipUnless(hasattr(os, "sched_setaffinity"), "Linux only")
class Threads(unittest.TestCase):
    def setUp(self):
        allowed = sorted(os.sched_getaffinity(0))
        if len(allowed) < 3:
            self.skipTest("need at least three allowed CPUs")
        self.full = set(allowed)
        self.fast = cores.topology().get("game", set()) & self.full
        if len(self.fast) < 2 or self.fast == self.full:
            self.fast = self.full - {allowed[-1]}
        self.small = self.full - self.fast
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name)/"affinity.json"
        self.worker = cores.Placement(self.path)
        self.worker.cores = {"game": self.fast, "background": self.small}
        self.worker.games = set()
        self.children = {}
        self.streaming = {}
        self.game = self.child("game")
        self.background = self.child("background")
        self.enterContext(patch.object(cores, "processes", self.processes))
        self.enterContext(patch.object(cores, "role", lambda path, *args: self.children[int(path.name)]))

    def child(self, kind):
        proc = subprocess.Popen([sys.executable, "-B", "-c", CHILD], stdin=subprocess.PIPE,
                                stdout=subprocess.PIPE, text=True)
        self.addCleanup(proc.__exit__, None, None, None)
        self.assertEqual(int(proc.stdout.readline()), proc.pid)
        self.children[proc.pid] = kind
        self.streaming[proc.pid] = proc
        return proc.pid

    def request(self, pid, command="thread"):
        proc = self.streaming[pid]
        proc.stdin.write(command + "\n")
        proc.stdin.flush()
        return int(proc.stdout.readline())

    def processes(self, tracked=()):
        for pid in self.children:
            path = Path("/proc")/str(pid)
            born, parent = cores.identity(path)
            yield path, born, parent, "/app.slice/app-steam@abc.service", "mock"

    def test_existing_late_and_inherited(self):
        early = self.request(self.game)
        prior = self.request(self.game)
        os.sched_setaffinity(prior, {min(self.fast)})
        groups, counts = self.worker.scan()
        self.assertIn("app-steam@abc.service", groups)
        self.assertEqual(counts, (1, 1))
        self.assertEqual(os.sched_getaffinity(self.game), self.fast)
        self.assertEqual(os.sched_getaffinity(early), self.fast)
        self.assertEqual(os.sched_getaffinity(self.background), self.small)
        late = self.request(self.game)
        new_game = self.child("game")
        self.worker.scan()
        self.assertEqual(os.sched_getaffinity(new_game), self.fast)
        last = self.request(self.background)
        # A fresh worker must restore both recorded and just-inherited masks.
        cores.Placement(self.path).restore()
        for tid in (self.game, self.background, early, late, last, new_game):
            self.assertEqual(os.sched_getaffinity(tid), self.full)
        self.assertEqual(os.sched_getaffinity(prior), {min(self.fast)})
        self.assertFalse(self.path.exists())

    def test_custom_mask_and_manual_override(self):
        custom = {min(self.small), min(self.fast)}
        os.sched_setaffinity(self.game, custom)
        self.worker.scan()
        self.assertEqual(os.sched_getaffinity(self.game), {min(self.fast)})
        os.sched_setaffinity(self.background, custom)
        self.worker.scan()
        self.worker.restore()
        self.assertEqual(os.sched_getaffinity(self.game), custom)
        self.assertEqual(os.sched_getaffinity(self.background), custom)

    def test_inherited_child_at_stop(self):
        self.worker.scan()
        child = self.request(self.game, "fork")
        self.children[child] = None
        try:
            self.assertEqual(os.sched_getaffinity(child), self.fast)
            self.worker.restore()
            self.assertEqual(os.sched_getaffinity(child), self.full)
        finally:
            self.request(self.game, "join")

    def test_unapplied_mask_does_not_count_as_pinned(self):
        with patch.object(cores.os, "sched_setaffinity", return_value=None):
            groups, counts = self.worker.scan()
        self.assertFalse(groups)
        self.assertEqual(counts, (0, 0))
        self.assertTrue(self.worker.playing)
        self.worker.restore()

    def test_manual_pin_does_not_disable_playback_gate(self):
        os.sched_setaffinity(self.game, self.small)
        groups, counts = self.worker.scan()
        self.assertTrue(self.worker.playing)
        self.assertFalse(groups)
        self.assertEqual(counts, (0, 1))
        self.children[self.game] = None
        self.worker.scan()
        self.assertFalse(self.worker.playing)
        self.worker.restore()
        self.assertEqual(os.sched_getaffinity(self.game), self.small)

    def test_no_hybrid(self):
        self.worker.cores = {}
        self.worker.scan()
        self.assertTrue(self.worker.playing)
        self.assertEqual(os.sched_getaffinity(self.game), self.full)
        self.assertFalse(self.path.exists())


if __name__ == "__main__":
    unittest.main()
