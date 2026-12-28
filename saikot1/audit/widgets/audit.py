"""List installed Plasma applets without loading plugin code or reading user settings."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
from windows.decoration import PLUGIN_ROOT

PREFIX = "org.kde.plasma."
GROUPS = {
    "shell": "org.kde.desktopcontainment org.kde.panel grouping systemtray panelspacer marginsseparator",
    "windows": "activitybar activitypager icontasks minimizeall pager showActivityManager showdesktop taskmanager windowlist",
    "launchers": "org.kde.milou quicklaunch appmenu kicker kickerdash kickoff",
    "clock": "analogclock binaryclock calendar digitalclock fuzzyclock timer",
    "files": "folder icon mediaframe",
    "utilities": "calculator colorpicker notes fifteenpuzzle",
    "session": "kimpanel konsoleprofiles lock_logout userswitcher",
    "online": "comic webbrowser org.kde.plasma_applet_dict",
}


def group(plugin_id, tray):
    if tray:
        return "hardware" if tray == "Hardware" else "services"
    if plugin_id.startswith(PREFIX + "systemmonitor"):
        return "sensors"
    key = plugin_id.removeprefix(PREFIX)
    return next((group for group, keys in GROUPS.items() if key in keys.split()), "other")


def inventory():
    reader = shutil.which("qtplugininfo6") or str(PLUGIN_ROOT.parent / "bin/qtplugininfo")
    plugins = {}
    for path in sorted((PLUGIN_ROOT / "plasma/applets").glob("*.so")):
        data = subprocess.check_output([reader, "--full-json", "-f", "compact", path], timeout=5)
        # Some libraries, e.g. systemmonitor, provide their metadata as KPackage.
        metadata = json.loads(data).get("MetaData", {})
        plugins[metadata.get("KPlugin", {}).get("Id", path.stem)] = metadata

    packages = {}
    for path in sorted(Path("/usr/share/plasma/plasmoids").glob("*/metadata.json")):
        metadata = json.loads(path.read_text())
        packages[metadata["KPlugin"].get("Id", path.parent.name)] = metadata

    # Only count additional packages. Their names and paths never enter the report.
    home = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share"))
    extras = {p.parent.name for p in (home / "plasma/plasmoids").glob("*/metadata.json")}
    extras.update(p.stem for p in (Path.home() / ".local/lib/qt6/plugins/plasma/applets").glob("*.so"))
    records = []
    for key in sorted(plugins.keys() | packages.keys()):
        if not key.startswith("org.kde."):
            extras.add(key)
            continue
        meta = {**plugins.get(key, {}), **packages.get(key, {})}
        info = meta.get("KPlugin", {})
        tray = meta.get("X-Plasma-NotificationAreaCategory")
        entry = {
            "id": key, "name": info.get("Name[ru]", info.get("Name", key)),
            "group": group(key, tray),
            "source": "+".join(source for source, mapping in (("Qt", plugins), ("KPackage", packages))
                              if key in mapping),
        }
        for field, value in (("tray", tray), ("containment", meta.get("X-Plasma-ContainmentType")),
                             ("parent", meta.get("X-Plasma-RootPath")), ("hidden", meta.get("NoDisplay"))):
            if value:
                entry[field] = value
        records.append(entry)
    return {
        "kde": len(records), "tray": sum("tray" in item for item in records),
        "extra": len(extras - {item["id"] for item in records}), "items": records,
    }


if __name__ == "__main__":
    print(json.dumps(inventory(), ensure_ascii=False, indent=2))
