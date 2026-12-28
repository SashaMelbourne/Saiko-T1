// Executed by Plasma's workspace scripting engine. Keep all existing applets
// in place. Never replace the user's containment, favorites or wallpaper.
(function (request) {
    const {plan, restore, legacy, layout, height, managed} = request;
    const kde = "org.kde.plasma.";
    const helper = "org.saiko.paneltype";
    const tray = "org.saiko.trayicons";
    const saikot1Weather = "org.saiko.weather";
    const state = managed || {added: [], heights: [], values: [], created: []};
    const byId = id => panels().find(p => p.id === id);
    const find = (p,id) => p && p.widgets().find(w => w.id === id);
    function add(p, name) {
        const exists = p.widgets().find(w => w.type === name);
        const w = exists || p.addWidget(name);
        if (w && !exists) state.added.push([p.id, w.id, name]);
        return w;
    }
    function setting(w, sub, key, value) {
        w.currentConfigGroup = sub ? [sub] : [];
        w.writeConfig(key, value);
        w.reloadConfig();
    }
    function restoreStockPins(pid, styler) {
        if (state.stockTasks?.[0] !== pid) return;
        const tasks = find(byId(pid),state.stockTasks[1]);
        if (tasks?.type !== kde+"icontasks") return;
        styler.currentConfigGroup = ["General"];
        let pins;
        try { pins = JSON.parse(styler.readConfig("stockLaunchers","null")); } catch (_) { return; }
        const discover = "applications:org.kde.discover.desktop";
        if (!Array.isArray(pins) || !pins.includes(discover)) return;
        const visible = pins.filter(pin => pin !== discover);
        tasks.currentConfigGroup = ["General"];
        // Never undo a manual edit, including unpinning everything.
        if (String(tasks.readConfig("launchers")) !== String(visible)) return;
        setting(tasks,"General","launchers",pins);
        // Restore the implicit default, not a frozen copy of today's list.
        let c = new ConfigFile("plasma-org.kde.plasma.desktop-appletsrc","Containments");
        for (const group of [pid,"Applets",tasks.id,"Configuration","General"])
            c = new ConfigFile(c,String(group));
        c.deleteEntry("launchers");
    }
    if (restore) {
        // A popup can remember the size it was given by Layout without
        // ever being resized by the user. Compare both dimensions together
        // before restoring either. Never treat a manual resize as automatic.
        const launcherSizes = new Map();
        for (const [pid,id,type,sub,key,old,last] of state.values) {
            const w = find(byId(pid),id);
            if (!w || w.type !== type) continue;
            w.currentConfigGroup = sub ? [sub] : [];
            let owned = String(w.readConfig(key)) === String(last);
            if (type === kde+"kickoff" && !sub && ["popupHeight","popupWidth"].includes(key)) {
                if (!launcherSizes.has(id)) {
                    const added = state.added.find(a => a[0]===pid && a[2]===helper);
                    const styler = added && find(byId(pid),added[1]);
                    if (styler && styler.type === helper) {
                        styler.currentConfigGroup = ["General"];
                        const managedId = Number(styler.readConfig("managedLauncherId",0));
                        if (managedId === -1) launcherSizes.set(id,false);
                        if (managedId === id || managedId === -2) {
                            const keys = ["Height","Width"];
                            const same = keys.every(k => {
                                const expected = Number(styler.readConfig("managedLauncher"+k,0));
                                return expected>0 && expected === Number(w.readConfig("popup"+k));
                            });
                            const initial = keys.every(k => state.values.some(row => row[0]===pid &&
                                row[1]===id && row[4]==="popup"+k && String(row[6])===String(w.readConfig(row[4]))));
                            launcherSizes.set(id,same || initial);
                        }
                    }
                }
                if (launcherSizes.has(id)) owned = launcherSizes.get(id);
            }
            if (owned && String(w.readConfig(key)) !== String(old)) setting(w, sub, key, old);
        }
        for (const [pid,old,last] of state.heights) {
            const p = byId(pid);
            if (p && p.height === last) p.height = old;
        }
        for (const [pid,id,type] of state.added) {
            const w = find(byId(pid),id);
            if (w && w.type === type) {
                if (type === helper) restoreStockPins(pid,w);
                if (state.dock && pid === state.dock.id && type === helper)
                    setting(w,"General","compactDock",false);
                w.remove();
            }
        }
        if (state.dock) {
            const p = byId(state.dock.id);
            if (p) {
                if (p.height === 48) p.height = state.dock.height;
                if (p.lengthMode === "fit") p.lengthMode = state.dock.lengthMode;
                if (p.opacity === "translucent") p.opacity = state.dock.opacity;
                if (p.alignment === "center") p.alignment = state.dock.alignment;
                if (p.floating) p.floating = state.dock.floating;
            }
            // Keep a panel if it now hosts any user-added widget.
            for (const id of state.created) {
                const q = byId(id);
                if (q && !q.widgets().some(w => !state.added.some(a => a[0]===id && a[1]===w.id))) q.remove();
            }
        }
        print(JSON.stringify({restored:true}));
        return;
    }
    const original = panels();
    if (!original.length) { print(plan.length ? "null" : JSON.stringify(state)); return; }
    const dock = original[0];
    const stock = ["kickoff","pager","icontasks","marginsseparator","systemtray","digitalclock","showdesktop"];
    const items = dock.widgets();
    const isStock = original.length === 1 && dock.location === "bottom" &&
        dock.lengthMode === "fill" && items.length === stock.length &&
        items.every((w,i) => w.type === kde + stock[i]);
    if (layout && isStock) {
        state.dock = {id:dock.id, height:dock.height, alignment:dock.alignment,
            floating:dock.floating, lengthMode:dock.lengthMode, opacity:dock.opacity};
        function bar(alignment) {
            const q = new Panel;
            state.created.push(q.id);
            q.screen = dock.screen;
            q.location = "top";
            q.lengthMode = "fit";
            q.alignment = alignment;
            q.floating = true;
            q.opacity = "translucent";
            q.height = height;
            return q;
        }
        const right = bar("right");
        const left = bar("left");
        const middle = bar("center");
        add(right,kde+"systemtray");
        add(right,helper);
        add(right,tray);
        add(left,"org.saiko.temps");
        if (knownWidgetTypes.includes("org.saiko.gaming")) add(left,"org.saiko.gaming");
        add(left,"org.saiko.player");
        add(left,helper);

        // Only the three new panels receive applets. Existing pins, clocks and
        // weather stations belong to the user and retain their configuration.
        // An older worker can still be finishing a switch during installation.
        // It has no font or spacing tokens. Keep a working clock in that case.
        const weatherType = knownWidgetTypes.includes(saikot1Weather) ? saikot1Weather : kde+"weather";
        const weather = request.spacers?.length === 3 &&
            knownWidgetTypes.includes(weatherType) && knownWidgetTypes.includes(kde+"panelspacer");
        function spacer(length) {
            const w = middle.addWidget(kde+"panelspacer");
            if (!w) return;
            state.added.push([middle.id,w.id,w.type]);
            setting(w,"General","expanding",false);
            setting(w,"General","length",length);
        }
        if (weather) {
            spacer(request.spacers[0]);
            const forecast = add(middle,weatherType);
            if (forecast && weatherType === saikot1Weather) setting(forecast,"General","managedWeather",true);
            else if (forecast) setting(forecast,"Appearance","showTemperatureInCompactMode",true);
            spacer(request.spacers[1]);
        }
        const clock = add(middle,kde+"digitalclock");
        if (clock) setting(clock,"Appearance","showDate",false);
        if (clock && request.type) {
            setting(clock,"Appearance","autoFontAndSize",false);
            setting(clock,"Appearance","fontFamily",request.type.digits);
            setting(clock,"Appearance","fontSize",request.type.size);
            setting(clock,"Appearance","fontWeight",request.type.weight);
        }
        if (weather) spacer(request.spacers[2]);
        add(middle,helper);
        dock.lengthMode = "fit";
        dock.alignment = "center";
        dock.floating = true;
        dock.opacity = "translucent";
        dock.height = 48;
    }
    for (const spec of plan) {
        const p = byId(spec.id);
        if (!p || !p.widgets().some(w => spec.types[w.id] === w.type)) continue;
        if (spec.add) {
            const old = p.widgets().find(w => w.type === helper);
            if (legacy && old) state.added.push([p.id,old.id,helper]);
            if (!old) {
                const styler = add(p,helper);
                if (styler && isStock && p.id === dock.id && !legacy &&
                    typeof applicationExists === "function" && !applicationExists("org.kde.discover.desktop")) {
                    const tasks = items[2];
                    tasks.currentConfigGroup = ["General"];
                    if (!tasks.configKeys.includes("launchers")) {
                        state.stockTasks = [p.id,tasks.id];
                        setting(styler,"General","stockTasksId",tasks.id);
                    }
                }
                const launcher = spec.autoLauncher && find(p,spec.autoLauncher);
                if (styler && !legacy && (spec.autoLauncher===-2 || (launcher && launcher.type===kde+"kickoff"))) {
                    setting(styler,"General","managedLauncherId",spec.autoLauncher);
                    // Even with a custom size, Plasma can subtract the change
                    // in frame padding from the saved client dimensions on hide.
                    // Remember both without imposing any size on the applet.
                    if (spec.savedLauncher) {
                        const [id,width,height] = spec.savedLauncher;
                        if (find(p,id)?.type === kde+"kickoff") {
                            state.values.push([p.id,id,kde+"kickoff","","popupWidth",width,width],
                                              [p.id,id,kde+"kickoff","","popupHeight",height,height]);
                        }
                    }
                }
            }
            if (state.dock && p.id === state.dock.id) {
                const styler = p.widgets().find(w=>w.type === helper);
                if (styler) setting(styler,"General","compactDock",true);
                const launcher = p.widgets().find(w=>w.type === kde+"kickoff");
                if (launcher) {
                    launcher.currentConfigGroup = ["General"];
                    const icon = launcher.readConfig("icon", "start-here-kde");
                    if (icon === "/usr/share/icons/cachyos.svg") {
                        setting(launcher,"General","icon","cachyos");
                        state.values.push([p.id,launcher.id,launcher.type,"General","icon",icon,"cachyos"]);
                    }
                }
            }
        }
        if (!state.dock && p.widgets().some(w => w.type === kde+"systemtray")) add(p,tray);
        // Existing weather stations use the non-destructive panel bridge.
        // Add an instance only to a dedicated centre clock without weather.
        const row = p.widgets();
        const clock = row.find(w => w.type === kde+"digitalclock");
        if (layout && !state.dock && p.location === "top" && p.alignment === "center" &&
            knownWidgetTypes.includes(saikot1Weather) && clock &&
            row.every(w => [helper,kde+"digitalclock",kde+"panelspacer"].includes(w.type))) {
            const index = clock.index;
            const forecast = add(p,saikot1Weather);
            if (forecast) {
                setting(forecast,"General","managedWeather",true);
                if (index >= 0) forecast.index = index;
            }
        }
        if (spec.top && p.location === "top" && spec.height && (layout || legacy)) {
            if (!legacy) p.height = height;
            state.heights.push([p.id,spec.height,height]);
        } else if (!legacy && !state.dock && spec.height && spec.height < p.height) {
            // Plasma can grow a floating panel to the SVG's minimum height
            // as soon as the shell changes, before our worker even starts.
            // Remember only that adjustment, and leave later user edits alone.
            const minimum = p.location === "bottom" ? 48 : (p.location === "top" ? height : 0);
            if (p.height === minimum) state.heights.push([p.id,spec.height,p.height]);
        }
        for (const [id,sub,key,old,value] of spec.values) {
            const w = find(p,id);
            if (!w || w.type !== spec.types[id] || value === null || String(old) === String(value)) continue;
            if (!legacy) setting(w,sub,key,value);
            state.values.push([p.id,id,w.type,sub,key,old,value]);
        }
    }
    print(JSON.stringify(state));
})(SAIKOT1_REQUEST);
