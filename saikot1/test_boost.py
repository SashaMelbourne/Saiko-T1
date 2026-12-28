"""Isolated gaming tests. No KDE session, real driver writes or privileges needed."""
import os
from pathlib import Path
import signal
import socket
import sys
import tempfile
import threading
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from gaming import boost, gpu_guard as gpu

FAKE_ID = "GPU-00000000-0000-0000-0000-000000000001"


class Priorities(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.journal = self.root / "state.json"
        self.worker = boost.Weights(self.root, self.journal)
        self.background = self.group("background.slice", 30)
        self.game = self.group(r"app.slice/app-epic\x2dgames\x2dlauncher@abc.service", 100)

    def group(self, name, value):
        path = self.root / name / "cpu.weight"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(str(value))
        return path

    def test_on_off_and_late_launch(self):
        other = self.group("app.slice/app-firefox@abc.service", 100)
        self.worker.update()
        self.assertEqual(self.background.read_text(), "15")
        self.assertEqual(self.game.read_text(), "300")
        self.assertEqual(other.read_text(), "100")
        steam = self.group("app.slice/app-steam@123.service", 125)
        self.worker.update()
        self.assertEqual(steam.read_text(), "300")
        self.worker.restore()
        self.assertEqual(steam.read_text(), "125")
        self.assertEqual(self.background.read_text(), "30")
        self.assertEqual(self.game.read_text(), "100")
        self.assertFalse(self.journal.exists())

    def test_crash_and_manual_changes(self):
        self.worker.update()
        self.game.write_text("210")
        self.worker.update()
        boost.Weights(self.root, self.journal).restore()
        self.assertEqual(self.background.read_text(), "30")
        self.assertEqual(self.game.read_text(), "210")

    def test_idle_launcher_is_not_a_game(self):
        self.worker.update(set())
        self.assertEqual(self.game.read_text(), "100")
        self.worker.update({self.game.parent.name})
        self.assertEqual(self.game.read_text(), "300")
        self.worker.update(set())
        self.assertEqual(self.game.read_text(), "100")
        self.worker.restore()
        self.assertEqual(self.background.read_text(), "30")

    def test_known_units_skip_directory_scan(self):
        with patch.object(Path, "iterdir", side_effect=AssertionError):
            self.worker.update({"app.slice", self.game.parent.name, "unrelated.service"})
            self.assertEqual(self.game.read_text(), "300")
            self.worker.update(set())
            self.assertEqual(self.game.read_text(), "100")
        self.worker.restore()

    def test_group_recreated(self):
        self.worker.update()
        self.game.rename(self.game.with_name("old"))
        self.game.write_text("300")
        self.worker.restore()
        self.assertEqual(self.game.read_text(), "300")

    def test_hold_ownership(self):
        actual = dict(ApplicationId="org.kde.plasmashell", Profile="performance", Reason="Игровой режим Saiko T1")
        for reason in ("Saiko T1 Game Mode", "Игровой режим Saiko T1", "Игровой режим SaikoT1"):
            self.assertTrue(boost.held([dict(actual, Reason=reason)]))
        for field in actual:
            self.assertFalse(boost.held([dict(actual, **{field: "different"})]))


class FakeBoard:
    def __init__(self, uuid, root):
        assert uuid == FAKE_ID
        self.uuid = uuid
        self.root = root
        self.case = (root / "case").read_text()
        self.file = root / "offset"

    def clock(self):
        return SimpleNamespace(offset=int(self.file.read_text()), low=-100, high=0 if self.case == "range" else 100)

    def write(self, value):
        if self.case == "denied" and value:
            raise PermissionError("test")
        self.file.write_text(str(value))
        if self.case == "crash" and value:
            os.kill(os.getpid(), signal.SIGKILL)
        if self.case == "readback" and value:
            raise RuntimeError("test")

    def temperature(self):
        if self.case == "warm":
            return 75
        if self.clock().offset:
            if self.case == "hot":
                return 80
            if self.case == "sensor":
                raise RuntimeError("test")
            if self.case == "external":
                self.file.write_text("45")
        return 55


class Overclock(unittest.TestCase):
    def simulate(self, case, initial=0, expected=0, offset=90):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            (folder/"case").write_text(case)
            (folder/"offset").write_text(str(initial))
            stop = threading.Event()
            messages = []

            def report(text):
                messages.append(text)
                if case == "toggle" and f"+{offset} " in text:
                    self.assertEqual(int((folder/"offset").read_text()), offset)
                    stop.set()

            timer = threading.Timer(5, stop.set)
            timer.start()
            try:
                with patch.object(boost, "notify", report):
                    boost.authorize(stop, FAKE_ID, [sys.executable, "-B", __file__, "simulate", name], offset)
            finally:
                timer.cancel()
            self.assertFalse((folder/"pending").exists())
            self.assertEqual(int((folder/"offset").read_text()), expected)
            return " ".join(messages)

    def test_manual_off(self):
        for offset in (30, 90):
            self.assertIn(f"+{offset} " + boost.ui("MHz", "МГц"), self.simulate("toggle", offset=offset))

    def test_local_profile(self):
        with tempfile.TemporaryDirectory() as name, patch.dict(os.environ, XDG_CONFIG_HOME=name), \
                patch.object(boost, "current_theme", return_value=True), patch.object(boost, "power_manager"), \
                patch.object(boost, "has_hold", return_value=True), patch.object(boost, "authorize") as request:
            config = Path(name)/"saiko-t1/gpu"
            config.parent.mkdir()
            boost.graphics(threading.Event())
            request.assert_not_called()
            for value, expected in (("", 30), ("30", 30), ("90", 90), ("900", None), ("90 30", None)):
                config.write_text(FAKE_ID + "\n" + value)
                request.reset_mock()
                boost.graphics(threading.Event())
                if expected is None:
                    request.assert_not_called()
                else:
                    self.assertEqual(request.call_args.args[-1], expected)

    def test_recover_previous_profile(self):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            (folder/"case").write_text("recovery")
            board = FakeBoard(FAKE_ID, folder)
            marker = folder/"pending"
            for previous, value, expected in (("", 30, 0), (" +90MHz", 90, 0), (" +90MHz", 30, 30)):
                marker.write_text(FAKE_ID + previous)
                board.file.write_text(str(value))
                gpu.restore(board, marker)
                self.assertEqual(board.clock().offset, expected)
                self.assertFalse(marker.exists())

    def test_skip(self):
        self.assertIn(boost.ui("already changed", "изменено"), self.simulate("existing", 15, 15))
        self.assertIn(boost.ui("temperature", "температура"), self.simulate("warm"))
        self.assertIn(boost.ui("unavailable", "недоступно"), self.simulate("range"))
        self.assertIn(boost.ui("canceled", "отменён"), self.simulate("cancel"))

    def test_thermal_and_sensor(self):
        self.assertIn(boost.ui("temperature", "температура"), self.simulate("hot"))
        self.assertIn("+90", self.simulate("sensor"))

    def test_do_not_clobber_edits(self):
        self.assertIn(boost.ui("already changed", "изменено"), self.simulate("external", expected=45))

    def test_driver_error_and_killed_worker(self):
        for case in ("crash", "readback", "denied"):
            self.assertNotIn("ядро", self.simulate(case))

    def test_late_approval(self):
        with tempfile.TemporaryDirectory() as name:
            client, peer = socket.socketpair()
            client.close()
            with peer, self.assertRaises(BrokenPipeError):
                gpu.supervise(peer, Path(name), "+90MHz", lambda _: self.fail("GPU accessed"))


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "simulate":
        folder = Path(sys.argv[2])
        if (folder/"case").read_text() == "cancel":
            sys.exit(126)
        with socket.socket(fileno=0) as client:
            try:
                gpu.supervise(client, folder, sys.argv[3], lambda uuid: FakeBoard(uuid, folder))
            except RuntimeError:
                sys.exit(1)
    else:
        unittest.main()
