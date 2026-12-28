"""Local session summary, optionally sourced from the user's MangoHud frame log."""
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

from engine import CONFIG, HOME, RUNTIME, read, put

LAST = Path(os.environ.get("XDG_STATE_HOME",HOME/".local/state"))/"saiko-t1-desktop/last-game.json"
LOGS = HOME/".local/share/saiko-t1/mangologs"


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
                if 0 < ms < 30000:
                    values.append(ms)
            except (ValueError, IndexError):
                continue
    if len(values)<100:
        return {}
    tail = nlargest(math.ceil(len(values)/100), values)
    return dict(fps=round(1000*len(values)/sum(values),1),
                low=round(1000*len(tail)/sum(tail),1))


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
        self.last=read(LAST, {})
        self.start=0
        self.last_seen=0
        self.sample_time=0
        self.gpu_process = None

    def playing(self):
        # The game service identifies actual games independently of the launcher.
        state = read(RUNTIME/"saiko-t1-playing.json", {})
        return isinstance(state, dict) and state.get("playing") is True

    def sample(self):
        for d in Path("/sys/class/hwmon").glob("hwmon*"):
            try:
                if (d/"name").read_text().strip() in {"coretemp","k10temp","zenpower"}:
                    self.cpu=max(self.cpu,round(int((d/"temp1_input").read_text())/1000))
            except (OSError, ValueError):
                continue
        try:
            if self.gpu_process and self.gpu_process.poll() is not None:
                self.gpu=max(self.gpu,gpu_temperature(self.gpu_process.communicate()[0]))
                self.gpu_process=None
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
        return True

    def finish(self):
        if not self.start:
            return False
        started = self.start
        elapsed=round(self.last_seen-started)
        if elapsed < 5:
            self.stop_sampling()
            return False
        result={"seconds":elapsed, "ended":datetime.now().strftime("%d.%m · %H:%M"),
                "cpu":self.cpu or None, "gpu":self.gpu or None}
        total=throttle()
        if total is not None and self.initial is not None:
            result["throttle"]=max(0,total-self.initial)
        if self.gpu_process:
            try:
                output, _ = self.gpu_process.communicate(timeout=.1)
                self.gpu=max(self.gpu,gpu_temperature(output))
                result["gpu"]=self.gpu or None
            except subprocess.TimeoutExpired:
                self.stop_sampling()
            self.gpu_process=None
        self.start=0
        if self.collect is None:
            result.update(latest(started))
        self.last=result
        put(LAST,result)
        if self.collect is not None:
            self.pending = result
            self.collect(started, result)
        return True
