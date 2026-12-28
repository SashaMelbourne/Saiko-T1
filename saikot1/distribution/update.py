"""Saiko T1 Desktop versions and user-initiated GitHub release downloads."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
from urllib.request import HTTPRedirectHandler, Request, build_opener
from urllib.parse import urlsplit

if __package__:
    from .language import ui
else:
    # System Settings invokes this file with python -I. Load only its sibling.
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    try:
        from language import ui
    finally:
        sys.path.pop(0)

REPO = "SashaMelbourne/Saiko-T1"
SETUP = "Saiko-T1-Setup.sh"
THEMES = ("org.saiko.t1.dark", "org.saiko.t1.light")


def number(version):
    if not isinstance(version, str) or not re.fullmatch(r"[0-9]{1,6}(?:\.[0-9]{1,6}){2}", version):
        raise ValueError(ui("Invalid Saiko T1 version", "Неверная версия Saiko T1"))
    return tuple(map(int, version.split(".")))


def versions(folder):
    result = []
    for theme in THEMES:
        path = folder / theme / "metadata.json"
        if path.is_file():
            plugin = json.loads(path.read_text())["KPlugin"]
            if plugin["Id"] != theme:
                raise ValueError(ui(f"Unexpected theme in {path}", f"Неожиданная тема в {path}"))
            number(plugin["Version"])
            result.append(plugin["Version"])
    return result


def installed():
    data = Path(os.environ.get("XDG_DATA_HOME", Path.home()/".local/share"))
    return versions(data/"plasma/look-and-feel")


def status(root):
    package = versions(root)
    if len(package) != 2 or package[0] != package[1]:
        raise ValueError(ui("Incomplete Saiko T1 package. Download the full release.", "Неполный пакет Saiko T1. Скачайте полный архив."))
    current = installed()
    return dict(package=package[0], installed=" / ".join(dict.fromkeys(current)),
                older=any(number(v) > number(package[0]) for v in current))


class ReleaseRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        url = urlsplit(newurl)
        if url.scheme != "https" or url.hostname not in (
                "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"):
            raise ValueError(ui("Unexpected release redirect", "Неожиданное перенаправление при скачивании"))
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def request(url):
    req = Request(url, headers={"User-Agent": "Saiko-T1-Updater"})
    return build_opener(ReleaseRedirect).open(req, timeout=30)


def asset_url(version):
    number(version)
    return f"https://github.com/{REPO}/releases/download/v{version}/{SETUP}"


def latest():
    current = installed()
    if len(current) != 2 or current[0] != current[1]:
        raise ValueError(ui("Repair the local installation first", "Сначала восстановите установленную версию"))
    with request(f"https://api.github.com/repos/{REPO}/releases/latest") as response:
        release = json.loads(response.read(1024 * 1024))
    tag = release["tag_name"]
    if release["draft"] or release["prerelease"] or not tag.startswith("v"):
        raise ValueError(ui("Unexpected release", "Неподходящий выпуск"))
    version = tag[1:]
    info = {"installed": current[0]}
    if number(version) > number(current[0]):
        asset, = [a for a in release["assets"] if a["name"] == SETUP]
        if (asset["browser_download_url"] != asset_url(version)
                or asset["state"] != "uploaded" or not 0 < asset["size"] < 2**31
                or not re.fullmatch(r"sha256:[0-9a-f]{64}", asset["digest"] or "")):
            raise ValueError(ui("Missing or invalid installer", "Установщик отсутствует или повреждён"))
        info.update(version=version, digest=asset["digest"], size=asset["size"])
    return info


def download(version, digest, size, progress):
    # Pin all three values to the release the user accepted in System Settings.
    url = asset_url(version)
    if not 0 < size < 2**31 or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest):
        raise ValueError(ui("Invalid release data", "Неверные данные выпуска"))
    cache = Path(os.environ.get("XDG_CACHE_HOME", Path.home()/".cache"))/"saiko-t1/updates"
    cache.mkdir(parents=True, mode=0o700, exist_ok=True)
    target = cache / f"Saiko-T1-{version}-Setup.sh"
    h = hashlib.sha256()
    count, previous = 0, -1
    with request(url) as response, tempfile.NamedTemporaryFile(dir=cache, delete=False) as out:
        try:
            while chunk := response.read(1024 * 1024):
                count += len(chunk)
                if count > size:
                    raise ValueError(ui("Installer exceeds expected size", "Размер установщика больше ожидаемого"))
                h.update(chunk)
                out.write(chunk)
                percent = count * 100 // size
                if percent != previous:
                    progress(percent)
                    previous = percent
            if count != size or "sha256:" + h.hexdigest() != digest:
                raise ValueError(ui("Installer checksum mismatch", "Контрольная сумма установщика не совпадает"))
            out.close()
            os.replace(out.name, target)
        finally:
            Path(out.name).unlink(missing_ok=True)
    return target


def main():
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--local", action="store_true")
    mode.add_argument("--latest", action="store_true")
    mode.add_argument("--download", nargs=3)
    args = parser.parse_args()
    if args.local:
        result = status(Path.cwd())
    elif args.latest:
        result = latest()
    else:
        version, digest, size = args.download
        def progress(value):
            print(json.dumps({"progress": value}), flush=True)
        result = {"file": str(download(version, digest, int(size), progress))}
    print(json.dumps(result))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, TypeError, KeyError, AttributeError) as error:
        raise SystemExit(f"Saiko T1: {error}")
