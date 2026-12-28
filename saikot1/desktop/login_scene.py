"""Publish only the selected account's visual settings, never its config paths."""
import os
from pathlib import Path
import stat
import struct
import subprocess
import sys
import tempfile
from urllib.parse import unquote, urlsplit

FOLDER = Path("/var/lib/saiko-t1-login/scene")
HANDOFF = Path("/usr/lib/saiko-t1-login/login-depth")
SATURATION = HANDOFF.with_name("glass-saturation")
FIELDS = ("glass", "opticalGlass", "glassDepth", "refraction", "glassBlur",
          "reflections", "glint", "motion")
HEADER = struct.Struct(">4s9B")
SIZE = struct.Struct(">HH")
_last = None


def available(folder=FOLDER):
    try:
        info = folder.lstat()
        return stat.S_ISDIR(info.st_mode) and info.st_uid == os.getuid()
    except OSError:
        return False


def write(folder, name, emit):
    with tempfile.NamedTemporaryFile(dir=folder, delete=False) as out:
        path = Path(out.name)
        try:
            emit(out)
            out.flush()
            os.fchmod(out.fileno(), 0o640)
            os.replace(path, folder/name)
        finally:
            path.unlink(missing_ok=True)


def withdraw(folder=FOLDER):
    global _last
    if available(folder):
        (folder/"active").unlink(missing_ok=True)
        (folder/"pixels").unlink(missing_ok=True)
    _last = None


def image_key(photo):
    url = urlsplit(str(photo or ""))
    if url.scheme not in ("file", "") or url.netloc not in ("", "localhost"):
        return None
    path = Path(unquote(url.path) if url.scheme else str(photo or ""))
    if not path.is_absolute() or path.suffix.casefold() not in {".png",".jpg",".jpeg",".webp",".avif",".jxl"}:
        return None
    try:
        info = path.stat()
        if stat.S_ISREG(info.st_mode):
            return path, info.st_ino, info.st_mtime_ns, info.st_size
    except OSError:
        pass
    return None


def bitmap(key, light):
    # Decode as the desktop user. The greeter only accepts bounded RGB24 rows.
    image = None
    if key:
        from PIL import Image, ImageOps
        try:
            with Image.open(key[0]) as source:
                source.thumbnail((3840,3840), Image.Resampling.LANCZOS)
                ImageOps.exif_transpose(source, in_place=True)
                image = source if source.mode == "RGB" else source.convert("RGB")
                image.thumbnail((3840,2160) if image.width >= image.height else (2160,3840))
        except (OSError, ValueError, Image.DecompressionBombError):
            image = None
    if image is None:
        # A missing still must not leave the previous wallpaper behind.
        yield SIZE.pack(1,1) + (b"\x9c\x9c\xa0" if light else b"\x23\x23\x26")
        return
    # Keep one decoded image, not two additional full-size RGB buffers.
    yield SIZE.pack(*image.size)
    for y in range(0, image.height, 64):
        yield image.crop((0, y, image.width, min(y + 64, image.height))).tobytes()


def write_bitmap(out, key, light):
    if not key:
        out.writelines(bitmap(None, light))
        return
    # Keep the decoders and their allocation pools out of the resident
    # D-Bus service. Stream the same RGB rows straight to its temporary file.
    # Only the parent publishes the result after a successful exit.
    subprocess.run([sys.executable, "-B", __file__, "--bitmap", str(int(light))],
                   input=os.fsencode(key[0]), stdout=out, check=True, timeout=30)


def can_join_clock(preferences, photo, data):
    """Keep the original SP02 wire flag for matching progress indicators.

    Version 10 treats that flag as a request to hold the clock. Select its
    self-contained exit (SP01) until the new greeter is installed.
    """
    ui = Path(data)/"plasma/wallpapers/org.saiko.t1.glass/contents/ui"
    shader = Path(data)/"kwin/effects/saikot1scale/contents/shaders/login.frag"
    if not (preferences.get("splash") and preferences.get("motion") and HANDOFF.is_file()
            and shader.is_file() and (ui/"LoginBackdrop.qml").is_file() and image_key(photo)):
        return False
    def read(file, group, key, default=""):
        return subprocess.check_output(
            ["kreadconfig6", "--file", file, "--group", group,
             "--key", key, "--default", default], text=True, timeout=1).strip()
    try:
        theme = read("ksplashrc", "KSplash", "Theme")
        if theme not in ("org.saiko.t1.dark", "org.saiko.t1.light"):
            return False
        if read("ksplashrc", "KSplash", "Engine", "KSplashQML") != "KSplashQML":
            return False
        show = read("/etc/plasmalogin.conf", "Greeter", "ShowClock", "true")
        enabled = ("true", "1", "on", "yes")
        return show.lower() in enabled and read("kwinrc", "Plugins", "saikot1scaleEnabled").lower() in enabled
    except (OSError, subprocess.SubprocessError):
        return False


def publish(variant, preferences, photo, folder=FOLDER, *, join_clock=False):
    global _last
    if not available(folder):
        return False
    if variant not in ("light","dark"):
        withdraw(folder)
        return False
    light = variant == "light"
    key = image_key(photo)
    tag = (folder, key, light)
    try:
        # Both generations support the optional clock handoff. Older login
        # packages reject longer records, so negotiate before adding a byte.
        material = HEADER.pack(b"SP02" if join_clock else b"SP01",
                               light, *(preferences[k] for k in FIELDS))
        if SATURATION.is_file():
            level = preferences.get("windowSaturation", 120)
            if type(level) is not int or not 0 <= level <= 160:
                level = 120
            material = (b"SP04" if join_clock else b"SP03") + material[4:] + bytes([level])
        if _last != tag or not (folder/"pixels").is_file():
            write(folder, "pixels", lambda out: write_bitmap(out, key, light))
            _last = tag
        write(folder, "active", lambda out: out.write(material))
    except Exception:
        withdraw(folder)
        raise
    return True


if __name__ == "__main__" and sys.argv[1:] in (["--bitmap", "0"], ["--bitmap", "1"]):
    photo = Path(os.fsdecode(sys.stdin.buffer.read()))
    sys.stdout.buffer.writelines(bitmap(image_key(photo), sys.argv[2] == "1"))
