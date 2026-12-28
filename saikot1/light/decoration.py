"""Light Aurorae v2 theme, sharing the frame, mask and layout with Saiko T1."""
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
from tempfile import TemporaryDirectory


_spec = spec_from_file_location(
    "_saikot1_aurorae", Path(__file__).resolve().parents[1] / "windows/decoration.py"
)
_base = module_from_spec(_spec)
_spec.loader.exec_module(_base)

NAME = "SaikoT1Light"
LIBRARY = _base.LIBRARY
THEME = "__aurorae__svg__" + NAME
PLUGIN = _base.PLUGIN
GROUP = _base.GROUP


def settings():
    return {("kwinrc", GROUP, "library"): LIBRARY, ("kwinrc", GROUP, "theme"): THEME}


def build(tokens: dict, target: Path) -> None:
    # Stage the common output first. The dark theme and its rc stay untouched.
    target.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=target.parent) as temp:
        stage = Path(temp)
        _base.build(tokens, stage)
        (stage / (_base.NAME + "rc")).rename(stage / (NAME + "rc"))
        metadata = stage / "metadata.desktop"
        metadata.write_text(metadata.read_text()
                            .replace(f"X-KDE-PluginInfo-Name={_base.NAME}\n",
                                     f"X-KDE-PluginInfo-Name={NAME}\n"))

        # The shared renderer draws white hover and press fills. Only invert
        # those fills, never the white coverage mask used by KWin for blur.
        highlight = tokens["color"]["highlight"]
        for button in _base.BUTTONS:
            svg = stage / (button + ".svg")
            svg.write_text(svg.read_text().replace('fill="white"', f'fill="{highlight}"'))
        for file in stage.iterdir():
            file.replace(target / file.name)


def install(tokens: dict, data: Path) -> bool:
    if not PLUGIN.is_file():
        return False
    build(tokens, data / "aurorae/themes" / NAME)
    return True
