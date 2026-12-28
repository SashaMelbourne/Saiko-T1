// Offline KWin JS fixture. Run the exact effect with mock grab/animation APIs.
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const { motion } = require("../tokens.json");
const signal = () => ({ connect(fn) { this.emit = fn; } });
const runs = [], redirects = [], cancelled = [];
const api = {
    effects: {windowAdded: signal(), windowClosed: signal(), windowDataChanged: signal(), screenLockingChanged: signal(),
              animationTimeFactor: 1, hasActiveFullScreenEffect: false},
    effect: {configChanged: signal(), animationEnded: signal(), readConfig: (_, v) => v,
             isGrabbed: (w, role) => w.grabbed === role},
    Effect: {WindowAddedGrabRole: 1, WindowClosedGrabRole: 2, WindowForceBackgroundContrastRole: 3,
             WindowForceBlurRole: 4, Scale: 5, Opacity: 6, Backward: 7, Translation: 8,
             Shader: 11, MapTexture: 1},
    QEasingCurve: {OutCubic: 1, InOutSine: 2},
    animationTime(t) { return Math.max(1, t * api.effects.animationTimeFactor); },
    animate(settings) { runs.push(settings); return [runs.length]; },
    redirect(ids, direction) { redirects.push([ids[0], direction]); return true; },
    cancel(ids) { cancelled.push(ids[0]); return true; },
};
vm.runInNewContext(fs.readFileSync(__dirname + "/saikot1scale/contents/code/main.js", "utf8"), api);
const {effects, effect, Effect} = api;
const added = w => effects.windowAdded.emit(w);
const closed = w => effects.windowClosed.emit(w);
const ended = w => effect.animationEnded.emit(w);
const window = (args = {}) => ({
    windowClass: "dolphin org.kde.dolphin", managed: true, normalWindow: true, visible: true,
    data: new Map(), setData(key, value) { this.data.set(key, value); }, ...args
});

function testArrival() {
    runs.length = 0;
    let now = 1000;
    api.Date = {now: () => now};
    const first = {geometry: {x: 0, y: 1080, width: 1920, height: 1080}};
    const other = {geometry: {x: 0, y: 0, width: 1920, height: 1080}};
    const splash = screen => window({windowClass: "ksplashqml ksplashqml", splash: true, screen});
    const panel = args => window({windowClass: "plasmashell org.kde.plasmashell",
        screen: first, dock: true, normalWindow: false,
        geometry: {x: 1280, y: 1080, width: 320, height: 54}, ...args});
    const top = panel();
    const dock = panel({geometry: {x: 700, y: 2096, width: 520, height: 64}});
    const right = panel({screen: other, geometry: {x: 1870, y: 200, width: 50, height: 600}});
    effects.stackingOrder = [top, dock, right, panel({visible: false}), panel({windowClass: "third party"})];
    effects.stackingOrder.forEach(added);
    assert.equal(runs.length, 0);
    closed(splash(first));
    assert.deepEqual(runs.map(r => r.window), [top, dock]);
    assert.ok(runs[0].animations[0].from.value2 < 0);
    assert.ok(runs[1].animations[0].from.value2 > 0);
    assert.equal(runs[0].animations[0].delay, 0);
    assert.equal(runs[1].animations[0].delay, 32);
    assert.ok(runs[0].animations[0].delay < runs[1].animations[0].delay);
    closed(splash(first));
    assert.equal(runs.length, 2);
    closed(splash(other));
    assert.ok(runs[2].animations[0].from.value1 > 0);
    now += 450;
    added(panel());
    assert.equal(runs[3].animations[0].delay, 0);
    effects.animationTimeFactor = 0;
    added(panel());
    effects.animationTimeFactor = 1;
    now += 1500;
    added(panel());
    assert.equal(runs.length, 4);
    for (const run of runs) {
        assert.equal(run.animations[0].type, Effect.Translation);
        assert.equal(run.animations[1].type, Effect.Opacity);
        assert.equal(run.animations[1].from, 0);
        assert.equal(run.animations[1].to, 1);
        assert.equal(run.keepAlive, false);
    }
}

for (const flags of [
    {visible: false}, {outline: true}, {lockScreen: true, hasDecoration: true},
    {popupWindow: true}, {appletPopup: true}, {tooltip: true}, {managed: false},
    {windowClass: "plasmashell org.kde.plasmashell"}, {windowClass: "ksplashqml ksplashqml"},
    {windowClass: "ksmserver ksmserver"}, {windowClass: "spectacle org.kde.spectacle", tag: "region-editor"}
]) {
    const w = window(flags);
    added(w);
    closed(w);
    assert.equal(w.data.size, 0);
}
added(window({grabbed: Effect.WindowAddedGrabRole}));
closed(window({grabbed: Effect.WindowClosedGrabRole}));
closed(window({skipsCloseAnimation: true}));
effects.animationTimeFactor = 0;
effect.configChanged.emit();
added(window());
closed(window());
effects.animationTimeFactor = 1;
effect.configChanged.emit();
effects.hasActiveFullScreenEffect = true;
added(window());
closed(window());
effects.hasActiveFullScreenEffect = false;
assert.equal(runs.length, 0);

for (const flags of [{}, {normalWindow: false, dialog: true},
                     {windowClass: "plasmashell plasmashell", hasDecoration: true}, {fullScreen: true}]) {
    const w = window(flags);
    added(w);
    const open = runs.at(-1);
    assert.equal(open.duration, motion.windowDuration);
    assert.equal(open.curve, api.QEasingCurve.OutCubic);
    assert.equal(open.animations[0].from, motion.openScale);
    assert.equal(open.animations[1].from, 0);
    assert.equal(w.data.get(Effect.WindowForceBlurRole), true);
    ended(w);
    closed(w);
    const close = runs.at(-1);
    assert.equal(close.duration, motion.windowClose);
    assert.equal(close.curve, api.QEasingCurve.InOutSine);
    assert.equal(close.animations[0].to, motion.closeScale);
    assert.equal(close.animations[1].to, 0);
    ended(w);
    assert.equal(w.data.get(Effect.WindowForceBlurRole), null);
    assert.equal(w.data.get(Effect.WindowForceBackgroundContrastRole), null);
    assert.equal(w.saikot1Scale, undefined);
}

for (const windowClass of ["krunner krunner", "krunner org.kde.krunner"]) {
    const search = window({windowClass, hasDecoration: false});
    for (const show of [true, false]) {
        (show ? added : closed)(search);
        const tracks = runs.at(-1).animations;
        assert.equal(tracks.length, 1);
        assert.equal(tracks[0].type, Effect.Opacity);
        assert.equal(tracks[0].to, show ? 1 : 0);
        assert.equal(search.data.get(Effect.WindowForceBlurRole), true);
        ended(search);
        assert.equal(search.data.get(Effect.WindowForceBlurRole), null);
    }
}

assert.deepEqual(redirects, []);
const early = window();
added(early);
const count = runs.length;
closed(early);
assert.equal(runs.length, count);
assert.deepEqual(redirects, [[count, Effect.Backward]]);
assert.equal(early.saikot1Scale.role, Effect.WindowClosedGrabRole);
assert.equal(early.data.get(Effect.WindowForceBlurRole), true);
early.grabbed = Effect.WindowClosedGrabRole;
effects.windowDataChanged.emit(early, early.grabbed);
assert.deepEqual(cancelled, [count]);
assert.equal(early.data.get(Effect.WindowForceBlurRole), null);
for (const flags of [{skipsCloseAnimation: true}, {visible: false}, {grabbed: Effect.WindowClosedGrabRole}]) {
    const w = window();
    added(w);
    Object.assign(w, flags);
    const old = runs.length;
    closed(w);
    assert.equal(runs.length, old);
    assert.equal(cancelled.at(-1), old);
    assert.equal(w.saikot1Scale, undefined);
}

testArrival();

// Unlock affects only Plasma desktop backgrounds. Do not retain a closing
// lock window, other apps, or the user's panels in the animation.
{
    const desk = extra => window({desktopWindow:true, windowClass:"plasmashell plasmashell", ...extra});
    const a=desk(), b=desk({windowClass:"plasmashell org.kde.plasmashell"});
    let ms=420, created=0;
    effect.readConfig = name => name === "UnlockDuration" ? ms : 0;
    effect.addFragmentShader = (kind,file) => {
        assert.equal(kind,Effect.MapTexture);
        assert.equal(file,"unlock.frag");
        return ++created;
    };
    effects.stackingOrder=[a,b,desk({lockScreen:true}),desk({visible:false}),desk({deleted:true}),
        window({dock:true}),window(),desk({windowClass:"other"})];
    effects.animationTimeFactor=1;
    effects.hasActiveFullScreenEffect=false;
    runs.length=0;
    effects.screenLockingChanged.emit(true);
    effects.animationTimeFactor=0;
    effects.screenLockingChanged.emit(false);
    effects.animationTimeFactor=1;
    ms=0;
    effects.screenLockingChanged.emit(false);
    ms=420;
    effects.hasActiveFullScreenEffect=true;
    effects.screenLockingChanged.emit(false);
    assert.equal(runs.length,0);
    effects.hasActiveFullScreenEffect=false;
    effects.screenLockingChanged.emit(false);
    assert.equal(created,1);
    assert.deepEqual(runs.map(r=>r.window),[a,b]);
    for (const r of runs) {
        assert.equal(r.duration,420);
        assert.equal(r.keepAlive,false);
        assert.equal(r.type,Effect.Shader);
    }
}

// Fast, ordinary and slow starts all keep some movement in reserve.
{
    const output = {};
    const desk = screen => window({screen, desktopWindow:true, windowClass:"plasmashell plasmashell"});
    const background = desk(output);
    const still = [], live = [];
    api.set = options => { still.push(options); return [98]; };
    api.animate = options => live.push(options);
    api.Effect.ShaderUniform = 12;
    api.QEasingCurve.OutQuad = 3;
    effect.addFragmentShader = (_, file) => {assert.equal(file,"login.frag"); return 8;};
    effect.readConfig = name => name === "LoginDuration" ? 760 : 0;
    effects.stackingOrder=[background, desk({}), window({screen:output}), desk(null)];
    for (const wait of [0, 900, 2600, 7600]) {
        let now=100;
        api.Date = {now:()=>now};
        const splash = window({windowClass:"ksplashqml ksplashqml",splash:true,screen:output});
        added(splash);
        assert.equal(still.at(-1).animations[0].from,1.21);
        now+=wait;
        live.length=0;
        closed(splash);
        assert.deepEqual(live.map(a=>a.window),[splash,background]);
        const initial = live[0].animations[0].from;
        assert.ok(initial>=1.11 && initial<=1.21001);
        assert.equal(initial,live[1].animations[0].from);
        assert.equal(live[1].animations[0].to,1);
        assert.equal(live[1].duration,760);
        assert.equal(live[0].keepAlive,false);
    }
}
