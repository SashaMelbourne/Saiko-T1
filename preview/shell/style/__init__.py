"""Build the optional Qt 6 widget style without modifying system Qt paths."""
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

KEY = "SaikoT1"
HERE = Path(__file__).resolve().parent


def compile_style(tokens, output, key=KEY, fixture_inkqa=False):
    spec = tokens["places"]
    # Calendar popups use the same light foreground in both profiles.
    weekend = bytes(round(.35*a + .65*243) for a in bytes.fromhex(tokens["color"]["danger"][1:]))
    s = dict(surface=int(tokens["color"]["window"][1:3], 16), alpha=round(255*tokens["window"]["chrome"]),
             weekend=int.from_bytes(weekend, "big"),
             ink=int(tokens["color"]["highlight"][1:3], 16), text=int(tokens["color"]["text"][1:3],16),
             popup=int(tokens["color"]["popup"][1:3],16), headerRadius=tokens["radius"]["header"],
             menuRadius=tokens["radius"]["menu"], embedded=round(255*tokens["alpha"]["embeddedMenu"]),
             tipRadius=tokens["radius"]["tooltip"],
             sidebar=round(255*tokens["window"]["sidebarLayer"]),
             paperLayer=round(255*tokens["window"]["canvasLayer"]),
             layer=round(255*tokens["window"]["contentLayer"]), canvas=int(tokens["color"]["canvas"][1:3],16),
             field=round(255*tokens["window"]["fieldLayer"]), pressed=round(255*tokens["alpha"]["pressed"]),
             # Compact embedded QMenu actions are a tertiary semantic control,
             # not a second optical lens or opaque application canvas.
             menuButtonPaint=int(tokens["button"]["tertiary"]["paint"][1:3],16),
             menuButtonNormal=round(255*tokens["button"]["tertiary"]["alpha"][0]),
             menuButtonHover=round(255*tokens["button"]["tertiary"]["alpha"][1]),
             menuButtonPressed=round(255*tokens["button"]["tertiary"]["alpha"][2]),
             menuButtonDisabled=round(255*tokens["button"]["disabled"]["alpha"][0]),
             menuButtonFocusWidth=tokens["button"]["focus"]["width"],
             menuButtonFocusInset=tokens["button"]["focus"]["inset"],
             # Standard embedded actions share these canonical role values across
             # native QWidget and QQC2 Desktop. No independent optical lens.
             **{f"action{role.title()}{state.title()}":round(255*tokens["button"][role]["alpha"][index])
                for role in ("secondary","selected","disabled")
                for index,state in enumerate(("normal","hover","pressed"))},
             **{f"action{role.title()}Paint":int(tokens["button"][role]["paint"][1:3],16)
                for role in ("secondary","selected","disabled")},
             divider=round(255*tokens["alpha"]["divider"]),
             hover=round(255*tokens["alpha"]["highlight"]), selected=round(255*tokens["alpha"]["selected"]),
             both=round(255*tokens["alpha"]["selectedHover"]), radius=tokens["radius"]["item"],
             **{k:spec[k] for k in ("gutter", "inset", "row", "sidebarMin")})
    output = Path(output).resolve()
    output.parent.mkdir(exist_ok=True, parents=True)
    libexec = subprocess.check_output(["pkg-config","--variable=libexecdir","Qt6Core"],text=True).strip()
    flags = shlex.split(subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Widgets","Qt6QuickWidgets","KF6WindowSystem","Qt6DBus","wayland-client"],text=True))
    qtver=subprocess.check_output(["pkg-config","--modversion","Qt6Gui"],text=True).strip()
    inc=Path(subprocess.check_output(["pkg-config","--variable=includedir","Qt6Gui"],text=True).strip())
    flags += ["-I"+str(inc/part/qtver/sub) for part in ("QtGui","QtCore") for sub in ("",part)]
    if fixture_inkqa:flags.append("-DSAIKO_MENU_INK_QA")
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        root = Path(temp)
        for file in ("style.cpp","configglass.h","popupglass.h","quickcontrols.h","filecontrols.h","roundedpanel.h","quicklook.h",
                     "managedpalette.h","tabs.h"):
            shutil.copyfile(HERE/file,root/file)
        shutil.copyfile(HERE.parent/"kit/menu_material.generated.h",root/"menu_material.generated.h")
        (root/"style.json").write_text((HERE/"style.json").read_text().replace(KEY,key))
        (root/"theme.h").write_text("namespace theme {\nconstexpr auto key = "+json.dumps(key)+";\n"+"".join(
            f"constexpr int {key} = {int(value)};\n" for key,value in s.items())+"}\n")
        subprocess.run([Path(libexec)/"moc","style.cpp","-o","style.moc"],cwd=root,check=True)
        subprocess.run(["g++","-std=c++20","-O2","-fPIC","-shared","style.cpp","-o",output.name,
                        *flags],cwd=root,check=True)
        os.replace(root/output.name,output)


def plugin_path(home, key=KEY):
    return home/".local/lib/qt6/plugins/styles"/(key+".so")


def install_label(data, tokens, key=KEY):
    """Give the existing Qt style key a display name in KDE's style chooser."""
    path = data/"kstyle/themes"/(key.lower()+".themerc")
    text = f'[Misc]\nName={tokens["name"]}\n\n[KDE]\nWidgetStyle={key}\n'
    if not path.is_symlink() and not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("x", encoding="utf-8") as file:
            file.write(text)


if __name__ == "__main__":
    import sys
    compile_style(json.loads((HERE.parents[1]/"tokens.json").read_text()), sys.argv[1])


def plugin_environment(config, enable):
    """Expose the user plugin directory without forcing any application style."""
    env = config/"environment.d/65-saiko-t1.conf"
    snippet = ('# Saiko T1 Qt 6 widget style\n'
               'QT_PLUGIN_PATH=${HOME}/.local/lib/qt6/plugins:${QT_PLUGIN_PATH:-/usr/lib/qt6/plugins}\n')
    files = {env: snippet}
    if "SAIKOT1_NIX_TOOLS" in os.environ:
        # NixOS rebuilds the plugin path when Plasma Login starts the session.
        files[config/"plasma-workspace/env/65-saiko-t1.sh"] = (
            '#!/bin/sh\n# Saiko T1 Qt 6 widget style\n'
            'export QT_PLUGIN_PATH="$HOME/.local/lib/qt6/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"\n')
    for path, content in files.items():
        if path.is_symlink() or (path.exists() and (not path.is_file() or path.read_bytes() != content.encode())):
            if __package__ and __package__.endswith(".windows.widgets"):
                from ...distribution.language import ui
            else:
                from distribution.language import ui
            if enable:
                raise ValueError(ui(f"Existing {path} preserved", f"Сохранён существующий файл {path}"))
            print(ui(f"Keeping custom Qt environment: {path}", f"Сохранены пользовательские настройки Qt в {path}"))
            continue
        if not enable:
            path.unlink(missing_ok=True)
    if enable:
        for path, content in files.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists():
                with path.open("x") as stream:
                    stream.write(content)
                    if path.suffix == ".sh":
                        os.fchmod(stream.fileno(), 0o700)
