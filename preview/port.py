# SPDX-License-Identifier: GPL-2.0-or-later
"""Stage the portable RC on the unmodified public desktop. Run via Setup."""
import base64
import ctypes
import fcntl
import hashlib
import json
import os
from pathlib import Path
import stat
import subprocess as sp
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
BASE = ROOT.parent / "stable"
SETUP = BASE / "Saiko-T1-Setup.sh"
VERSION = "2.0.0-rc.1"
HOME = Path.home()
DATA = HOME / ".local/share"
STATE = HOME / ".local/state"
DESK = DATA / "saiko-t1/desktop"
LIB = HOME / ".local/lib/saiko-t1-rc1"
MARK = STATE / "saiko-t1-desktop/rc1.json"
def need(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def inspect(path):
    need(HOME in path.parents and path.resolve() == path and not path.is_symlink(),
         f"Unsupported redirect at {path.name}")
    if not path.exists():
        return None
    st = path.stat()
    need(stat.S_ISREG(st.st_mode) and st.st_uid == os.getuid() and st.st_nlink == 1
         and st.st_size < 32 * 1024**2, f"Unexpected file at {path.name}")
    return [sha(path.read_bytes()), stat.S_IMODE(st.st_mode)]


def sync(folder):
    fd = os.open(folder, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def create(tmp, path):
    # Linux renameat2 with RENAME_NOREPLACE cannot leave a second hard link.
    libc = ctypes.CDLL(None, use_errno=True)
    if libc.renameat2(-100, os.fsencode(tmp), -100, os.fsencode(path), 1):
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err))


def write(path, data, mode, old):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=ROOT.parent, delete=False) as out:
        tmp = Path(out.name)
        try:
            out.write(data)
            os.fchmod(out.fileno(), mode)
            out.flush()
            os.fsync(out.fileno())
            out.close()
            need(inspect(path) == old, f"Concurrent change at {path.name}")
            if old is None:
                create(tmp, path)
            else:
                os.replace(tmp, path)
            sync(path.parent)
        finally:
            tmp.unlink(missing_ok=True)
    need(inspect(path) == [sha(data), mode], f"Write failed at {path.name}")


def base_version():
    paths = [DATA / f"plasma/look-and-feel/org.saiko.t1.{t}/metadata.json"
             for t in ("dark", "light")]
    if all(inspect(p) is None for p in paths):
        return False
    for p in paths:
        need(inspect(p), "Incomplete Desktop. Restore 1.6.5 first.")
        info = json.loads(p.read_bytes())["KPlugin"]
        need(info["Id"] == p.parent.name and info["Version"] == "1.6.5",
             "This tester package requires 1.6.5.")
    return True



sys.path.insert(0,str(ROOT/"desktop"))
import optics,rc_panel
def base_lock():
    path = MARK.parent / "install.lock"
    need(inspect(path), "No public Desktop install lock")
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)


PANEL = DATA/"plasma/plasmoids/org.saiko.paneltype/contents/ui"
LEFT = PANEL/"SaikoLeft"
MANIFEST = LEFT/"Native/left.json"
PLUGINS = HOME/".local/lib/qt6/plugins"
EFFECTS = PLUGINS/"kwin/effects/plugins"
KCM = PLUGINS/"plasma/kcms/systemsettings/kcm_saikot1.so"
BACKUP = MARK.with_name("rc1-transition.json")
GLASS = DATA/"saiko-t1/glass.sha256"
BUILD = ROOT/"build"
LAUNCHERS = {
    "org.saiko.Search": ("saiko-search", "Saiko Spotlight", "system-search"),
    "org.saiko.Focus": ("saiko-focus", "Saiko Focus", "org.saiko.Focus"),
    "org.saiko.SettingsRC": ("systemsettings", "Saiko System Settings", "preferences-system"),
}


def files():
    plan = {DESK/name: ROOT/"desktop"/name for name in
            ("engine.py","stats.py","material_roles.py","optics.py","rc_panel.py","desktop.py")}
    for name in ("saikot1clock.so","saikot1glass.so"):
        plan[EFFECTS/name] = BUILD/"plugins/kwin/effects/plugins"/name
    for name in ("SaikoT1.so","SaikoT1Light.so"):
        plan[PLUGINS/"styles"/name] = BUILD/"plugins/styles"/name
    plan[KCM] = BUILD/"kcm"/KCM.relative_to(HOME)
    plan[LIB/"systemsettings"] = BUILD/"native-settings/bin/systemsettings"
    plan[LIB/"saiko-search"] = BUILD/"native/saiko-search"
    plan[LIB/"saiko-focus"] = BUILD/"focus/saiko-focus"
    plan[DATA/"icons/hicolor/scalable/apps/org.saiko.Focus.svg"] = ROOT/"browser-source/preview/focus.svg"
    for src in sorted((ROOT/"search/ui").iterdir()):
        plan[LIB/"ui"/src.name] = src
    for src in sorted((ROOT/"shell/ui").rglob("*")):
        if src.is_file():
            rel = src.relative_to(ROOT/"shell/ui")
            plan[PANEL/rel] = BUILD/"panel"/rel
    for name in ("ClockScene/libclocklink.so","NotificationScene/Native/libnotificationmaterial.so",
                 "SaikoLeft/Native/libsaikoleft.so","SaikoLeft/libsaikodevices.so",
                 "SaikoLeft/ui/CarouselEdgeFade.frag.qsb","SaikoLeft/ui/digits.frag.qsb","SaikoLeft/ui/Features.js"):
        plan[PANEL/name] = BUILD/"panel"/name
    for key in LAUNCHERS:
        plan[DATA/"applications"/(key+".desktop")] = None
    plan[DESK/"rc1-defaults.json"] = None
    plan[GLASS] = None
    plan[MANIFEST] = None
    return plan


PLAN = files()
TARGETS = list(PLAN)


def shared():
    return json.loads((ROOT/"base.json").read_bytes())


def key(p):
    return str(p.relative_to(HOME))


def enabled():
    for unit in ("saiko-t1-accent.path", "saiko-t1-desktop.service"):
        sp.run(["systemctl", "--user", "is-enabled", "--quiet", unit], check=True, timeout=12)


def prereqs():
    need(base_version(), "Desktop base missing")
    for p in (KCM, HOME/".local/bin/saikot1-settings",
              HOME/".config/systemd/user/saiko-t1-desktop.service", MARK.parent/"active.json"):
        need(inspect(p) and p.stat().st_size, f"Missing Desktop component: {p.name}")
    for p in (DESK/"update.py", DESK.parent/"gaming/cores.py"):
        need(inspect(p) and inspect(p)[0] == shared()[key(p)], "Unexpected core component")


def stock():
    prereqs()
    allowed = shared()
    for path in PLAN:
        st = inspect(path)
        if key(path) in allowed:
            need(st and st[0] == allowed[key(path)], f"Unexpected 1.6.5 file: {path.name}")
        elif path == KCM or path in (PLUGINS/"styles/SaikoT1.so", PLUGINS/"styles/SaikoT1Light.so",
                                         EFFECTS/"saikot1glass.so", GLASS):
            if st and path != GLASS:
                elf = path.read_bytes()
                need(elf.startswith(b"\x7fELF"), "Invalid existing Qt plugin")
                if path == KCM:
                    need(b"SaikoT1Module" in elf and b"org.saiko.T1Settings" in elf,
                         "Unexpected settings module")
                elif path.parent == PLUGINS/"styles":
                    need(b"SaikoT1Plugin" in elf and path.stem.encode() in elf,
                         "Unexpected style module")
        else:
            need(st is None, f"Unowned file: {path.name}")
    if inspect(GLASS) or inspect(EFFECTS/"saikot1glass.so"):
        need(optics.managed(HOME, DATA), "Existing KWin optics differ from the 1.6.5 stamp")


def hosts():
    import shutil
    client = shutil.which("qdbus6") or shutil.which("qdbus-qt6") or shutil.which("qdbus")
    need(client, "Install Qt DBus tools to check the Saiko layout")
    script = ('var a=panels(),n=0; for(var i=0;i<a.length;i++){'
              'if(a[i].widgets().some(w=>w.type==="org.saiko.paneltype"))n++;} print(n);')
    n = sp.check_output([client,"org.kde.plasmashell","/PlasmaShell",
                         "org.kde.PlasmaShell.evaluateScript",script],timeout=15,text=True).strip()
    need(n=="4", "Left requires the four Saiko panel hosts. Use --update to keep your layout.")


def clean():
    need(inspect(MARK) is None and inspect(BACKUP) is None,
         "Use --status or --rollback before installing another build.")
    for p in (LIB, LEFT, PANEL/"ClockScene",PANEL/"NotificationScene",PANEL/"AppCatalog"):
        need(not p.is_symlink() and not p.exists(), "Existing optional module: "+p.name)


def mounts():
    need(hasattr(ctypes.CDLL(None), "renameat2"), "Linux renameat2 required")
    need(not any(c in str(HOME) for c in '\n\r"\\$`%\t'), "Unsupported home directory")
    for path in [MARK, BACKUP, *TARGETS]:
        inspect(path)
        parent = path.parent
        while not parent.exists():
            parent = parent.parent
        need(parent.stat().st_dev == ROOT.parent.stat().st_dev, "Split home mounts unsupported")


def content(use_left):
    result = {}
    for p, src in PLAN.items():
        if src is not None:
            need(src.is_file() and not src.is_symlink(), "Build incomplete: "+src.name)
            data = src.read_bytes()
        elif p == GLASS:
            stamp = optics.kwin_build()
            need(stamp, "Cannot verify the local KWin ABI")
            data = (sha(result[EFFECTS/"saikot1glass.so"])+" "+stamp+"\n").encode()
        elif p == MANIFEST:
            data = json.dumps({key(f):sha(b) for f,b in result.items()},sort_keys=True).encode()
        elif p == DESK/"rc1-defaults.json":
            data = json.dumps({"left":use_left}).encode()
        else:
            binary,label,icon = LAUNCHERS[p.stem]
            arg = " kcm_saikot1" if binary == "systemsettings" else ""
            data = (f'[Desktop Entry]\nType=Application\nName={label}\nIcon={icon}\n'
                    f'Terminal=false\nCategories=Utility;\nExec="{LIB/binary}"{arg}\n').encode()
        result[p] = data
    return result


def pack(data):
    return (json.dumps(data,sort_keys=True)+"\n").encode()


def transition():
    meta = inspect(BACKUP)
    need(meta and meta[1] == 0o600, "Missing private recovery record")
    obj = json.loads(BACKUP.read_bytes())
    need(obj["version"] == VERSION and set(obj["old"]) == set(obj["files"]) == {key(p) for p in PLAN},
         "Unknown recovery record")
    return obj


def receipt(obj):
    return pack(dict(version=VERSION,phase="ready",files=obj["files"]))


def check():
    prereqs()
    meta = transition()
    need(inspect(MARK) == [sha(receipt(meta)),0o600], "Incomplete release. Use --rollback.")
    for p in PLAN:
        need(inspect(p) == meta["files"][key(p)], "Changed file: "+p.name)
    need(rc_panel.verified(DATA), "Left validation failed or recovery mode requested")
    enabled()
    print(VERSION, "ready, core 1.6.5", len(PLAN), "verified files")


def rollback():
    if inspect(BACKUP) is None:
        clean()
        stock()
        print("Already on Desktop 1.6.5")
        return
    need(base_version(), "Base version changed")
    obj = transition()
    records = {}
    if inspect(MARK):
        need(inspect(MARK)==[sha(receipt(obj)),0o600], "Unrecognized active receipt")
    for p in PLAN:
        old = obj["old"][key(p)]
        previous = None if old is None else old[:2]
        current = obj["files"][key(p)]
        if previous is not None:
            need(sha(base64.b64decode(old[2],validate=True))==old[0], "Invalid recovery data")
        need(inspect(p) in (previous,current), "Edited file, preserve edits first: "+p.name)
        records[p] = (old,previous,current)
    dirs = {HOME/d for d in obj["dirs"]}
    need(dirs <= {d for path in PLAN for d in path.parents if HOME in d.parents}, "Unexpected directory")
    for d in dirs:
        if d.exists():
            need(d.resolve()==d and set(d.iterdir()) <= dirs|set(PLAN), "Unmanaged file in "+d.name)
    if inspect(MARK):
        MARK.unlink()
        sync(MARK.parent)
    for p in reversed(TARGETS):
        old,previous,current = records[p]
        if inspect(p)==previous:
            continue
        need(inspect(p)==current, "Concurrent modification")
        if old is None:
            p.unlink()
            sync(p.parent)
        else:
            write(p,base64.b64decode(old[2]),old[1],current)
        need(inspect(p)==previous, "Restore failed")
    for d in sorted(dirs,key=lambda p:-len(p.parts)):
        if d.exists():
            d.rmdir()
            sync(d.parent)
    BACKUP.unlink()
    sync(BACKUP.parent)
    print("Restored Desktop 1.6.5. Log out and back in.")


def install(data):
    clean()
    stock()
    enabled()
    dirs = sorted({key(d) for path in PLAN for d in path.parents if HOME in d.parents and not d.exists()})
    obj = dict(version=VERSION,files={},old={},dirs=dirs)
    for p, raw in data.items():
        old = inspect(p)
        obj["old"][key(p)] = None if old is None else [*old,base64.b64encode(p.read_bytes()).decode()]
        mode = 0o755 if p in (LIB/name for name,_,_ in LAUNCHERS.values()) else 0o644
        obj["files"][key(p)] = [sha(raw),mode]
    write(BACKUP,pack(obj),0o600,None)
    try:
        for path,raw in data.items():
            prior = obj["old"][key(path)]
            write(path,raw,obj["files"][key(path)][1],prior[:2] if prior else None)
        need(all(inspect(p)==obj["files"][key(p)] for p in PLAN), "Incomplete RC")
        write(MARK,receipt(obj),0o600,None)
        check()
    except BaseException:
        rollback()
        raise
    print("Staged Saiko T1", VERSION, "on Desktop 1.6.5. Log out and back in.")


def main(args):
    need(os.getuid()!=0 and HOME.resolve()==HOME,"Use a regular Plasma account")
    for k,p in [("XDG_DATA_HOME", DATA),("XDG_STATE_HOME",STATE),("XDG_CONFIG_HOME",HOME/".config")]:
        need(Path(os.environ.get(k) or p)==p, "Unsupported "+k)
    if args in (["--rollback"],["--status"]):
        base_lock()
        return rollback() if args==["--rollback"] else check()
    update = args in (["--update"],["--update","--left"])
    fresh = len(args)==2 and args[0] in ("--dark","--light") and args[1] in ("--keep-layout","--t1-layout")
    need(fresh or update or args==["--check"], "Unrecognized arguments")
    need(os.environ.get("WAYLAND_DISPLAY") and os.environ.get("XDG_SESSION_TYPE")=="wayland","Use Plasma Wayland")
    mounts()
    clean()
    existing = base_version()
    if existing:
        need(not fresh,"Use --update on 1.6.5")
        if args[-1]=="--left":
            hosts()
        base_lock()
        stock()
        enabled()
    else:
        need(not update and not any(inspect(p) for p in PLAN),"Existing optional component or no base for update")
    sp.run(["bash",SETUP,"--check"],check=True)
    sp.run(["bash",ROOT/"native.sh"],check=True)
    data = content(args[-1] in ("--t1-layout","--left"))
    if args==["--check"]:
        return
    if fresh:
        clean()
        need(not base_version() and not any(inspect(p) for p in PLAN),"Concurrent Desktop installation")
        sp.run(["bash",SETUP,*args],check=True)
        base_lock()
    if args[-1] == "--t1-layout":
        hosts()
    install(data)


if __name__ == "__main__":
    try:
        fd = os.open(HOME, os.O_RDONLY | os.O_DIRECTORY)
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        main(sys.argv[1:])
    except (OSError, ValueError, TypeError, KeyError, IndexError, RuntimeError, sp.CalledProcessError) as exc:
        sys.exit(f"Saiko RC: {exc}")
