// Exercise the same panel transaction that Plasma evaluates, in memory.
const fs = require("node:fs");
const path = require("node:path");
const check = require("node:assert/strict");
const vm = require("node:vm");
const source = fs.readFileSync(path.join(__dirname, "panels.js"), "utf8");
const tokens = require("./tokens.json");
const kde = "org.kde.plasma.";
const defaults = ["kickoff","pager","icontasks","marginsseparator","systemtray","digitalclock","showdesktop"];
function fixture(available, layout, edit, autoResize=false, popup="", stock="") {
    let ids = 0, list = [];
    class Panel {
        constructor() {
            Object.assign(this,{id:++ids,location:"bottom",lengthMode:"fill",alignment:"left",
                opacity:"adaptive",height:46,floating:false,screen:0,items:[]});
            list.push(this);
        }
        widgets() { return this.items; }
        remove() { list = list.filter(p=>p !== this); }
        addWidget(type) {
            const item = {id:++ids,type,config:{},get configKeys(){return Object.keys(this.config);},
                remove:()=>{this.items=this.items.filter(w=>w!==item);},
                readConfig(key, fallback) {return this.config[key] ?? fallback;},
                writeConfig(key,val) {this.config[key]=val;},reloadConfig(){}};
            this.items.push(item);
            return item;
        }
    }
    const dock = new Panel();
    defaults.forEach(name=>dock.addWidget(kde+name));
    const pins = dock.items[2];
    if (!stock) pins.writeConfig("launchers","applications:my.desktop");
    if (stock==="empty") pins.writeConfig("launchers","");
    const defaultPins = ["preferred://browser","applications:org.kde.discover.desktop","preferred://filemanager"];
    class ConfigFile {
        deleteEntry(key) {
            check.deepEqual(Array.from(pins.config[key]),defaultPins);
            delete pins.config[key];
        }
    }
    const widgets = [...dock.items];
    const spec = {id:dock.id,height:dock.height,types:Object.fromEntries(widgets.map(w=>[w.id,w.type])),
        add:true,values:[]};
    const launcher = widgets[0];
    if (popup) {
        Object.assign(launcher.config,{popupWidth:560,popupHeight:400});
        spec.autoLauncher=launcher.id;
        spec.values.push([launcher.id,"","popupWidth",560,636],[launcher.id,"","popupHeight",400,470]);
    }
    function transaction(managed) {
        const request={plan:[spec],restore:!!managed,layout,managed,height:2*tokens.radius.top,
            type:tokens.type,spacers:tokens.space.weatherSpacers};
        let result;
        vm.runInNewContext(source.replace("SAIKOT1_REQUEST",JSON.stringify(request)),
            {panels:()=>list,Panel,ConfigFile,applicationExists:()=>stock==="installed",
             knownWidgetTypes:available,print:v=>result=JSON.parse(v)});
        return result;
    }
    if (autoResize) dock.height=48;
    const state=transaction(null);
    if (["missing","changed"].includes(stock)) {
        check.deepEqual(state.stockTasks,[dock.id,pins.id]);
        const helper=dock.items.find(w=>w.type==="org.saiko.paneltype");
        check.equal(helper.config.stockTasksId,pins.id);
        helper.config.stockLaunchers=JSON.stringify(defaultPins);
        pins.config.launchers=stock==="changed" ? "applications:mine.desktop" : defaultPins.filter((_,i)=>i!==1).join(",");
    } else check.equal(state.stockTasks,undefined);
    check.equal(list.length,layout ? 4 : 1);
    if (layout) {
        const applets=alignment=>list.find(p=>p.location==="top" && p.alignment===alignment).items;
        const center=applets("center");
        check.equal(applets("left").some(w=>w.type==="org.saiko.gaming"),available.includes("org.saiko.gaming"));
        check.equal(center.find(w=>w.type===kde+"digitalclock").config.showDate,false);
        const weatherType=available.includes("org.saiko.weather") ? "org.saiko.weather" : kde+"weather";
        const weather=available.includes(weatherType) && available.includes(kde+"panelspacer");
        check.equal(center.some(w=>w.type===weatherType),weather);
        if (weather && weatherType==="org.saiko.weather") {
            check.equal(center.find(w=>w.type===weatherType).config.managedWeather,true);
            check.ok(!center.some(w=>w.type===kde+"weather"));
        }
        check.deepEqual(center.filter(w=>w.type===kde+"panelspacer").map(w=>w.config.length),
            weather ? tokens.space.weatherSpacers : []);
        if (edit) {
            dock.height=52;
            list.find(p=>p.location==="top" && p.alignment==="center").addWidget("local.test");
        }
    }
    if (popup) {
        const settings=dock.items.find(w=>w.type==="org.saiko.paneltype").config;
        check.equal(settings.managedLauncherId,launcher.id);
        check.equal(launcher.config.popupHeight,470);
        if (popup!=="closed") {
            Object.assign(settings,{managedLauncherWidth:671,managedLauncherHeight:404});
            Object.assign(launcher.config,{popupWidth:671,popupHeight:404});
            if (popup==="manual") launcher.config.popupHeight=580;
            if (popup==="optout") settings.managedLauncherId=-1;
        }
    }
    transaction(state);
    if (popup) {
        const managed=["closed","constrained"].includes(popup);
        check.equal(launcher.config.popupWidth,managed ? 560 : 671);
        check.equal(launcher.config.popupHeight,managed ? 400 : popup==="manual" ? 580 : 404);
    }
    check.equal(list.length, edit ? 2 : 1);
    if (edit) check.deepEqual(list[1].items.map(w=>w.type),["local.test"]);
    check.deepEqual(dock.items,widgets);
    check.equal(dock.height,edit ? 52 : 46);
    check.equal(dock.lengthMode,"fill");
    check.equal(pins.config.launchers,!stock ? "applications:my.desktop" :
        stock==="changed" ? "applications:mine.desktop" : stock==="empty" ? "" : undefined);
}
const all=[kde+"weather",kde+"panelspacer","org.saiko.gaming"];
for (const layout of [true,false])
    for (const stock of ["missing","changed","installed","empty"]) fixture(all,layout,false,false,"",stock);
for (const state of ["closed","constrained","manual","optout"]) fixture(all,true,false,false,state);
fixture(all,true,false);
fixture(all,true,true);
fixture(all,false,false);
fixture(all,false,false,true);
fixture([],true,false);
fixture([kde+"weather"],true,false);
fixture([...all,"org.saiko.weather"],true,false);
fixture(["org.saiko.weather",kde+"panelspacer"],true,false);

// A custom clock island acquires weather once. On exit only the instance
// created by the theme is removed, never a station previously configured in KDE.
for (const existing of ["",kde+"weather","org.saiko.weather"]) {
    const helpers=["org.saiko.paneltype",kde+"digitalclock"];
    const items = helpers.concat(existing ? [existing] : []).map((type,id)=>({type,id:id+10,index:id}));
    const original = items.slice();
    const p={id:48,location:"top",alignment:"center",height:36,widgets:()=>items,
        addWidget(type) {
            const w={id:60,type,writeConfig(k,v) {this[k]=v;},reloadConfig(){},
                remove(){items.splice(items.indexOf(w),1);}};
            items.push(w); return w;
        }};
    const plan=[{id:p.id,types:{11:kde+"digitalclock"},values:[],top:true}];
    function run(managed,restore=false) {
        const request={plan,restore,managed,layout:true,height:36};
        let result;
        vm.runInNewContext(source.replace("SAIKOT1_REQUEST",JSON.stringify(request)),
            {panels:()=>[p], knownWidgetTypes:["org.saiko.weather"],print:v=>result=JSON.parse(v)});
        return result;
    }
    const state=run(null);
    check.equal(items.length,3);
    check.equal(items[2].type,existing||"org.saiko.weather");
    if (!existing) check.equal(items[2].managedWeather,true);
    run(state);
    check.equal(items.length,3);
    run(state,true);
    check.deepEqual(items,original);
}
