// KWin owns each live window. Keep positions in memory by window, never title.
(function () {
    const remember = __REMEMBER__;
    const records = new Map();
    // screenOrder is a preference list. During hotplug it can include a
    // destination before KWin has finished configuring the new logical output.
    function outputs() { return Array.from(workspace.screens || []); }
    function relevant(w) { return w && w.normalWindow && w.moveableAcrossScreens && !w.deleted; }
    function screen(w) { return w.output && w.output.name; }
    let previous = null;
    function video() {
        const w = workspace.activeWindow;
        const full = !!(w && w.fullScreen && w.normalWindow && !w.minimized);
        if (previous === full) return;
        previous = full;
        callDBus("org.saiko.T1", "/SaikoT1", "org.saiko.T1", "Fullscreen", full);
    }
    function save(w) {
        if (!remember || !relevant(w) || !w.output || w.fullScreen || w.maximizeMode !== 0 || !w.moveable) return;
        const old = records.get(w);
        if (old && !outputs().some(s => s.name === old.name)) return;
        const g=w.frameGeometry, area=w.output.geometry;
        records.set(w, {name:screen(w), x:g.x-area.x, y:g.y-area.y, width:g.width,height:g.height,
            areaW:area.width, areaH:area.height, missing:false});
    }
    function move(w, dest) {
        if (!relevant(w) || !dest) return;
        workspace.sendClientToScreen(w,dest);
    }
    function hop(dir) {
        const w = workspace.activeWindow;
        if (!relevant(w) || !w.output) return;
        const from=w.output.geometry;
        const distance=s=>dir*(s.geometry.y+s.geometry.height/2-from.y-from.height/2);
        const list=outputs().filter(s=>s!==w.output && distance(s)>0 &&
            s.geometry.x<from.x+from.width && from.x<s.geometry.x+s.geometry.width);
        list.sort((a,b)=>distance(a)-distance(b));
        if (list.length) {
            records.delete(w);
            move(w,list[0]);
            save(w);
        }
    }
    function restore() {
        const live=outputs();
        for (const [w,r] of records) {
            if (!r.missing || !relevant(w)) continue;
            const dest=live.find(s=>s.name===r.name);
            if (!dest) continue;
            r.missing=false;
            if (w.fullScreen || w.maximizeMode !== 0 || !w.moveable || w.move || w.resize) continue;
            // Respect KWin's own restoration, including any client constraints.
            if (screen(w)===r.name) { save(w); continue; }
            move(w,dest);
            const g=dest.geometry, width=Math.min(r.width,g.width),height=Math.min(r.height,g.height);
            w.frameGeometry={x:g.x+Math.round(Math.max(0,Math.min(g.width-width,r.x*g.width/r.areaW))),
                y:g.y+Math.round(Math.max(0,Math.min(g.height-height,r.y*g.height/r.areaH))),width,height};
        }
    }
    // Never call sendClientToScreen synchronously from a layout signal.
    // KWin may still be rebuilding output state. Coalesce hotplug bursts and
    // resolve destinations from the final list, without retaining old outputs.
    const settle = remember && typeof QTimer === "function" ? new QTimer() : null;
    if (settle) {
        settle.singleShot = true;
        settle.interval = 180;
        settle.timeout.connect(restore);
        workspace.screensChanged.connect(function() {
            const names = outputs().map(s=>s.name);
            for (const r of records.values()) {
                if (!names.includes(r.name)) r.missing = true;
            }
            settle.start();
        });
    }
    function track(w) {
        if(!w.normalWindow) return;
        w.fullScreenChanged.connect(video);
        w.minimizedChanged.connect(video);
        if (!remember) return;
        save(w);
        w.interactiveMoveResizeFinished.connect(function(){ records.delete(w); save(w); });
    }
    workspace.windowAdded.connect(track);
    workspace.windowRemoved.connect(w=>records.delete(w));
    workspace.windowActivated.connect(video);
    if (__SHORTCUTS__) {
        const russian = "__LANGUAGE__" === "ru";
        registerShortcut("SaikoT1MoveUp", russian ? "Saiko T1 · Окно на верхний экран" : "Saiko T1 · Move window to display above", "Meta+Shift+Up", ()=>hop(-1));
        registerShortcut("SaikoT1MoveDown", russian ? "Saiko T1 · Окно на нижний экран" : "Saiko T1 · Move window to display below", "Meta+Shift+Down", ()=>hop(1));
    }
    workspace.windowList().forEach(track);
    video();
})();
