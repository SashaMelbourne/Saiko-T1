"""Проверка сохранённых замеров. Обращение к пользовательскому сеансу не требуется."""

import csv
from pathlib import Path
import unittest


def read(name):
    with Path(__file__).with_name(name).open(encoding="utf-8") as file:
        return list(csv.DictReader(file))


def rect(value):
    return tuple(map(int, value.split()))


def coverage(row):
    if not row["preview_xywh"]:
        return 0
    x, y, w, h = rect(row["notification_xywh"])
    l, t, a, b = rect(row["preview_xywh"])
    width = max(0, min(x + w, l + a) - max(x, l))
    height = max(0, min(y + h, t + b) - max(y, t))
    return round(width * height * 100 / (w * h), 2)


class NativeGeometry(unittest.TestCase):
    def test_roundtrip(self):
        rows = read("placement.csv")
        for scale in (125, 150, 200):
            result = {(r["theme"], r["stage"]): r for r in rows if int(r["scale"]) == scale}
            self.assertEqual(len(result), 8)
            start, end = [result[t, "plain"] for t in ("before", "restored")]
            self.assertEqual(start["key"], "unset")
            self.assertEqual(end["key"], "unset")
            self.assertEqual(start["notification_xywh"], end["notification_xywh"])
            for (theme, stage), row in result.items():
                x, y, w, h = rect(row["notification_xywh"])
                self.assertEqual((x * scale + 50) // 100, int(row["x_physical"]))
                self.assertEqual((y * scale + 50) // 100, int(row["y_physical"]))
                self.assertTrue(0 <= y and y + h <= 108000 // scale)
                if theme in {"dark", "light"}:
                    self.assertEqual(row["key"], "TopRight")
                    self.assertEqual(x + w + 36, 192000 // scale)
                    if stage == "tray":
                        _, top, _, size = rect(row["tray_xywh"])
                        self.assertEqual(y - top - size, 36)
                    else:
                        self.assertEqual(y, 88)
                    if stage == "dock":
                        self.assertTrue(row["preview_xywh"])
                        self.assertEqual(coverage(row), 0)

    def test_original_and_new_position(self):
        rows = read("comparison.csv")
        for row in rows:
            self.assertEqual(coverage(row), float(row["obscured_pct"]))
        for theme, scale in (("dark", "125"), ("light", "150")):
            pair = {r["key"]: r for r in rows if r["theme"] == theme
                    and r["scale"] == scale and r["dolphin"] == "first"}
            self.assertEqual(coverage(pair["CloseToWidget"]), 78.49)
            self.assertEqual(coverage(pair["TopRight"]), 0)
            self.assertEqual(pair["CloseToWidget"]["preview_xywh"], pair["TopRight"]["preview_xywh"])

    def test_keyboard(self):
        rows = read("keys.csv")
        self.assertEqual(len(rows), 42)
        for row in rows:
            self.assertTrue(row["active_item"])
            self.assertEqual(row["esc_closed"], "1")
            self.assertEqual(row["after_esc"], "dolphin")
            if int(row["scale"]) < 200:
                self.assertGreaterEqual(int(row["gap_top"]), 8)
                self.assertGreaterEqual(int(row["gap_dock"]), 8)

    def test_kickoff(self):
        for row in read("keys.csv"):
            if row["profile"] == "installed" and row["popup"] == "kickoff":
                self.assertGreaterEqual(int(row["gap_top"]), 8)
                self.assertGreaterEqual(int(row["gap_dock"]), 8)
        sizes = {(r["case"], r["stage"]): r for r in read("sizes.csv")}

        def pair(case, stage):
            row = sizes[case, stage]
            return int(row["popupWidth"]), int(row["popupHeight"])

        for case in ("drag_x", "drag_y"):
            self.assertEqual(sizes[case, "changed"]["managedLauncherId"], "-1")
            self.assertEqual(pair(case, "changed"), pair(case, "repeat"))
            self.assertEqual(pair(case, "changed"), pair(case, "exit"))
        self.assertEqual(sizes["custom", "small"]["managedLauncherId"], "-2")
        self.assertEqual(pair("custom", "initial"), pair("custom", "exit"))
        self.assertEqual(pair("automatic", "small"), pair("automatic", "first"))
        self.assertEqual(pair("automatic", "small"), pair("automatic", "light"))
        self.assertEqual(pair("automatic", "exit"), (560, 400))

    def test_dock(self):
        rows = read("dock.csv")
        for theme in ("light", "dark"):
            group = {r["stage"]: r for r in rows if r["theme"] == theme}
            self.assertTrue(all(r["focus"] == "dolphin" for r in group.values()))
            self.assertEqual(group["hover"]["preview_xywh"], group["repeat"]["preview_xywh"])
            self.assertEqual(group["hoverclose"]["titles"], "Обои,Документы")
            self.assertEqual(group["afterclose"]["titles"], "Обои")
            self.assertEqual(group["remaining"]["preview_xywh"], group["hover"]["preview_xywh"])
            self.assertFalse(group["gone"]["preview_xywh"])


if __name__ == "__main__":
    unittest.main()
