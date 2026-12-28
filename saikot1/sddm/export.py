#!/usr/bin/env python3
"""Build a relocatable, unprivileged bundle. Never write display manager configuration."""
import argparse
import gzip
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

HERE = Path(__file__).resolve().parent
GLASS = HERE.parent/"surfaces/glass/contents/ui"
if __package__:
    from ..desktop import engine
else:
    sys.path.insert(0, str(HERE.parent))
    from desktop import engine

ui = engine.ui


def material(defaults=False, motion=None):
    """Only copy validated, public visual values. Never expose a profile to the greeter."""
    prefs = engine.DEFAULTS if defaults else engine.preferences()
    keys = ("glass", "opticalGlass", "glassDepth", "refraction", "glassBlur",
            "reflections", "glint", "motion", "windowSaturation")
    values = {key[0].upper() + key[1:]: prefs[key] for key in keys}
    if motion is not None:
        if not engine.accepted("motion", motion):
            raise ValueError(ui("Motion must be an integer from 0 to 150", "Длительность анимаций должна быть целым числом от 0 до 150"))
        values["Motion"] = motion
    return values


def shaders(folder, software):
    qsb = next((shutil.which(x) for x in ("qsb6", "/usr/lib/qt6/bin/qsb", "qsb") if shutil.which(x)), None)
    if software or not qsb:
        return []
    compiled = []
    for source in (GLASS/"glass.vert", GLASS/"crystal.frag", GLASS/"clock.frag", HERE/"theme/form.frag"):
        target = folder/(source.name+".qsb")
        batchable = ["-b"] if source.suffix == ".vert" else []
        subprocess.run([qsb, *batchable, "--glsl", "300 es,330,150", "-o", target, source],
                       timeout=30, check=True)
        compiled.append(target)
    return compiled


def background(destination, light, image):
    if image:
        if not image.is_file() or image.suffix.lower() not in {".png", ".jpg", ".jpeg", ".webp"}:
            raise ValueError(ui(f"Expected a local PNG, JPEG or WebP file for {destination.name}", f"Для {destination.name} нужен локальный файл PNG, JPEG или WebP"))
        target = destination/("Wallpaper" + image.suffix.lower())
        shutil.copyfile(image, target)
    else:
        target = destination/"Wallpaper.png"
        renderer = shutil.which("rsvg-convert")
        if not renderer:
            raise RuntimeError(ui("Default backdrops require rsvg-convert or provide --light and --dark images.", "Для стандартных фонов нужен rsvg-convert. Можно указать свои изображения через --light и --dark."))
        start, middle, end, accent = ("#d5e0e5", "#f7e3cb", "#9d758b", "#fff3de") if light else (
            "#0a1927", "#37405b", "#1a101e", "#c89a95")
        svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="3840" height="2160" viewBox="0 0 1600 900">
<defs>
 <linearGradient id="sky" x1="25%" x2="58%" y1="0%" y2="100%">
  <stop offset="0" stop-color="{start}"/><stop offset=".58" stop-color="{middle}"/><stop offset="1" stop-color="{end}"/>
 </linearGradient>
 <linearGradient id="wave" x1="0" x2="0" y1="0" y2="1">
  <stop offset="0" stop-color="{accent}" stop-opacity=".55"/><stop offset="1" stop-color="{end}" stop-opacity="0"/>
 </linearGradient>
 <radialGradient id="glow"><stop offset="0" stop-color="{accent}" stop-opacity=".58"/><stop offset="1" stop-color="{accent}" stop-opacity="0"/></radialGradient>
</defs>
<path fill="url(#sky)" d="M0 0H1600V900H0Z"/>
<ellipse cx="1360" cy="450" rx="840" ry="500" fill="url(#glow)"/>
<path fill="url(#wave)" d="M-50 600 C460 295 640 925 1210 564 Q1510 351 1650 378 V990H-50Z"/>
<path fill="url(#wave)" opacity=".58" d="M-50 818 C380 400 930 1006 1650 562 V970H-50Z"/>
</svg>\n'''
        subprocess.run([renderer, "--format=png", "--output", target], input=svg.encode(),
                       timeout=40, check=True)
    return target


def archive(folder):
    """The KDE SDDM installer looks for metadata.desktop one directory down."""
    # SDDM's selected theme is the internal folder name, independent of the download.
    variant = folder.name.rsplit("-", 1)[1].title()
    dest = folder.with_name(f"Saiko-T1-SDDM-{variant}.tar.gz")
    with dest.open("wb") as stream, gzip.GzipFile(filename="", fileobj=stream, mode="wb",
                                               compresslevel=4, mtime=0) as compressed:
        with tarfile.open(fileobj=compressed, mode="w", format=tarfile.USTAR_FORMAT) as tar:
            for entry in [folder, *sorted(folder.iterdir())]:
                info = tar.gettarinfo(str(entry), arcname=str(entry.relative_to(folder.parent)))
                info.uid = info.gid = info.mtime = 0
                info.uname = info.gname = "root"
                info.mode = 0o755 if entry.is_dir() else 0o644
                if entry.is_dir():
                    tar.addfile(info)
                else:
                    with entry.open("rb") as source:
                        tar.addfile(info, source)


def export(out, *, light=None, dark=None, software=False, motion=None, defaults=False):
    out = Path(out).absolute()
    glass = material(defaults, motion)
    options = "".join(f"{key}={str(value).lower()}\n" for key, value in glass.items())
    if out.exists() or out.is_symlink():
        raise FileExistsError(ui("Choose a new export directory", "Выберите новый каталог для экспорта"))
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".saikot1-export-", dir=out.parent) as temp:
        root = Path(temp)/"bundle"
        plasma = root/"plasma-login"
        plasma.mkdir(parents=True)
        compiled = shaders(Path(temp), software)
        for variant, image in (("Light", light), ("Dark", dark)):
            name = "saiko-t1-" + variant.lower()
            folder = root/"sddm"/name
            folder.mkdir(parents=True)
            shutil.copyfile(HERE.parent/"optics/LICENSE.cutefish", folder/"LICENSE.cutefish")
            for item in ("Main.qml", "FormGlass.qml", "Choice.qml", "KeyButton.qml", "LoginGlyph.qml", "LoginDeparture.qml",
                         "PanelKeyboard.qml", "KWinKeyboard.qml"):
                shutil.copyfile(HERE/"theme"/item, folder/item)
            for item in ("Glass.qml", "GlassClock.qml", "ClockDate.qml", "Cachy.svg",
                         "Inter-Regular.ttf", "Inter-SemiBold.ttf", "LICENSE.Inter"):
                shutil.copyfile(GLASS/item, folder/item)
            for artifact in compiled:
                shutil.copyfile(artifact, folder/artifact.name)
            (folder/"Features.js").write_text(".pragma library\nvar shaderReady = " +
                                               ("true" if compiled else "false") + "\n")
            photo = background(folder, variant == "Light", image)
            # Plasma Login accepts these files through its ordinary Image selector.
            # No local paths, private shell overrides or third-party greeter code.
            shutil.copyfile(photo, plasma/(variant + photo.suffix))
            (folder/"theme.conf").write_text("[General]\n" + f"Palette={variant}\n" + options +
                                             f"type=image\nbackground={photo.name}\nshowClock=true\nneedsFullUserModel=false\n")
            (folder/"metadata.desktop").write_text(f"""[SddmGreeterTheme]
Name=Saiko T1 {variant}
Description=Glass login screen for KDE
Description[ru]=Стеклянный экран входа для KDE
Author=Saiko
Type=sddm-theme
Version=1.2
MainScript=Main.qml
ConfigFile=theme.conf
Theme-Id={name}
Theme-API=2.0
QtVersion=6
""")
            archive(folder)
        (root/"manifest.json").write_text(json.dumps({
            "version":1, "shaders":bool(compiled), "motion":glass["Motion"], "material":glass,
            "customBackgrounds":{"Light":bool(light), "Dark":bool(dark)},
        }, indent=2)+"\n")
        if (HERE/"README.md").is_file():
            shutil.copyfile(HERE/"README.md",root/"README.md")
        for entry in root.rglob("*"):
            entry.chmod(0o755 if entry.is_dir() else 0o644)
        root.chmod(0o755)
        root.rename(out)
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=ui(__doc__, "Собрать переносимый пакет экрана входа без изменения настроек диспетчера входа."))
    cli.add_argument("output", type=Path)
    cli.add_argument("--light", type=Path, help=ui("Local still image you own or can redistribute", "Локальное изображение, которое вы можете распространять"))
    cli.add_argument("--dark", type=Path, help=ui("Local still image you own or can redistribute", "Локальное изображение, которое вы можете распространять"))
    cli.add_argument("--software", action="store_true", help=ui("Use the static vector instead of compiling the shader", "Использовать векторное изображение без сборки шейдера"))
    cli.add_argument("--defaults", action="store_true", help=ui("Use Saiko T1 defaults instead of the current KDE profile", "Использовать исходные настройки Saiko T1 без параметров текущего профиля KDE"))
    cli.add_argument("--motion", type=int, metavar="0..150", help=ui("Override the saved animation duration", "Задать длительность анимаций при экспорте"))
    args = cli.parse_args()
    if args.motion is not None and not 0 <= args.motion <= 150:
        cli.error(ui("--motion requires an integer from 0 to 150", "Для --motion укажите целое число от 0 до 150"))
    print(export(args.output, light=args.light, dark=args.dark, software=args.software,
                 motion=args.motion, defaults=args.defaults))
