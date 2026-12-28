// SPDX-License-Identifier: GPL-2.0-or-later
// Uses the KWin scripted effect API and the minimize signal used by KDE Squash.
"use strict";

let minimizeTime, restoreTime, dockGap, dockScale;
function configure() {
    minimizeTime = animationTime(effect.readConfig("MinimizeDuration", 185));
    restoreTime = animationTime(effect.readConfig("RestoreDuration", 210));
    dockGap = effect.readConfig("DockGap", 10);
    dockScale = effect.readConfig("DockScale", 0.12);
}

// Target the free side of the panel, not the center of the task icon. The
// frame edges then interpolate between two clear positions on the same curve.
function dockTarget(frame, icon, panels) {
    if (!icon || icon.width <= 0 || icon.height <= 0) return null;
    const x = icon.x + icon.width / 2;
    const y = icon.y + icon.height / 2;
    let panel = null;
    for (const w of panels) {
        if (!w.dock) continue;
        const r = w.geometry;
        if (x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height) {
            panel = w;
            break;
        }
    }
    // A hidden task manager may report only the last known icon rectangle.
    const bar = panel ? panel.geometry : icon;
    const screen = panel && panel.screen && panel.screen.geometry;
    const ref = screen || frame;
    const vertical = panel && bar.width < bar.height;
    const start = vertical ? bar.x : bar.y;
    const end = start + (vertical ? bar.width : bar.height);
    const middle = vertical ? ref.x + ref.width / 2 : ref.y + ref.height / 2;
    const atEnd = (start + end) / 2 >= middle;
    const origin = vertical ? frame.x : frame.y;
    const extent = vertical ? frame.width : frame.height;
    // A window beside a short dock can extend past its edge. Moving it
    // diagonally toward the icon would cut across the corner, so fade in place.
    if (atEnd ? origin + extent > start : origin < end) return null;
    const clearance = dockGap + extent * dockScale / 2;
    const target = atEnd ? start - clearance : end + clearance;
    // At the ends of a full-length dock the thumbnail may be wider than its
    // task icon. Keep the whole frame on that output, including side panels.
    let along = vertical ? y : x;
    if (screen) {
        const first = vertical ? screen.y : screen.x;
        const length = vertical ? screen.height : screen.width;
        const size = vertical ? frame.height : frame.width;
        const half = Math.min(length, size * dockScale) / 2;
        along = Math.max(first + half, Math.min(first + length - half, along));
    }
    return vertical ? {x: target, y: along} : {x: along, y: target};
}

function finish(w) {
    if (!w || !w.saikot1Travel) return;
    const persistent = w.saikot1Travel.persistent;
    delete w.saikot1Travel;
    w.setData(Effect.WindowForceBlurRole, null);
    // KWin iterates the tracks while emitting animationEnded. Release the
    // other end after that iteration, using only the completed run's IDs.
    if (persistent) Promise.resolve().then(() => cancel(persistent));
}

function travel(w) {
    const down = w.minimized;
    const duration = down ? minimizeTime : restoreTime;
    // animationTime() still returns 1 ms when desktop animations are off.
    const enabled = effects.animationTimeFactor !== 0 && duration > 0 && !effects.hasActiveFullScreenEffect;
    const previous = w.saikot1Travel;
    if (previous) {
        // Reverse the running timeline instead of jumping to either endpoint.
        const forward = down === previous.down;
        if (enabled && redirect(previous.ids, forward ? Effect.Forward : Effect.Backward)
            && redirect(previous.fade, forward ? Effect.Backward : Effect.Forward)) {
            previous.persistent = forward ? previous.ids : previous.fade;
            return;
        }
        previous.persistent = null;
        finish(w);
        cancel(previous.ids);
        cancel(previous.fade);
    }
    if (!enabled || w.lockScreen || w.outline) return;

    const frame = w.geometry;
    const target = dockTarget(frame, w.iconGeometry, effects.stackingOrder);
    // Keep the aspect ratio. When the task manager supplies no location, use
    // a short, centered fade instead of shrinking to a point on the desktop.
    const scale = target ? dockScale : 0.96;
    function track(type, large, small) {
        return {type: type, from: down ? large : small, to: down ? small : large};
    }
    const tracks = [track(Effect.Scale, 1, scale)];
    if (target) {
        tracks.push(track(Effect.Translation, {value1: 0, value2: 0}, {
            value1: target.x - frame.x - frame.width / 2,
            value2: target.y - frame.y - frame.height / 2
        }));
    }
    w.setData(Effect.WindowForceBlurRole, true);
    // A long flight out of the dock needs a gentler first frame than the
    // centered four-percent scale.
    const restoreCurve = target ? QEasingCurve.OutQuad : QEasingCurve.OutCubic;
    const ids = animate({
        window: w,
        duration: duration,
        curve: down ? QEasingCurve.InOutSine : restoreCurve,
        keepAlive: false,
        animations: tracks
    });
    // After redirect(), KWin ends a track at its source but holds its target
    // indefinitely. Run opacity from the opposite end with the mirrored curve
    // so one track always signals completion, even after a double reversal.
    const fade = animate({
        window: w,
        type: Effect.Opacity,
        duration: duration,
        from: down ? 0 : 1,
        to: down ? 1 : 0,
        curve: down ? QEasingCurve.InOutSine : (target ? QEasingCurve.InQuad : QEasingCurve.InCubic),
        keepAlive: false
    });
    freezeInTime(fade, duration);
    redirect(fade, Effect.Backward);
    freezeInTime(fade, -1);
    w.saikot1Travel = {ids: ids, fade: fade, down: down};
}

function watch(w) {
    w.minimizedChanged.connect(() => travel(w));
}
configure();
effect.configChanged.connect(configure);
effect.animationEnded.connect(finish);
effects.windowAdded.connect(watch);
for (const w of effects.stackingOrder) watch(w);
