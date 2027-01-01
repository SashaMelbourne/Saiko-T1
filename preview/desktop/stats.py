"""Local session summary and bounded history, sourced from the MangoHud frame log."""
from array import array
import csv
from datetime import datetime
from heapq import nlargest
import math
import os
from pathlib import Path
import shutil
import stat
import subprocess
import time
import uuid

from engine import CONFIG, HOME, read, put

LAST = Path(os.environ.get("XDG_STATE_HOME",HOME/".local/state"))/"saiko-t1-desktop/last-game.json"
HISTORY = Path(os.environ.get("XDG_STATE_HOME",HOME/".local/state"))/"saiko-t1-desktop/game-history.json"
LOGS = HOME/".local/share/saiko-t1/mangologs"
HWMON = Path("/sys/class/hwmon")

# One compact card per session, newest first. Nothing else is ever kept.
HISTORY_LIMIT = 20
FPS_SERIES_BINS = 16    # compact chart: between 12 and 20 bins
FPS_SERIES_MIN = 240    # fewer than ~15 frametimes per bin is too noisy to chart
TEMP_SERIES_BINS = 16
TEMP_SERIES_LIMIT = 512 # per-session sample buffer cap before decimation


def valid_summary(entry):
    return (isinstance(entry, dict)
            and type(entry.get("seconds")) is int and 0 < entry["seconds"] <= 604800
            and isinstance(entry.get("ended"), str) and 0 < len(entry["ended"]) <= 40)


def finite_number(value, low, high):
    return type(value) in (int, float) and low <= value <= high and math.isfinite(value)


def clean_summary(entry):
    """Keep only the small local summary schema, even after a malformed state file."""
    if not valid_summary(entry):
        return {}
    result = {key: entry[key] for key in ("seconds", "ended")}
    for key, low, high in (("cpu", -30, 180), ("gpu", -30, 180),
                           ("fps", 1, 10000), ("low", 1, 10000),
                           ("throttle", 0, 604800000)):
        value = entry.get(key)
        if finite_number(value, low, high) or (key in ("cpu", "gpu") and value is None):
            result[key] = value
    for key, low, high in (("cpuSeries", -30, 180), ("gpuSeries", -30, 180), ("fpsSeries", 1, 10000)):
        values = entry.get(key)
        if isinstance(values, list) and 2 <= len(values) <= FPS_SERIES_BINS and all(finite_number(v, low, high) for v in values):
            result[key] = values
    sid = entry.get("id")
    if isinstance(sid, str) and 0 < len(sid) <= 64 and sid.isascii() and sid.isalnum():
        result["id"] = sid
    return result


def session_id(entry):
    # The only identity ever stored: a random local session token, never a
    # path, file name or account identifier.
    sid = entry.get("id")
    return sid if isinstance(sid, str) and sid else uuid.uuid4().hex


def push_sample(buffer, value):
    # Keep the per-session buffer bounded by halving. At the existing >=3 s
    # cadence a whole day would need tens of thousands of values; after the
    # cap every second sample is kept, so memory stays near TEMP_SERIES_LIMIT
    # while the earliest and latest readings survive.
    if len(buffer) < TEMP_SERIES_LIMIT:
        buffer.append(value)
    else:
        buffer[:] = buffer[::2]
        buffer.append(value)


def temp_bins(samples, bins=TEMP_SERIES_BINS):
    # Mean temperature per consecutive group of real samples, or None when
    # there are too few readings to fill every bin honestly.
    if len(samples) < bins:
        return None
    n = len(samples)
    return [round(sum(samples[i*n//bins:(i+1)*n//bins])/((i+1)*n//bins - i*n//bins), 1)
            for i in range(bins)]


def fps_bins(values, bins=FPS_SERIES_BINS):
    # Mean FPS per consecutive group of the session's real frametimes.
    # Groups are equal by frame count, so every bin weighs actual rendered
    # frames and never compositor refresh: a 10 ms frame stays a 10 ms frame
    # regardless of the display, and a long stall sits inside its own bin
    # instead of stretching later ones. Always exactly ``bins`` values.
    n = len(values)
    result = []
    for i in range(bins):
        lo, hi = i*n//bins, (i+1)*n//bins
        chunk = values[lo:hi]
        result.append(round(1000*len(chunk)/sum(chunk), 1))
    return result


def frames(path):
    # Read the header rather than inferring a frame rate from compositor refresh.
    # Store only packed doubles. On a long session Python float objects and
    # a full sort used far more memory than the CSV's frametime column.
    values = array("d")
    with path.open(newline="",errors="replace") as stream:
        index=None
        for row in csv.reader(stream):
            if index is None:
                fields=[f.strip().casefold() for f in row]
                if "frametime" in fields:
                    index=fields.index("frametime")
                continue
            try:
                ms=float(row[index])
                # Valid finite frametimes only; NaN and infinities are noise.
                if 0.1 <= ms < 30000 and math.isfinite(ms):
                    values.append(ms)
            except (ValueError, IndexError):
                continue
    if len(values)<100:
        return {}
    tail = nlargest(math.ceil(len(values)/100), values)
    result = dict(fps=round(1000*len(values)/sum(values),1),
                  low=round(1000*len(tail)/sum(tail),1))
    if len(values) >= FPS_SERIES_MIN:
        result["fpsSeries"] = fps_bins(values)
    return result


def latest(started):
    folders={LOGS,HOME/"mangologs"}
    try:
        for line in (CONFIG/"MangoHud/MangoHud.conf").read_text().splitlines():
            if line.partition("=")[0].strip()=="output_folder":
                folders.add(Path(os.path.expandvars(line.partition("=")[2].strip())).expanduser())
    except (OSError, ValueError, RuntimeError):
        pass
    def candidates():
        for folder in folders:
            if not folder.is_absolute():
                continue
            for f in folder.glob("*.csv"):
                try:
                    info = f.lstat()
                except OSError:
                    continue
                if info.st_mtime >= started and stat.S_ISREG(info.st_mode) and info.st_size <= 128*1024*1024:
                    yield info.st_mtime, f
    for _,path in nlargest(4, candidates()):
        try:
            result=frames(path)
            if result:
                return result
        except (OSError,csv.Error):
            pass
    return {}


def throttle():
    try:
        return int(Path("/sys/devices/system/cpu/cpu0/thermal_throttle/package_throttle_total_time_ms").read_text())
    except (OSError,ValueError):
        return None


def gpu_temperature(output):
    """Some NVIDIA drivers report decimal Celsius even with nounits."""
    for line in output.splitlines():
        try:
            value = float(line.strip())
        except ValueError:
            continue
        if math.isfinite(value):
            return round(value)
    return 0


class SessionStats:
    def __init__(self, collect=None):
        self.collect = collect
        self.pending = None
        self.last=clean_summary(read(LAST, {}))
        # Bounded session history for the Left carousel. Read-only for the UI
        # for now: GetState keeps exporting "stats" (the newest summary) and
        # this property is reserved for a later service integration.
        self.history=self._load_history()
        self.start=0
        self.last_seen=0
        self.sample_time=0
        self.gpu_process = None
        self.cpu_samples=[]
        self.gpu_samples=[]
        self._game_names = None
        self._game_scan_due = 0.0
        self._game_found = False

    def _load_history(self):
        # Missing or damaged history is safe: entries that no longer look like
        # a session summary are dropped, never trusted.
        try:
            raw = read(HISTORY) if HISTORY.stat().st_size <= 256 * 1024 else None
        except OSError:
            raw = None
        sessions = raw.get("sessions", []) if isinstance(raw, dict) else raw
        history, seen = [], set()
        if not isinstance(sessions, list):
            sessions = []
        for raw_entry in sessions:
            entry = clean_summary(raw_entry)
            if not entry:
                continue
            sid = session_id(entry)
            if sid in seen:
                continue  # never duplicate the same local session identity
            seen.add(sid)
            history.append({**entry, "id": sid})
            if len(history) >= HISTORY_LIMIT:
                break
        if self.last:
            # Recover a legacy last summary or a newer last-game.json after an
            # interrupted history write. Legacy entries lack a local identity.
            # Reconcile the same summary without writing until a new session.
            last_id = self.last.get("id")
            match = next((entry for entry in history if (last_id and entry["id"] == last_id)
                          or (not last_id and {k: v for k, v in entry.items() if k != "id"} == self.last)), None)
            if match is None:
                history.insert(0, {**self.last, "id": session_id(self.last)})
            else:
                history.remove(match)
                history.insert(0, {**match, **self.last})
        return history[:HISTORY_LIMIT]

    def record(self, result):
        # Newest first, bounded. The same local session identity replaces its
        # own earlier entry instead of adding a duplicate.
        self.history = [result, *[entry for entry in self.history if entry.get("id") != result["id"]]][:HISTORY_LIMIT]
        try:
            put(HISTORY, {"version": 1, "sessions": self.history})
        except OSError:
            pass  # A history write must never break the session summary.

    def attach_history(self, session_id, metrics):
        # Historical attach by explicit verified session identity only: the
        # entry must already exist. A late log for an unknown or pruned
        # session is discarded, never appended or matched by guesswork.
        if not metrics or not isinstance(session_id, str) or not session_id:
            return False
        for index, entry in enumerate(self.history):
            if entry.get("id") != session_id:
                continue
            entry.update(metrics)
            self.history[index] = entry
            try:
                put(HISTORY, {"version": 1, "sessions": self.history})
            except OSError:
                pass
            return True
        return False

    def playing(self):
        # Use the existing pure game classifier, not the optional boost service's marker.
        # Its helpers read process identity; no Placement/weights/power actions are called.
        now = time.monotonic()
        if now < self._game_scan_due:
            return self._game_found
        self._game_scan_due = now + 2.0
        try:
            from gaming import cores
            if self._game_names is None:
                self._game_names = cores.game_names()
            self._game_found = any(
                cores.role(path, unit, self._game_names, name) == "game"
                for path, _, _, unit, name in cores.processes()
            )
        except (ImportError, OSError):
            self._game_found = False
        return self._game_found

    def sample(self):
        cpu_now = None
        for d in HWMON.glob("hwmon*"):
            try:
                if (d/"name").read_text().strip() in {"coretemp","k10temp","zenpower"}:
                    value=round(int((d/"temp1_input").read_text())/1000)
                    if cpu_now is None or value > cpu_now:
                        cpu_now = value
            except (OSError, ValueError):
                continue
        if cpu_now is not None:
            self.cpu=max(self.cpu,cpu_now)
            push_sample(self.cpu_samples, cpu_now)
        try:
            if self.gpu_process and self.gpu_process.poll() is not None:
                value = gpu_temperature(self.gpu_process.communicate()[0])
                self.gpu_process=None
                if value:
                    self.gpu=max(self.gpu,value)
                    push_sample(self.gpu_samples, value)
            if self.gpu_process is None and self.smi:
                self.gpu_process=subprocess.Popen([self.smi,"--query-gpu=temperature.gpu","--format=csv,noheader,nounits"],
                                                  stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        except (OSError,ValueError,IndexError):
            self.gpu_process=None

    def tick(self, active):
        now=time.time()
        if active:
            if not self.start:
                self.start=now
                self.sample_time=0
                self.cpu=self.gpu=0
                self.cpu_samples=[]
                self.gpu_samples=[]
                self.smi = shutil.which("nvidia-smi")
                self.initial=throttle()
            self.last_seen=now
            if now-self.sample_time>3:
                self.sample()
                self.sample_time=now
        elif self.start and now-self.last_seen>=3:
            return self.finish()
        return False

    def stop_sampling(self):
        self.start=0
        process, self.gpu_process = self.gpu_process, None
        if process:
            process.kill()
            try:
                process.communicate(timeout=.1)
            except subprocess.TimeoutExpired:
                # Never wait for a hung driver on the session bus thread.
                from threading import Thread
                Thread(target=process.communicate, daemon=True).start()

    def cancel(self):
        self.pending = None
        self.stop_sampling()

    def attach(self, result, metrics):
        # A previous game's log may finish after a new summary or opt-out.
        if self.pending is not result:
            return False
        self.pending = None
        if not metrics:
            return False
        result.update(metrics)
        put(LAST, result)
        # Refresh the recorded entry of this very same verified session.
        self.attach_history(result.get("id"), metrics)
        return True

    def finish(self):
        if not self.start:
            return False
        started = self.start
        elapsed=round(self.last_seen-started)
        if elapsed < 5:
            self.stop_sampling()
            return False
        result={"id": uuid.uuid4().hex, "seconds":elapsed, "ended":datetime.now().strftime("%d.%m · %H:%M"),
                "cpu":self.cpu or None, "gpu":self.gpu or None}
        total=throttle()
        if total is not None and self.initial is not None:
            result["throttle"]=max(0,total-self.initial)
        if self.gpu_process:
            try:
                output, _ = self.gpu_process.communicate(timeout=.1)
                value = gpu_temperature(output)
                if value:
                    self.gpu=max(self.gpu,value)
                    push_sample(self.gpu_samples, value)
                result["gpu"]=self.gpu or None
            except subprocess.TimeoutExpired:
                self.stop_sampling()
            self.gpu_process=None
        for key, samples in (("cpuSeries", self.cpu_samples), ("gpuSeries", self.gpu_samples)):
            series = temp_bins(samples)
            if series:
                # Optional honest fallback when the frame log is missing:
                # real sampled temperatures only, never fabricated zeros.
                result[key] = series
        self.start=0
        if self.collect is None:
            result.update(latest(started))
        self.last=result
        put(LAST,result)
        self.record(result)
        if self.collect is not None:
            self.pending = result
            self.collect(started, result)
        return True
