// Anchored applet reveals and plain client popup fades share the blur lifetime.
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const { motion } = require("../tokens.json");
const signal = () => ({ connect(fn) { this.emit = fn; } });
const runs = [], grabs = [], redirects = [];
const api = {
    effect: {
        configChanged: signal(), animationEnded: signal(), readConfig: (_, v) => v,
        grab(w, role, force) { grabs.push([role, force]); return true; },
    },
    effects: {windowAdded: signal(), windowClosed: signal(), stackingOrder: []},
    animationTime: t => t,
    Effect: {Top: 1, Bottom: 2, WindowAddedGrabRole: 3, WindowClosedGrabRole: 4,
             Scale: 5, Opacity: 6, WindowForceBlurRole: 7, Backward: 8, Left: 9, Right: 10},
    QEasingCurve: {OutCubic: 1, InOutSine: 2, Linear: 3},
    animate(settings) { runs.push(settings); return runs.length; },
    redirect(ids, direction) { redirects.push([ids, direction]); return true; },
};
vm.runInNewContext(fs.readFileSync(__dirname + "/saikot1launcher/contents/code/main.js", "utf8"), api);
const popup = caption => ({
    caption, appletPopup: true, visible: true, windowClass: "plasmashell org.kde.plasmashell",
    setData(role, value) { assert.equal(role, api.Effect.WindowForceBlurRole); this.blur = value; }
});
const tray = "Системный лоток · Saiko T1";
for (const w of [popup("Системный лоток"), popup(""),
                 {...popup(tray), windowClass: "dolphin org.kde.dolphin"},
                 {...popup("Cachy · Приложения"), windowClass: "dolphin org.kde.dolphin"},
                 {...popup(tray), appletPopup: false}, {...popup(tray), visible: false}]) {
    api.effects.windowAdded.emit(w);
    api.effects.windowClosed.emit(w);
}
assert.equal(grabs.length, 0);
for (const [title, anchor] of [["Cachy · Applications", api.Effect.Bottom], ["Cachy · Приложения", api.Effect.Bottom],
                              [tray, api.Effect.Top], ["System Tray · Saiko T1", api.Effect.Top]]) {
    const w = popup(title);
    for (const opening of [true, false]) {
        (opening ? api.effects.windowAdded : api.effects.windowClosed).emit(w);
        assert.deepEqual(grabs.at(-1), [opening ? api.Effect.WindowAddedGrabRole : api.Effect.WindowClosedGrabRole, true]);
        const run = runs.at(-1);
        assert.equal(run.window, w);
        assert.equal(run.duration, opening ? motion.launcherOpen : motion.launcherClose);
        const [scale, opacity] = run.animations;
        assert.equal(scale.sourceAnchor, anchor);
        assert.equal(scale.targetAnchor, anchor);
        assert.equal(scale.from, opening ? motion.launcherScale : 1);
        assert.equal(scale.to, opening ? 1 : motion.launcherScale);
        assert.equal(opacity.to, opening ? 1 : 0);
        assert.equal(w.blur, true);
        api.effect.animationEnded.emit(w);
        assert.equal(w.blur, null);
    }
}
// The upper output has a negative origin, several floating islands, a
// short dock and side panels. Closing retains the original anchor even
// when the parent panel has already hidden itself.
const panel = (x, y, width, height, screen = 1) =>
    ({dock: true, visible: true, screen, geometry: {x, y, width, height}});
for (const [title, x, y, edge] of [
    ["Погода", 340, -1026, "Top"], ["Calendar", 8, -1026, "Top"],
    ["Плеер", 100, -1026, "Top"], ["Загрузки", 350, -460, "Bottom"],
    ["Weather", 54, -710, "Left"], ["Kalender", 956, -710, "Right"],
]) {
    api.effects.stackingOrder = [
        panel(8, -1072, 300, 36), panel(460, -1072, 140, 36),
        panel(400, -50, 240, 40), panel(8, -690, 36, 240),
        panel(1366, -690, 36, 240), panel(x, y-39, 160, 38, 2),
        {...panel(x, y-40, 100, 40), visible: false},
    ];
    const w = {...popup(title + " · Saiko T1"), screen: 1, geometry: {x, y, width: 400, height: 400}};
    for (const opening of [true, false]) {
        (opening ? api.effects.windowAdded : api.effects.windowClosed).emit(w);
        const run = runs.at(-1);
        assert.equal(run.window, w);
        assert.equal(run.duration, opening ? motion.launcherOpen : motion.launcherClose);
        assert.equal(run.animations[0].sourceAnchor, api.Effect[edge]);
        assert.equal(run.animations[0].targetAnchor, api.Effect[edge]);
        assert.equal(run.animations.length, 2);
        assert.equal(run.animations[1].type, api.Effect.Opacity);
        api.effect.animationEnded.emit(w);
        api.effects.stackingOrder = [];
    }
}
const client = {...popup(""), appletPopup: false, windowClass: "dolphin org.kde.dolphin"};
for (const kind of ["popupWindow", "comboBox", "popupMenu", "dropdownMenu", "tooltip"]) {
    const w = {...client, [kind]: true};
    for (const opening of [true, false]) {
        (opening ? api.effects.windowAdded : api.effects.windowClosed).emit(w);
        const run = runs.at(-1);
        assert.equal(run.window, w);
        assert.equal(run.type, api.Effect.Opacity);
        assert.equal(run.duration, opening ? 150 : motion.popupClose);
        assert.equal(run.curve, opening ? api.QEasingCurve.Linear : api.QEasingCurve.InOutSine);
        assert.equal(run.to, opening ? 1 : 0);
        assert.equal(run.keepAlive, true);
        assert.equal(w.blur, true);
        api.effect.animationEnded.emit(w);
        assert.equal(w.blur, null);
    }
}
for (const key of ["lockScreen", "dock", "notification", "criticalNotification",
                   "onScreenDisplay", "outline", "splash", "skipsCloseAnimation"]) {
    const before = runs.length;
    api.effects.windowClosed.emit({...client, popupWindow: true, [key]: true});
    assert.equal(runs.length, before);
}
const quick = popup("Погода · Saiko T1");
api.effects.windowAdded.emit(quick);
const active = runs.length;
api.effects.windowClosed.emit(quick);
assert.deepEqual(redirects, [[active, api.Effect.Backward]]);
assert.equal(runs.length, active);

// Keep the exclusive grab at factor zero: otherwise KWin's default Fade
// inserts a one-frame delay even when the user has turned animations off.
const cancelled = [];
api.cancel = id => cancelled.push(id);
const interrupted = popup(tray);
api.effects.windowAdded.emit(interrupted);
const outstanding = runs.length;
api.effects.animationTimeFactor = 0;
api.animationTime = () => 1;
api.effect.configChanged.emit();
api.effects.windowClosed.emit(interrupted);
assert.deepEqual(cancelled, [outstanding]);
assert.equal(interrupted.saikot1Reveal, undefined);
assert.equal(interrupted.blur, null);
for (const title of [tray, "Cachy · Приложения"]) {
    const w = popup(title);
    const count = grabs.length;
    api.effects.windowAdded.emit(w);
    api.effects.windowClosed.emit(w);
    assert.equal(grabs.length, count + 2);
    assert.equal(runs.length, outstanding);
    assert.equal(w.blur, undefined);
}
