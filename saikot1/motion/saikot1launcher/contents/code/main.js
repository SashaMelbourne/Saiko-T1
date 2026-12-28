// SPDX-License-Identifier: GPL-2.0-or-later
"use strict";

let openTime, closeTime, popupCloseTime, menuScale;
function configure() {
    openTime = animationTime(effect.readConfig("OpenDuration", 140));
    closeTime = animationTime(effect.readConfig("CloseDuration", 95));
    popupCloseTime = animationTime(effect.readConfig("PopupCloseDuration", 100));
    menuScale = effect.readConfig("MenuScale", 0.975);
}

function panelEdge(w, fallback) {
    // A clock near the right corner can be closer to the right screen edge
    // than to the top. Use the actual panel on this output, including docks
    // shorter than their popup. Prefer the smallest gap along its normal.
    const r = w.geometry;
    if (!r) return fallback;
    let best = Infinity, edge = fallback;
    for (const panel of effects.stackingOrder) {
        if (!panel.dock || !panel.visible || panel.screen !== w.screen) continue;
        const p = panel.geometry;
        const vertical = p.height > p.width;
        if (vertical ? p.y >= r.y + r.height || p.y + p.height <= r.y
                     : p.x >= r.x + r.width || p.x + p.width <= r.x) continue;
        const before = vertical ? r.x - p.x - p.width : r.y - p.y - p.height;
        const after = vertical ? p.x - r.x - r.width : p.y - r.y - r.height;
        const gap = Math.abs(Math.max(before, after));
        if (gap >= best) continue;
        best = gap;
        edge = vertical ? (before > after ? Effect.Left : Effect.Right)
                        : (before > after ? Effect.Top : Effect.Bottom);
    }
    return edge;
}

function reveal(w, opening) {
    if (effects.hasActiveFullScreenEffect || !w.visible || (!opening && w.skipsCloseAnimation)) return;
    // Tagged applets own their anchored scale. Keep ordinary menus and
    // tooltips on KWin's linear 150 ms entrance and a shorter fade out.
    const launcher = w.appletPopup && (w.caption === "Cachy · Applications" || w.caption === "Cachy · Приложения");
    if (w.appletPopup) {
        if (!w.windowClass.startsWith("plasmashell ") ||
                (!launcher && !w.caption.endsWith(" · Saiko T1") && !w.caption.endsWith(" · SaikoT1"))) return;
    } else if (!(w.popupWindow || w.popupMenu || w.dropdownMenu || w.comboBox || w.tooltip)
               || w.lockScreen || w.dock || w.notification || w.criticalNotification
               || w.onScreenDisplay || w.outline || w.splash || w.windowClass.startsWith("kscreenlocker_greet ")) {
        return;
    }
    const duration = w.appletPopup ? (opening ? openTime : closeTime)
                                   : (opening ? animationTime(150) : popupCloseTime);
    const role = opening ? Effect.WindowAddedGrabRole : Effect.WindowClosedGrabRole;
    if (!effect.grab(w, role, true)) return;
    // KWin rounds animationTime(…) up to 1 ms at factor zero. Keep the grab
    // so Fading Popups cannot insert a transparent first frame instead.
    if (effects.animationTimeFactor === 0 || duration <= 0) {
        if (w.saikot1Reveal) {
            cancel(w.saikot1Reveal);
            delete w.saikot1Reveal;
            w.setData(Effect.WindowForceBlurRole, null);
        }
        return;
    }
    if (!opening && w.saikot1Reveal) {
        if (redirect(w.saikot1Reveal, Effect.Backward)) return;
        cancel(w.saikot1Reveal);
    }

    if (!w.appletPopup) {
        w.setData(Effect.WindowForceBlurRole, true);
        w.saikot1Reveal = animate({
            window: w, duration, keepAlive: true,
            curve: opening ? QEasingCurve.Linear : QEasingCurve.InOutSine,
            type: Effect.Opacity, from: opening ? 0 : 1, to: opening ? 1 : 0
        });
        return;
    }

    // Keep the edge facing the panel fixed, including the header or footer.
    if (opening || !w.saikot1Edge) {
        w.saikot1Edge = panelEdge(w, launcher ? Effect.Bottom : Effect.Top);
    }
    const anchor = w.saikot1Edge;
    w.setData(Effect.WindowForceBlurRole, true);
    w.saikot1Reveal = animate({
        window: w,
        duration: duration,
        curve: opening ? QEasingCurve.OutCubic : QEasingCurve.InOutSine,
        keepAlive: true,
        animations: [
            {type: Effect.Scale, sourceAnchor: anchor, targetAnchor: anchor,
             from: opening ? menuScale : 1, to: opening ? 1 : menuScale},
            {type: Effect.Opacity, from: opening ? 0 : 1, to: opening ? 1 : 0}
        ]
    });
}

configure();
effect.configChanged.connect(configure);
effects.windowAdded.connect(w => reveal(w, true));
effects.windowClosed.connect(w => reveal(w, false));
effect.animationEnded.connect(w => {
    if (!w || !w.saikot1Reveal) return;
    delete w.saikot1Reveal;
    w.setData(Effect.WindowForceBlurRole, null);
});
