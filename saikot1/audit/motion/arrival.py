"""Measure frame-to-frame wallpaper movement in the two Northstar recordings."""
from pathlib import Path
import json
import subprocess

import numpy as np


MEDIA = Path(__file__).resolve().parents[3] / "Saiko-T1-Arrival"
# First measured frame in each 0.6 s window of active desktop zoom.
# The shorter startup in the new recording changes the time offsets.
CLIPS = {"Glass-13.mp4": (315, 726), "Glass-60.mp4": (289, 698)}
STEPS = 36


def measure(path):
    stream = json.loads(subprocess.check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_streams",
        "-of", "json", str(path),
    ]))["streams"][0]
    if (stream["width"], stream["height"], stream["avg_frame_rate"]) != (1600, 900, "60/1"):
        raise ValueError(f"{path.name}: expected 1600×900 at 60 fps")
    # Sample the mountains away from the password field, spinner and panels.
    raw = subprocess.check_output([
        "ffmpeg", "-v", "error", "-xerror", "-i", str(path), "-vf",
        "crop=600:250:800:260,extractplanes=y", "-fps_mode", "passthrough",
        "-f", "rawvideo", "-",
    ])
    frames = np.frombuffer(raw, np.uint8).reshape(-1, 250, 600)
    if len(frames) != 816:
        raise ValueError(f"{path.name}: unexpected length")
    for theme, start in zip(("Dark", "Light"), CLIPS[path.name]):
        sample = frames[start-1:start+STEPS].astype(np.int16)
        delta = np.abs(np.diff(sample, axis=0)).mean(axis=(1, 2))
        # Allow small H.264 reconstruction differences between repeated frames.
        count = int((delta > .6).sum())
        print(f"{path.name} {theme} {start/60:.3f}s  {count}/{STEPS}")
        if path.name == "Glass-60.mp4" and count != STEPS:
            raise ValueError(f"{theme}: check desktop movement near frame {start + delta.argmin()}")


if __name__ == "__main__":
    for name in CLIPS:
        measure(MEDIA / name)
