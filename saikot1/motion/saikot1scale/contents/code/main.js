// SPDX-FileCopyrightText: 2018, 2021 Vlad Zahorodnii <vlad.zahorodnii@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later
// Adapted from KDE KWin's Scale effect. Saiko T1 reverses the live opening
// tracks on an early close and respects a zero desktop animation factor.
"use strict";

let duration, closeDuration, inScale, outScale;
function configure() {
    duration = animationTime(effect.readConfig("Duration", 210));
    closeDuration = animationTime(effect.readConfig("CloseDuration", 140));
    inScale = effect.readConfig("InScale", 0.96);
    outScale = effect.readConfig("OutScale", 0.98);
}

function isScaleWindow(w) {
    if (w.lockScreen || w.outline || w.appletPopup || w.popupWindow || w.tooltip) return false;
    switch (w.windowClass) {
    case "ksmserver ksmserver":
    case "ksmserver-logout-greeter ksmserver-logout-greeter":
    case "ksplashqml ksplashqml":
        return false;
    case "spectacle org.kde.spectacle":
        if (w.tag === "region-editor") return false;
        break;
    case "plasmashell plasmashell":
    case "plasmashell org.kde.plasmashell":
        // Only decorated settings windows, never panels or shell surfaces.
        return w.hasDecoration;
    }
    return w.hasDecoration || (w.managed && (w.normalWindow || w.dialog));
}

function finish(w) {
    if (!w || !w.saikot1Scale) return;
    delete w.saikot1Scale;
    w.setData(Effect.WindowForceBackgroundContrastRole, null);
    w.setData(Effect.WindowForceBlurRole, null);
}

function release(w) {
    if (!w.saikot1Scale) return;
    const ids = w.saikot1Scale.ids;
    finish(w);
    cancel(ids);
}

function scaleWindow(w, opening) {
    const role = opening ? Effect.WindowAddedGrabRole : Effect.WindowClosedGrabRole;
    if (effects.animationTimeFactor === 0 || effects.hasActiveFullScreenEffect ||
            !w.visible || (!opening && w.skipsCloseAnimation) ||
            !isScaleWindow(w) || effect.isGrabbed(w, role)) {
        release(w);
        return;
    }
    if (w.saikot1Scale) {
        // Keep the current opacity and size. A new close animation from
        // full opacity would briefly show a window that was barely visible.
        if (!opening && redirect(w.saikot1Scale.ids, Effect.Backward)) {
            w.saikot1Scale.role = role;
            return;
        }
        release(w);
    }
    w.setData(Effect.WindowForceBackgroundContrastRole, true);
    w.setData(Effect.WindowForceBlurRole, true);
    // The short KRunner row uses the panel shader. Scaling it suspends that
    // shader until the last frame and makes the glass flash on both edges.
    const runner = !w.hasDecoration && (w.windowClass === "krunner krunner" ||
        w.windowClass === "krunner org.kde.krunner");
    const opacity = {type: Effect.Opacity, from: opening ? 0 : 1, to: opening ? 1 : 0};
    const ids = animate({
        window: w,
        duration: opening ? duration : closeDuration,
        curve: opening ? QEasingCurve.OutCubic : QEasingCurve.InOutSine,
        keepAlive: true,
        animations: runner ? [opacity] : [
            {type: Effect.Scale, from: opening ? inScale : 1, to: opening ? 1 : outScale},
            opacity
        ]
    });
    w.saikot1Scale = {ids: ids, role: role};
}

// KSplash covers already mapped panels. Start on its close, alongside
// KWin's login fade. Each output gets its own short window for late panels.
const arrivals = new Map();
function arrive(w, elapsed) {
    if (!w.dock || !w.visible || w.deleted || w.saikot1Arrived ||
            (w.windowClass !== "plasmashell plasmashell" &&
             w.windowClass !== "plasmashell org.kde.plasmashell") ||
            effects.animationTimeFactor === 0 || effects.hasActiveFullScreenEffect ||
            elapsed < 0 || elapsed > 1100) return;
    const r = w.geometry;
    const s = w.screen && w.screen.geometry;
    if (!s || !r || r.width <= 0 || r.height <= 0) return;
    const side = r.height > r.width;
    const end = side ? r.x + r.width / 2 > s.x + s.width / 2
                     : r.y + r.height / 2 > s.y + s.height / 2;
    const distance = (end ? 1 : -1) * Math.min(80, (side ? r.width : r.height) + 4);
    // Move on the first frame of KSplash's fade.
    const delay = end ? Math.max(0, animationTime(32) - elapsed) : 0;
    w.saikot1Arrived = true;
    animate({
        window: w,
        duration: animationTime(410),
        curve: QEasingCurve.OutCubic,
        keepAlive: false,
        animations: [
            {type: Effect.Translation, delay: delay,
             from: {value1: side ? distance : 0, value2: side ? 0 : distance},
             to: {value1: 0, value2: 0}},
            {type: Effect.Opacity, delay: delay, from: 0, to: 1, duration: animationTime(280)}
        ]
    });
}

// The native locker exits immediately. Only animate the desktop behind it,
// after KWin reports the unlock. Sampling within each output avoids leaking a
// magnified desktop into a neighbouring screen. Never retain a lock surface.
let depthShader;
function revealDesktops(locked) {
    if (locked || effects.animationTimeFactor === 0 || effects.hasActiveFullScreenEffect ||
            typeof effect.addFragmentShader !== "function" || Effect.Shader === undefined) return;
    const ms = Number(effect.readConfig("UnlockDuration", 0));
    if (!(ms > 0 && ms <= 630)) return;
    for (const w of effects.stackingOrder) {
        if (!w.desktopWindow || !w.visible || w.deleted || w.lockScreen ||
                (w.windowClass !== "plasmashell plasmashell" &&
                 w.windowClass !== "plasmashell org.kde.plasmashell")) continue;
        if (depthShader === undefined)
            depthShader = effect.addFragmentShader(Effect.MapTexture, "unlock.frag");
        if (!depthShader) return;
        animate({
            window: w, type: Effect.Shader, fragmentShader: depthShader,
            duration: animationTime(ms), curve: QEasingCurve.InOutSine,
            from: 0, to: 1, keepAlive: false
        });
    }
}

// KSplash only knows when to leave, not how long startup will take.
// Keep a reserve of motion for the actual desktop reveal on each output.
let loginShader;
function zoomWindow(w, from, to, duration, curve, hold = false) {
    // KWin resolves uniform names on individual tracks, inside animations.
    const track = {window: w, duration, curve, keepAlive: false, animations: [
        {type: Effect.ShaderUniform, fragmentShader: loginShader, uniform: "zoom", from, to}
    ]};
    return hold ? set(track) : animate(track);
}
function beginLogin(w) {
    const ms = Number(effect.readConfig("LoginDuration", 0));
    if (!(ms > 0 && ms <= 1140) || effects.animationTimeFactor === 0 ||
            effects.hasActiveFullScreenEffect || !w.screen ||
            typeof effect.addFragmentShader !== "function" || Effect.ShaderUniform === undefined) return;
    if (loginShader === undefined)
        loginShader = effect.addFragmentShader(Effect.MapTexture, "login.frag");
    if (!loginShader) return;
    const drift = Math.max(1, Math.round(ms * 6));
    w.saikot1Login = {start: Date.now(), drift, duration: animationTime(ms),
        ids: zoomWindow(w, 1.21, 1.11, drift, QEasingCurve.OutQuad, true)};
}
function finishLogin(w) {
    const state = w.saikot1Login;
    if (!state) return;
    delete w.saikot1Login;
    cancel(state.ids);
    const t = Math.max(0, Math.min(1, (Date.now() - state.start) / state.drift));
    const start = 1.11 + .10 * (1 - t) * (1 - t);
    // Both layers must match while KWin crossfades the last splash frame.
    zoomWindow(w, start, 1, state.duration, QEasingCurve.InOutSine);
    for (const desk of effects.stackingOrder) {
        if (desk.screen === w.screen && desk.desktopWindow && desk.visible && !desk.deleted &&
                !desk.lockScreen && (desk.windowClass === "plasmashell plasmashell" ||
                desk.windowClass === "plasmashell org.kde.plasmashell"))
            zoomWindow(desk, start, 1, state.duration, QEasingCurve.InOutSine);
    }
}

configure();
if (effects.screenLockingChanged) effects.screenLockingChanged.connect(revealDesktops);
effect.configChanged.connect(configure);
effect.animationEnded.connect(finish);
effects.windowAdded.connect(w => {
    if (w.windowClass === "ksplashqml ksplashqml" && w.splash) beginLogin(w);
    if (w.dock && arrivals.has(w.screen)) arrive(w, Date.now() - arrivals.get(w.screen));
    else scaleWindow(w, true);
});
effects.windowClosed.connect(w => {
    if (w.windowClass === "ksplashqml ksplashqml" && w.splash && w.screen &&
            effects.animationTimeFactor !== 0 && !effects.hasActiveFullScreenEffect) {
        arrivals.set(w.screen, Date.now());
        finishLogin(w);
        for (const panel of effects.stackingOrder) {
            if (panel.screen === w.screen) arrive(panel, 0);
        }
    } else scaleWindow(w, false);
});
effects.windowDataChanged.connect((w, role) => {
    if (w.saikot1Scale && w.saikot1Scale.role === role && effect.isGrabbed(w, role)) release(w);
});
