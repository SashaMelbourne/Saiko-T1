const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const ui = path.join(__dirname, "../org.saiko.weather/contents/ui/Weather");
// Node does not understand QML .pragma / .import directives. Supply the
// same JS helper with a deterministic QLocale for each test.
function forecast(locale) {
    const Lang = {Qt: {locale: (name = locale) => ({name})}};
    const helper = fs.readFileSync(path.join(ui, "../Language.js"), "utf8");
    vm.runInNewContext(helper.replace(/^\.pragma library/, ""), Lang);
    const api = {Lang};
    const source = fs.readFileSync(path.join(ui, "Forecast.js"), "utf8");
    vm.runInNewContext(source.replace(/^\.import .* as Lang/, ""), api);
    return api;
}
const api = forecast("ru_RU");
for (const locale of ["ru_RU", "ru_KZ", "en_US", "de_DE", "C"]) {
    const w = forecast(locale);
    const russian = locale.startsWith("ru_");
    const report = w.parse({current: {temperature_2m: 0, weather_code: 3, wind_speed_10m: 2.5},
                            daily: {time: ["2026-12-27"]}});
    assert.equal(report.days[0].label, russian ? "Вс" : "Sun");
    assert.equal(report.condition.text, russian ? "Пасмурно" : "Overcast");
    assert.equal(report.wind, russian ? "2,5 м/с" : "2.5 m/s");
    assert.equal(w.wind(45), russian ? "СВ" : "NE");
    assert.equal(new URL(w.citiesUrl("a&b")).searchParams.get("language"), russian ? "ru" : "en");
}
for (const code of [0,1,2,3,45,48,51,53,55,56,57,61,63,65,66,67,71,73,75,77,80,81,82,85,86,95,96,99]) {
    for (const isDay of [0,1]) {
        const {icon,text} = api.condition(code,isDay);
        assert.ok(text && !text.includes("?") && icon);
        for (const variant of ["Dark","Light"]) {
            const file = path.join(ui,"icons",variant,icon+".svg");
            assert.match(fs.readFileSync(file,"utf8"), /<svg/);
            assert.ok(!fs.realpathSync(file).includes("none-available"));
        }
    }
}
for (const missing of [null,undefined,999,-1,NaN]) {
    assert.equal(api.condition(missing,0).icon,"");
}
assert.equal(api.temperature(null),"—");
assert.equal(api.temperature(-0.2),"0°");
assert.equal(api.percent(0),"0%");
assert.equal(api.kdeStation("Town||-46.1||15.3","Город").name,"Город");
assert.equal(api.kdeStation("Town||||15.3",""),null);
assert.equal(api.kdeStation("Town||0||223",""),null);
assert.equal(api.readStation("broken"),null);
assert.equal(api.cities({results:[{name:"A",latitude:0,longitude:0}]}).length,1);
assert.ok(api.citiesUrl("a&b").endsWith("a%26b"));
const report=api.parse({
    current:{temperature_2m:0, weather_code:3, time:"2026-12-27T23:45"},
    daily:{time:["2026-12-27","2026-12-28","2026-12-29","2026-12-30"],
        weather_code:[45,77,77,77],temperature_2m_min:[-4,-3,0,-1]},
    hourly:{time:["2026-12-27T22:00","2026-12-27T23:00","2026-12-28T00:00"],
        weather_code:[0,0,3],is_day:[0,0,0]}
});
assert.equal(report.days[0].label,"Вс");
assert.equal(report.days[2].low,"0°");
assert.equal(report.hours[0].label,"23:00");
assert.equal(report.hours[1].label,"00:00");
assert.equal(report.hours[0].condition.icon,"weather-clear-night-symbolic");
for (const day of report.days.slice(1)) assert.equal(day.condition.icon,"weather-snow-symbolic");
assert.throws(()=>api.parse({current:{temperature_2m:null}}));
console.log("Weather symbols, city selection, 28 codes, missing fields and midnight passed");
