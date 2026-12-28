"""Reversible per-thread placement for games sharing a launcher cgroup."""
import json
import os
from pathlib import Path
import sys
import tempfile

RULES = Path("/etc/ananicy.d/00-default/Games")
NEUTRAL = {"kwin_wayland", "kwin_x11", "xwayland", "xorg", "plasmashell", "pipewire",
           "pipewire-pulse", "wireplumber", "pulseaudio", "gamescope", "wineserver",
           "wineserver64", "steam", "steam.exe", "dolphin", "krunner",
           "kaccess", "polkit-kde-auth", "org_kde_powerde", "kded6", "systemd", "fuse-overlayfs"}
# Avoid matching generic interpreter and helper names in third-party game lists.
GENERIC = NEUTRAL | {"bash", "sh", "python", "python3", "java", "javaw.exe", "dotnet", "wine", "wine64",
                     "node", "start", "main", "launcher.exe", "launcher", "wine64-preloader",
                     "wine-preloader", "electron", "chrome", "firefox", "chromium", "epicgameslaunch"}
BACKGROUND = {"steamwebhelper", "steamwebhelper.exe", "epicwebhelper.exe", "epicwebhelper",
              "baloo_file", "baloo_file_extr", "baloorunner", "baloo_file_extractor",
              "tracker-miner-f", "localsearch-3", "updatedb", "arch-update-tra",
              "ksystemstats", "syncthing", "rclone"}
GAMES = {"fortniteclient-win64-shipping.exe", "cs2", "dota2", "eldenring.exe",
         "cyberpunk2077.exe", "gta5.exe", "rdr2.exe", "rocketleague.exe"}


def ui(english, russian):
    locale = os.environ.get("LC_ALL") or os.environ.get("LC_MESSAGES") or os.environ.get("LANG", "")
    language = locale.split(".", 1)[0].split("@", 1)[0].replace("-", "_").split("_", 1)[0]
    return russian if language.lower() == "ru" else english


def cpu_list(text):
    cpus = set()
    for block in text.strip().split(","):
        left, _, right = block.partition("-")
        cpus.update(range(int(left), int(right or left) + 1))
    return cpus


def topology(root=Path("/sys/devices")):
    try:
        online = cpu_list((root/"system/cpu/online").read_text())
        fast = cpu_list((root/"cpu_core/cpus").read_text()) & online
        small = cpu_list((root/"cpu_atom/cpus").read_text()) & online
    except (OSError, ValueError):
        return {}
    if not fast or not small or fast & small:
        return {}
    return {"game": fast, "background": small}


def game_names(root=RULES):
    result = set(GAMES)
    for folder in ("linux-native", "wine_proton"):
        for path in (root/folder).rglob("*.rules"):
            try:
                lines = path.read_text(errors="replace").splitlines()
            except OSError:
                continue
            for line in lines:
                if '"Game"' not in line:
                    continue
                try:
                    row = json.loads(line)
                except ValueError:
                    continue
                if isinstance(row, dict) and row.get("type") == "Game" and isinstance(row.get("name"), str):
                    result.add(row["name"].casefold())
    return result - GENERIC


def classify(name, exe, unit, games, argv0=""):
    """Match only real executables, never search command arguments or window titles."""
    unit = unit.replace(r"\x2d", "-").casefold()
    name = name.casefold()
    exe = exe.casefold()
    binary = exe.rsplit("/", 1)[-1]
    if name in NEUTRAL or binary in NEUTRAL:
        return None
    if "/session.slice/" in unit or "saiko-t1-" in unit:
        return None
    if name in BACKGROUND or binary in BACKGROUND:
        return "background"
    if "app-epic-games-launcher" in unit and name.startswith(("webkitweb", "webkitnetwork", "webkitgpu")):
        return "background"
    if "app-steam" in unit and name.startswith("steamwebhelper"):
        return "background"
    # Wine truncates both the bootstrapper and the actual client to the
    # same comm. Unreal also renames its main thread after startup.
    program = argv0.replace("\\", "/").rsplit("/", 1)[-1].casefold()
    if name in {"fortniteclient-", "fortniteclient", "gamethread"}:
        if "fortniteclient-win64-shipping.exe" in (program, binary):
            return "game"
        if name != "gamethread":
            return None
    candidates = {name, binary, program} - GENERIC - {"", "gamethread"}
    if any(n in games or n.endswith(("-win64-shipping.exe", "-win32-shipping.exe")) for n in candidates):
        return "game"
    if ("/steamapps/common/" in exe and binary not in GENERIC
            and not any(part in exe for part in ("/proton", "steamlinuxruntime", "/redist/", "crashhandler"))):
        return "game"
    # Leave interactive Plasma services in background.slice unrestricted.
    if "/background.slice/" in unit and not any(x in unit for x in ("plasma-", "pipewire", "wireplumber", "dbus", "portal", "at-spi", "input")):
        return "background"
    return None


def task_info(path):
    # Field 2 is the same task name as /proc/PID/comm. It may contain
    # spaces and parentheses, including a closing parenthesis.
    head, fields = (path/"stat").read_text(errors="replace").rsplit(")", 1)
    stat = fields.split()
    if stat[0] in ("Z", "X"):
        raise ProcessLookupError
    return int(stat[19]), int(stat[1]), head.partition("(")[2].strip()


def identity(path):
    born, parent, _ = task_info(path)
    return born, parent


def processes(tracked=()):
    """Only our own user manager's apps and background jobs, never system services."""
    uid = os.getuid()
    prefix = f"/user.slice/user-{uid}.slice/user@{uid}.service/"
    with os.scandir("/proc") as entries:
        for entry in entries:
            if not entry.name.isdigit():
                continue
            try:
                if entry.stat().st_uid != uid:
                    continue
                path = Path(entry.path)
                unit = (path/"cgroup").read_text().strip().removeprefix("0::")
                if path.name not in tracked and (not unit.startswith(prefix) or "/session.slice/" in unit):
                    continue
                born, parent, name = task_info(path)
                yield path, born, parent, unit, name
            except (OSError, ValueError, IndexError):
                continue


def role(path, unit, games, name=None):
    if name is None:
        name = (path/"comm").read_text(errors="replace").strip()
    try:
        exe = os.readlink(path/"exe")
    except OSError:
        exe = ""
    argv0 = ""
    # A protected child of Epic can have an unreadable /proc/PID/exe.
    # Match the executable name in argv[0] only, never launcher arguments.
    epic = "app-epic-games-launcher" in unit.replace(r"\x2d", "-").casefold()
    if ("wine" in exe.rsplit("/", 1)[-1].lower()
            or (epic and name.casefold() in {"gamethread", "fortniteclient-", "fortniteclient"})):
        try:
            with (path/"cmdline").open("rb") as stream:
                argv0 = os.fsdecode(stream.read(4096).split(b"\0", 1)[0])
        except OSError:
            pass
    return classify(name, exe, unit, games, argv0)


def inherited(record):
    # A new thread inherits its creator's affinity, possibly an already narrowed
    # mask. Prefer the process leader's original mask if several map to one set.
    masks = {}
    if record:
        for _, before, applied in record["threads"].values():
            if before != applied:
                masks.setdefault(tuple(applied), before)
    return masks


class Placement:
    def __init__(self, journal):
        self.journal = journal
        self.entries = json.loads(journal.read_text()) if journal.exists() else {}
        self.cores = topology()
        self.games = None
        self.status = None
        self.playing = False

    def save(self):
        if not self.entries:
            self.journal.unlink(missing_ok=True)
            return
        with tempfile.NamedTemporaryFile("w", dir=self.journal.parent, delete=False) as tmp:
            json.dump(self.entries, tmp, separators=(",", ":"))
        os.replace(tmp.name, self.journal)

    def visit(self, path, born, parent, desired, closing, pending, updated):
        pid = path.name
        record = self.entries.get(pid)
        if record and record["born"] != born:
            record = None
        source = None if record else self.entries.get(str(parent))
        if source:
            try:
                if source["born"] > born or identity(path.parent/str(parent))[0] != source["born"]:
                    source = None
            except (FileNotFoundError, ProcessLookupError):
                source = None
        if not record and not desired and not source:
            return False
        previous = record["threads"] if record else {}
        masks = None
        threads = {}
        for task in (path/"task").iterdir():
            tid = task.name
            try:
                start, _ = identity(task)
                current = sorted(os.sched_getaffinity(int(tid)))
            except (ProcessLookupError, FileNotFoundError):
                continue
            old = previous.get(tid)
            if old and old[0] == start:
                if current == old[2] and desired and not closing:
                    threads[tid] = old
                    continue
                before, applied = old[1:]
                if current != applied:
                    # Changes made by the game or the user take precedence.
                    before = applied = current
            else:
                if masks is None:
                    masks = inherited(record or source)
                before = masks.get(tuple(current), current)
                # Do not expand an explicit pin or empty its allowed CPU set.
                applied = sorted(set(before) & desired) or current
            if closing or not desired:
                applied = before
            threads[tid] = [start, before, applied]
            if current != applied:
                pending.append((task, start, current, applied))
        if not closing and threads and desired:
            updated[pid] = {"born": born, "threads": threads}
        return bool(desired and pid in threads and set(threads[pid][2]) <= desired)

    def scan(self, closing=False):
        if not self.entries and closing:
            return set(), (0, 0)
        if not closing and self.games is None:
            self.games = game_names()
        pending = []
        updated = {}
        groups = set()
        candidates = []
        counts = {"game": 0, "background": 0}
        self.playing = False
        for path, born, parent, unit, name in processes(self.entries):
            try:
                kind = None if closing else role(path, unit, self.games, name)
                # Playback and stats follow a game even if a manual CPU mask
                # prevents us from pinning its main thread to the fast cores.
                if kind == "game":
                    self.playing = True
                if not closing and not self.cores:
                    if kind == "game":
                        counts["game"] += 1
                    continue
                desired = self.cores.get(kind, set())
                if self.visit(path, born, parent, desired, closing, pending, updated):
                    candidates.append((path, born, unit, kind))
            except (FileNotFoundError, ProcessLookupError):
                continue
            except PermissionError:
                if closing and path.name in self.entries:
                    raise
                if path.name in self.entries:
                    updated[path.name] = self.entries[path.name]
        if not closing:
            # Keep the old records until an unclassified/exiting game's
            # remaining threads have actually been released.
            if updated != self.entries:
                self.entries.update(updated)
                self.save()
        errors = []
        for task, start, current, wanted in pending:
            tid = int(task.name)
            try:
                if identity(task)[0] != start or sorted(os.sched_getaffinity(tid)) != current:
                    continue
                os.sched_setaffinity(tid, wanted)
                if closing and sorted(os.sched_getaffinity(tid)) != wanted:
                    errors.append(tid)
            except (ProcessLookupError, FileNotFoundError):
                continue
            except OSError:
                errors.append(tid)
        if errors:
            print(ui(f"CPU placement: {len(errors)} thread(s) unavailable", f"Распределение CPU · недоступно потоков: {len(errors)}"), file=sys.stderr)
            if closing:
                raise RuntimeError(ui("CPU affinity rollback incomplete", "Не удалось полностью восстановить привязку к ядрам CPU"))
        elif not closing and self.entries != updated:
            self.entries = updated
            self.save()
        # Report the observed CPU mask of the main thread, even if a write
        # failed or the program changed its own mask while we were scanning.
        for path, born, unit, kind in candidates:
            try:
                if identity(path)[0] != born or not os.sched_getaffinity(int(path.name)) <= self.cores[kind]:
                    continue
            except OSError:
                continue
            counts[kind] += 1
            if kind == "game":
                groups.update(unit.split("/"))
        return groups, (counts["game"], counts["background"])

    def restore(self):
        if self.entries:
            self.scan(closing=True)
            # Threads born during the first pass may inherit the old pin.
            self.scan(closing=True)
            self.entries.clear()
            self.save()
