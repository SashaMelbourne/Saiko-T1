// Exercise the real KWin target calculation with a stub for its signal API.
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const { motion } = require("../tokens.json");
const signal = {connect() {}};
const api = {
    effect: {configChanged: signal, animationEnded: signal, readConfig: (_, v) => v},
    effects: {stackingOrder: [], windowAdded: signal}, animationTime: t => t,
};
vm.runInNewContext(fs.readFileSync(__dirname + "/saikot1minimize/contents/code/main.js", "utf8"), api);
const rect = (x, y, width, height) => ({x, y, width, height});
const screen = {geometry: rect(0, 0, 830, 530)};
const frame = rect(165, 105, 500, 320);
const panel = (geometry) => ({dock: true, geometry, screen});
const bottom = panel(rect(60, 454, 710, 68));
const top = panel(rect(60, 8, 710, 68));
const left = panel(rect(8, 0, 68, 530));
const right = panel(rect(754, 0, 68, 530));
const panels = [top, right, bottom, left];
const icon = rect(680, 465, 46, 46);
for (const [pos, axis, sign, edge] of [
    [icon, "y", 1, 454], [rect(70, 18, 46, 46), "y", -1, 76],
    [rect(18, 215, 46, 46), "x", -1, 76], [rect(765, 215, 46, 46), "x", 1, 754],
]) {
    const target = api.dockTarget(frame, pos, panels);
    const extent = axis === "y" ? frame.height : frame.width;
    const center = frame[axis] + extent / 2;
    for (let step = 0; step <= 100; ++step) {
        const t = step / 100;
        const side = center + t * (target[axis] - center)
            + sign * extent * (1 - t * (1 - motion.dockScale)) / 2;
        const clearance = sign * (edge - side);
        assert.ok(clearance >= motion.dockGap - 1e-6);
        if (step === 100) assert.ok(Math.abs(clearance - motion.dockGap) < 1e-6);
    }
}
assert.equal(api.dockTarget(frame, icon, panels).x, 703);
assert.equal(api.dockTarget(frame, rect(0, 0, 0, 0), panels), null);
assert.equal(api.dockTarget(rect(0, 400, 55, 120), icon, panels), null);
assert.equal(api.dockTarget(frame, icon, []).y, icon.y - motion.dockGap - frame.height * motion.dockScale / 2);

// Keep both ends of a full-length dock in bounds on an offset output.
const second = {geometry: rect(-1536, 250, 1536, 864)};
const full = rect(-1450, 310, 1340, 710);
for (const [bar, axis, low, high] of [
    [rect(-1536, 1046, 1536, 68), "x", -1536, 0],
    [rect(-1536, 250, 68, 864), "y", 250, 1114],
]) {
    const docks = [{dock: true, geometry: bar, screen: second}];
    const half = motion.dockScale * (axis === "x" ? full.width : full.height) / 2;
    for (const [at, expected] of [[low, low + half], [high - 46, high - half]]) {
        const task = rect(bar.x + 8, bar.y + 8, 46, 46);
        task[axis] = at;
        const target = api.dockTarget(full, task, docks);
        assert.ok(Math.abs(target[axis] - expected) < 1e-6);
    }
}

// Rapid reversals must reuse the running timeline and preserve blur until it ends.
const runs = [], directions = [], blur = [], freezes = [], cancelled = [];
Object.assign(api, {
    Effect: {Scale: 1, Opacity: 2, Translation: 3, Forward: 4, Backward: 5, WindowForceBlurRole: 6},
    QEasingCurve: {InOutSine: 1, OutQuad: 2, OutCubic: 3, InQuad: 4, InCubic: 5},
    animate(settings) { runs.push(settings); return [runs.length]; },
    freezeInTime(ids, t) { freezes.push([ids[0], t]); return true; },
    redirect(ids, direction) { directions.push([ids[0], direction]); return true; },
    cancel(ids) { cancelled.push(ids[0]); return true; },
});
api.effects.stackingOrder = panels;
const w = {geometry: frame, iconGeometry: icon, minimized: false,
           setData(role, value) { assert.equal(role, api.Effect.WindowForceBlurRole); blur.push(value); }};

async function checkTravel() {
    // At factor 0 KWin still rounds animationTime up to 1 ms.
    api.effects.animationTimeFactor = 0;
    api.animationTime = () => 1;
    api.configure();
    api.travel(w);
    assert.deepEqual(runs, []);
    assert.deepEqual(blur, []);
    api.effects.animationTimeFactor = 1;
    api.animationTime = t => t;
    api.configure();

    const {Forward, Backward} = api.Effect;
    const {InOutSine, InQuad, OutQuad, InCubic, OutCubic} = api.QEasingCurve;
    api.travel(w);
    assert.equal(runs[0].curve, OutQuad);
    assert.equal(runs[0].duration, motion.restoreDuration);
    assert.equal(runs[0].animations.length, 2);
    assert.equal(runs[1].type, api.Effect.Opacity);
    assert.equal(runs[1].curve, InQuad);
    assert.equal(runs[1].duration, motion.restoreDuration);
    assert.deepEqual([runs[1].from, runs[1].to], [1, 0]);
    assert.deepEqual(freezes, [[2, motion.restoreDuration], [2, -1]]);
    w.minimized = true;
    api.travel(w);
    w.minimized = false;
    api.travel(w);
    assert.deepEqual(directions, [[2, Backward], [1, Backward], [2, Forward], [1, Forward], [2, Backward]]);
    assert.equal(runs.length, 2);
    api.finish(w);
    api.finish(w);
    assert.deepEqual(blur, [true, null]);
    assert.equal(w.saikot1Travel, undefined);
    // Never cancel tracks in KWin's animationEnded iterator.
    assert.deepEqual(cancelled, []);
    await Promise.resolve();
    assert.deepEqual(cancelled, [1]);

    // The following trip starts from fresh coordinates, without a stale
    // transform or a previous restore curve playing in reverse.
    w.minimized = true;
    api.travel(w);
    assert.equal(runs[2].duration, motion.minimizeDuration);
    assert.equal(runs[2].curve, InOutSine);
    assert.equal(runs[3].curve, InOutSine);
    assert.deepEqual([runs[3].from, runs[3].to], [0, 1]);
    w.minimized = false;
    api.travel(w);
    api.finish(w);
    await Promise.resolve();
    assert.deepEqual(cancelled, [1, 4]);

    w.iconGeometry = null;
    api.travel(w);
    assert.equal(runs[4].curve, OutCubic);
    assert.equal(runs[4].animations.length, 1);
    assert.equal(runs[5].curve, InCubic);
    api.effects.animationTimeFactor = 0;
    w.minimized = true;
    api.travel(w);
    assert.equal(w.saikot1Travel, undefined);
    assert.deepEqual(cancelled, [1, 4, 5, 6]);
    assert.deepEqual(blur, [true, null, true, null, true, null]);
    assert.equal(runs.length, 6);
}

checkTravel().catch(error => { console.error(error); process.exitCode = 1; });
