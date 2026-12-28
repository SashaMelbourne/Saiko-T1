"""Recheck the recorded Plasma session measurements without a running desktop."""
from pathlib import Path
import csv
import unittest

HERE = Path(__file__).parent


def read(stem):
    with (HERE/(stem+".csv")).open(encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream))


class Measurements(unittest.TestCase):
    def test_dock(self):
        rows = read("glass")
        self.assertEqual(len(rows), 56)
        for palette in ("light", "dark"):
            for scale in ("1", "1.25", "1.5", "2"):
                group = [r for r in rows if r["mode"] == palette and r["scale"] == scale]
                self.assertEqual(len(group), 7)
                self.assertEqual(group[0]["accent"], group[-1]["accent"])
                self.assertEqual(float(group[-1]["return_error"]), 0)
                self.assertGreaterEqual(min(float(r["logo_contrast"]) for r in group), 3)

    def test_panels(self):
        for row in read("switch"):
            self.assertEqual(row["pins_preserved"], "yes")
            if row["outcome"] == "original":
                self.assertEqual(row["before_panels"], row["after_panels"])
                self.assertEqual(row["before_height"], row["after_height"])
            else:
                self.assertEqual(row["after_height"], "52")
                self.assertEqual(row["after_panels"], "2")
        for row in read("heights"):
            self.assertEqual(row["fixed_prior"], row["fixed_restored"])
        clicks = [r for r in read("dismiss") if r["pass"] == "tipfixed"]
        self.assertEqual(len(clicks), 10)
        for r in clicks:
            self.assertEqual(r["gap"], "10")
            self.assertEqual([r[k] for k in ("on_open","after_430ms","settled")], ["0"]*3)

    def test_type_and_metrics(self):
        fonts = read("fonts")
        self.assertEqual(len(fonts), 48)
        self.assertEqual(len({r["family"] for r in fonts}), 6)
        for row in fonts:
            self.assertEqual(row["restored"], "True")
            self.assertGreaterEqual(float(row["panels_gap"]), 24)
            self.assertGreater(int(row["tooltip_delta"]), 0)
            self.assertGreater(int(row["kickoff_delta"]), 0)
        for row in read("menus"):
            self.assertEqual(row["width"], row["restored_width"])
            self.assertEqual(row["height"], row["restored_height"])
            for side in ("gap_top","gap_dock"):
                self.assertGreaterEqual(float(row[side]), 7.5)
        for row in read("guides"):
            if row["version"] == "Grid":
                for line in ("cpu1","cpu2","cpu3","gpu1","gpu2","gpu3","memory"):
                    self.assertGreater(float(row[line]), 10)

    def test_effects(self):
        groups = {}
        for r in read("effects"):
            state = r.pop("state")
            run = r.pop("run")
            groups.setdefault(run, {})[state] = r
            if run == "nomotion":
                self.assertEqual(r["factor"], "0")
            if state in ("light","dark"):
                self.assertEqual(r["saikot1scale"], "1")
                self.assertEqual(r["saikot1minimize"], "1")
                self.assertEqual(r["scale"], "0")
                self.assertEqual(r["squash"], "0")
        for run, states in groups.items():
            self.assertEqual(states["baseline"], states["restored"], run)
            self.assertEqual(states["light"], states["dark"], run)


if __name__ == "__main__":
    unittest.main()
