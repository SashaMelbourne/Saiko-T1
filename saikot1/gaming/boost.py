"""One user unit per game-mode session. No permanent systemd resource overrides."""
import json
import os
from pathlib import Path
import re
import select
import signal
import socket
import stat
import subprocess
import sys
import threading
import time

def ui(english, russian):
    locale = os.environ.get("LC_ALL") or os.environ.get("LC_MESSAGES") or os.environ.get("LANG", "")
    language = locale.split(".", 1)[0].split("@", 1)[0].replace("-", "_").split("_", 1)[0]
    return russian if language.lower() == "ru" else english


PRIORITY = re.compile(
    r"app-(?:steam|com\.valvesoftware\.steam|epic-games-launcher|net\.lutris\.lutris|"
    r"lutris|com\.heroicgameslauncher\.hgl|heroic|gamescope)(?:@|-[0-9])[^/]*\.(?:service|scope)",
    re.I,
)
PROFILES = "org.freedesktop.UPower.PowerProfiles"
BACKGROUND = "background.slice"


def relevant(name):
    return PRIORITY.fullmatch(name.replace(r"\x2d", "-")) is not None


def group_valid(rel):
    parts = Path(rel).parts
    return parts == (BACKGROUND,) or (len(parts) == 2 and parts[0] == "app.slice" and relevant(parts[1]))


class Weights:
    def __init__(self, root, journal):
        self.root, self.journal = root, journal
        self.entries = json.loads(journal.read_text()) if journal.exists() else {}

    def save(self):
        if self.entries:
            tmp = self.journal.with_suffix(".tmp")
            tmp.write_text(json.dumps(self.entries))
            tmp.replace(self.journal)
        else:
            self.journal.unlink(missing_ok=True)

    def read(self, rel):
        if not group_valid(rel):
            raise ValueError(ui("Unexpected group", "Неизвестная группа"))
        path = self.root / rel / "cpu.weight"
        # cgroupfs has no user-created links. Check the actual delegated controller.
        info = path.stat(follow_symlinks=False)
        if info.st_uid != os.getuid() or stat.S_ISLNK(info.st_mode):
            raise PermissionError(rel)
        return path, info.st_ino, int(path.read_text().strip())

    def update(self, game_units=None):
        apps = self.root / "app.slice"
        groups = [BACKGROUND]
        if game_units is not None:
            # The hybrid placement scan has already collected the unit names.
            groups.extend("app.slice/" + name for name in sorted(game_units) if relevant(name))
        elif apps.is_dir():
            groups.extend("app.slice/" + item.name for item in apps.iterdir() if relevant(item.name))
        if self.entries.keys() - set(groups):
            self.restore(keep=set(groups))
        for rel in groups:
            try:
                path, inode, before = self.read(rel)
                previous = self.entries.get(rel)
                if previous and previous[0] == inode:
                    continue  # never fight a manual edit
                value = max(1, before // 2) if rel == BACKGROUND else max(before, 300)
                if before == value:
                    continue
                self.entries[rel] = [inode, before, value]
                self.save()  # write-ahead snapshot, including for SIGKILL
                if self.read(rel)[1:] == (inode, before):
                    path.write_text(str(value))
            except OSError as error:
                if not isinstance(error, FileNotFoundError):
                    print(ui(f"Skipping {rel}: {error}", f"Пропуск {rel}: {error}"), file=sys.stderr)

    def restore(self, keep=frozenset()):
        for rel, (inode, before, applied) in list(self.entries.items()):
            if rel in keep:
                continue
            try:
                path, current, value = self.read(rel)
                if current == inode and value == applied:
                    path.write_text(str(before))
            except FileNotFoundError:
                pass  # the temporary unit no longer exists
            except OSError as error:
                print(ui(f"Could not restore {rel}: {error}", f"Не удалось восстановить {rel}: {error}"), file=sys.stderr)
                continue
            del self.entries[rel]
        self.save()
        if self.entries.keys() - keep:
            raise RuntimeError(ui("CPU rollback incomplete", "Не удалось полностью восстановить настройки CPU"))


def held(holds):
    return any(h.get("ApplicationId") == "org.kde.plasmashell"
               and h.get("Profile") == "performance"
               and h.get("Reason") in ("Saiko T1 Game Mode", "Игровой режим Saiko T1", "Игровой режим SaikoT1") for h in holds)


def current_theme():
    config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home()/".config"))
    marker = config / "kdedefaults/package"
    if marker.is_file():
        return marker.read_text().strip() in {"org.saiko.t1.light", "org.saiko.t1.dark"}
    return any(line.strip() in {"LookAndFeelPackage=org.saiko.t1.dark",
                                "LookAndFeelPackage=org.saiko.t1.light"}
               for line in (config/"kdeglobals").read_text().splitlines())


def notify(message):
    address = os.environ.get("NOTIFY_SOCKET")
    if address:
        with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as client:
            client.sendto(("STATUS=" + message).encode(), address.replace("@", "\0", 1)
                          if address.startswith("@") else address)


def power_manager():
    import dbus
    return dbus.SystemBus().get_object(PROFILES, "/org/freedesktop/UPower/PowerProfiles", introspect=False)


def has_hold(manager):
    return held(manager.Get(PROFILES, "ActiveProfileHolds",
                            dbus_interface="org.freedesktop.DBus.Properties", timeout=1))


def restore(weights, placement):
    try:
        placement.restore()
    finally:
        weights.restore()


def run(weights, placement, stop):
    import dbus
    session = dbus.SessionBus()
    manager = power_manager()
    owner = session.get_name_owner("org.kde.plasmashell")
    try:
        while not stop.is_set() and current_theme() and owner == session.get_name_owner("org.kde.plasmashell"):
            if not has_hold(manager) or stop.is_set():
                break
            groups, counts = placement.scan()
            weights.update(groups if placement.cores else None)
            if (placement.playing, counts) != placement.status:
                placement.status = (placement.playing, counts)
                state = Path(os.environ["XDG_RUNTIME_DIR"]) / "saiko-t1-playing.json"
                tmp = state.with_suffix(".tmp")
                tmp.write_text(json.dumps({"playing": placement.playing, "games":counts[0], "background":counts[1]}))
                tmp.replace(state)
                if placement.cores:
                    notify(ui(f"CPU · Games on P-cores: {counts[0]} · Background tasks on E-cores: {counts[1]}", f"CPU · игры на P-ядрах: {counts[0]} · фон на E-ядрах: {counts[1]}"))
            stop.wait(1)
    finally:
        restore(weights, placement)


def authorize(stop, uuid, executable, offset):
    # Only the standard KDE agent sees the password. No shell, sudo rules or
    # installed privileged daemon. A closed socket revokes this single request.
    client, peer = socket.socketpair()
    with client, peer:
        notify(ui("GPU · Waiting for password", "GPU · запрос пароля"))
        process = subprocess.Popen([*executable, f"+{offset}MHz"], stdin=peer)
        peer.close()
        confirmed = False
        try:
            # Do not send anything until the freshly authorized helper is ready.
            while not stop.is_set() and process.poll() is None:
                if select.select([client], [], [], 0.2)[0]:
                    if client.recv(1) != b"?" or stop.is_set():
                        break
                    client.sendall(uuid.encode("ascii") + b"+")
                    next_tick = time.monotonic() + 1
                    while not stop.is_set():
                        if select.select([client], [], [], 0.2)[0]:
                            reply = client.recv(1)
                            if reply == b"1":
                                confirmed = True
                                notify(ui(f"GPU · Core +{offset} MHz", f"GPU · ядро +{offset} МГц"))
                            elif reply in (b"E", b"T", b"U"):
                                notify({b"E": ui("GPU · Offset already changed", "GPU · смещение уже изменено"),
                                        b"T": ui("GPU · High temperature", "GPU · высокая температура"),
                                        b"U": ui("GPU · Offset unavailable", "GPU · смещение недоступно")}[reply])
                                return
                            else:
                                break
                        if not stop.is_set() and time.monotonic() >= next_tick:
                            client.sendall(b"+")
                            next_tick = time.monotonic() + 1
                    break
        except OSError:
            pass
        finally:
            client.close()
            try:
                process.wait(timeout=6 if confirmed else 0.5)
            except subprocess.TimeoutExpired:
                # The agent can still be waiting for a password. Its peer has
                # already gone away, so a late approval cannot change the card.
                pass
        if not stop.is_set():
            if process.returncode == 126:
                notify(ui("GPU · Overclock canceled", "GPU · разгон отменён"))
            elif confirmed:
                notify(ui("GPU · Check the offset", "GPU · проверь смещение") if process.returncode else ui("GPU · Overclock removed", "GPU · разгон снят"))
            else:
                notify(ui("GPU · Overclock unavailable", "GPU · разгон недоступен"))


def graphics(stop):
    opt_in = Path(os.environ.get("XDG_CONFIG_HOME", Path.home()/".config")) / "saiko-t1/gpu"
    if not opt_in.is_file():
        return
    # A legacy UUID-only opt-in always retains its original +30 MHz setting.
    entries = opt_in.read_text().split()
    if len(entries) not in (1, 2):
        return
    uuid = entries[0]
    offset = entries[1] if len(entries) == 2 else "30"
    if offset not in ("30", "90"):
        return
    if not re.fullmatch(r"GPU-[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}", uuid):
        return
    if not current_theme() or not has_hold(power_manager()) or stop.is_set():
        return
    guard = Path(__file__).with_name("gpu_guard.py")
    authorize(stop, uuid, ["/usr/bin/pkexec", "--disable-internal-agent", str(guard)], int(offset))


def main(action):
    stop = threading.Event()
    signal.signal(signal.SIGTERM, lambda *_: stop.set())
    if action == "gpu":
        graphics(stop)
        return
    # This user-only worker is launched with python -I. The privileged NVIDIA
    # guard is a standalone program and never imports this directory.
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from cores import Placement
    uid = os.getuid()
    base = Path(f"/sys/fs/cgroup/user.slice/user-{uid}.slice/user@{uid}.service")
    runtime = Path(os.environ["XDG_RUNTIME_DIR"])
    (runtime / "saiko-t1-playing.json").unlink(missing_ok=True)
    weights = Weights(base, runtime / "saiko-t1-weights.json")
    placement = Placement(runtime / "saiko-t1-affinity.json")
    restore(weights, placement)
    if action == "watch":
        run(weights, placement, stop)


if __name__ == "__main__":
    main(sys.argv[1])
