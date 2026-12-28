"""Select the visual frontend at startup, in the unprivileged Plasma Login account."""
import hashlib
import os
from pathlib import Path
import pwd
import stat
import struct
import sys
import tempfile

STOCK = Path("/usr/lib/plasma-login-greeter")
PACKAGE = Path("/usr/lib/saiko-t1-login")
STATE = Path("/var/lib/saiko-t1-login")
OPTIONS = (("light",0,1), ("glass",60,140), ("opticalGlass",0,1),
           ("glassDepth",0,100), ("refraction",0,100), ("glassBlur",0,100),
           ("reflections",0,100), ("glint",0,1), ("motion",0,150))
MAX_PIXELS = 3840 * 2160


def read_public(path, owner, limit):
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    with os.fdopen(fd,"rb") as stream:
        attrs = os.fstat(fd)
        if (not stat.S_ISREG(attrs.st_mode) or attrs.st_uid != owner or attrs.st_nlink != 1
                or attrs.st_size > limit or attrs.st_mode & 0o027):
            raise ValueError("Invalid visual file")
        data = stream.read(limit+1)
        if len(data) != attrs.st_size:
            raise ValueError("Incomplete visual file")
        return data


def material(data):
    schema = data[:4]
    fields = OPTIONS
    if schema in (b"SP03", b"SP04"):
        fields += (("windowSaturation",0,160),)
    elif schema not in (b"SP01", b"SP02"):
        raise ValueError("Unknown schema")
    if len(data) != 4+len(fields):
        raise ValueError("Unknown schema")
    result = "[Material]\n"
    if schema in (b"SP02", b"SP04"):
        result += "joinClock=1\n"
    for (name,low,high), value in zip(fields,data[4:]):
        if not low <= value <= high:
            raise ValueError(name)
        result += f"{name}={value}\n"
    return result.encode("ascii")


def photo(data):
    if len(data) < 4:
        raise ValueError("Short bitmap")
    w,h = struct.unpack(">HH",data[:4])
    if not (0 < w <= 3840 and 0 < h <= 3840 and w*h <= MAX_PIXELS and len(data)==4+3*w*h):
        raise ValueError("Invalid bitmap dimensions")
    return f"P6\n{w} {h}\n255\n".encode("ascii") + data[4:]


def snapshot(folder, owner, destination):
    attrs = folder.lstat()
    if not stat.S_ISDIR(attrs.st_mode) or attrs.st_uid != owner or attrs.st_mode & 0o027:
        raise ValueError("Visual directory")
    public = read_public(folder/"active", owner, 4+len(OPTIONS)+1)
    settings = material(public)
    image = photo(read_public(folder/"pixels", owner, 4+3*MAX_PIXELS))
    if public != read_public(folder/"active", owner, len(public)):
        raise ValueError("Theme changed")
    destination.mkdir(mode=0o700,exist_ok=True)
    for name,data in (("visual.ini",settings),("wall.ppm",image)):
        with tempfile.NamedTemporaryFile(dir=destination,delete=False) as tmp:
            tmp.write(data)
        os.replace(tmp.name,destination/name)


def compatible(stock, package):
    # A Plasma Login upgrade disables this build until the matching UI is rebuilt.
    return ((package/"saikot1-greeter").is_file() and
            (package/"stock.sha256").read_text().strip()==hashlib.sha256(stock.read_bytes()).hexdigest())


def choose(destination, stock=STOCK, package=PACKAGE, state=STATE):
    try:
        if compatible(stock, package):
            owner=int((state/"owner").read_text())
            snapshot(state/"scene",owner,destination)
            return package/"saikot1-greeter"
    except (OSError,ValueError,OverflowError):
        pass
    # Forget a previous screen in the login account as well.
    for name in ("visual.ini","wall.ppm"):
        try:
            (destination/name).unlink(missing_ok=True)
        except OSError:
            pass
    return stock


def main():
    if os.getuid() == 0 or pwd.getpwuid(os.getuid()).pw_name != "plasmalogin":
        return 1
    runtime=Path("/run/user")/str(os.getuid())
    if str(runtime)!=os.environ.get("XDG_RUNTIME_DIR"):
        return 1
    return 0 if choose(runtime/"saikot1-login") != STOCK else 1


if __name__ == "__main__":
    sys.exit(main())
