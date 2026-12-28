"""Reversible colours for Plasma's stock Fifteen Puzzle, applied through its settings."""
import json
from pathlib import Path
import re
import subprocess


_PLUGIN = "org.kde.plasma.fifteenpuzzle"
_FILE = "plasma-org.kde.plasma.desktop-appletsrc"
_KEY = "widgetPalette"


# The JS checks and writes in a single Plasma evaluation. It never sets boardSize
# (which restarts the game) or requests an image path. Only colour pairs are
# returned to the caller. The widget id survives moves between containments.
_SCRIPT = r"""
(function(request) {
    const keys = ["boardColor", "numberColor"];
    const defaults = ["#333333", "#ffffff"];
    const result = request.target ? request.previous : {};
    function rgb(value) {
        const s = String(value).trim().toLowerCase();
        if (/^\d+,\d+,\d+(,255)?$/.test(s) && s.split(",").every(v => Number(v) <= 255)) {
            return "#" + s.split(",").slice(0, 3).map(v =>
                ("0" + Number(v).toString(16)).slice(-2)).join("");
        }
        return s;
    }
    for (const host of desktops().concat(panels())) {
        for (const w of host.widgets()) {
            if (w.type !== request.plugin) continue;
            const id = String(w.id);
            w.currentConfigGroup = ["Appearance"];
            const old = request.previous[id];
            const current = keys.map(k => w.configKeys.indexOf(k) < 0 ? null : String(w.readConfig(k, "")));
            if (request.target) {
                if (/^(true|1|yes|on)$/i.test(String(w.readConfig("useImage", false)))) continue;
                // A custom choice in either field protects the entire pair.
                const expected = old ? old.last : defaults;
                if (!current.every((v, i) => v === null ? !old : rgb(v) === expected[i])) continue;
                if (current.every((v, i) => rgb(v) === request.target[i])) continue;
                for (let i = 0; i < keys.length; ++i) {
                    if (rgb(current[i]) !== request.target[i]) w.writeConfig(keys[i], request.target[i]);
                }
                result[id] = {before: old ? old.before : current, last: request.target};
                w.reloadConfig();
            } else if (old) {
                let changed = false;
                for (let i = 0; i < keys.length; ++i) {
                    if (rgb(current[i]) !== old.last[i]) continue;
                    if (old.before[i] === null) {
                        // writeConfig(key, null) creates an empty, invalid colour.
                        // Queue the normal widget notification first. Deleting
                        // via ConfigFile alone leaves the live tile unchanged.
                        w.writeConfig(keys[i], defaults[i]);
                        let group = new ConfigFile(request.file, "Containments");
                        for (const part of [String(host.id), "Applets", id, "Configuration", "Appearance"]) {
                            group = new ConfigFile(group, part);
                        }
                        group.deleteEntry(keys[i]);
                    } else {
                        w.writeConfig(keys[i], old.before[i]);
                    }
                    changed = true;
                }
                if (changed) w.reloadConfig();
            }
        }
    }
    print(JSON.stringify(result));
})(%s);
"""


def sync(state: dict, tokens: dict | None, plasma: callable, config: Path) -> bool:
    """Run on a profile or applet-list change. False means Plasma was not ready."""
    previous = state.get(_KEY, {})
    if not previous:
        if tokens is None:
            return True
        # A newly dropped widget triggers the existing applet-file watcher.
        # Avoid waking Plasma on unrelated changes when there is no puzzle.
        try:
            with (config / _FILE).open("rb") as stream:
                marker = re.compile(rb"^\s*plugin\s*=\s*" + re.escape(_PLUGIN.encode()) + rb"\s*$")
                if not any(marker.match(line) for line in stream):
                    return True
        except FileNotFoundError:
            return True
    target = [tokens["color"][role].lower() for role in ("selection", "text")] if tokens else None
    request = dict(previous=previous, target=target, file=_FILE, plugin=_PLUGIN)
    try:
        managed = json.loads(plasma(_SCRIPT % json.dumps(request)))
    except (OSError, ValueError, subprocess.CalledProcessError):
        return False
    if not isinstance(managed, dict):
        return False
    if managed:
        state[_KEY] = managed
    else:
        state.pop(_KEY, None)
    return True
