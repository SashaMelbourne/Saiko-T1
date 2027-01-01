// Generated from kit/glass.json and theme text tokens; do not edit.
.pragma library
var regular = Object.freeze({"dark":{"ink":"#f3f3f3","secondary":"#f3f3f3","danger":"#fff1f3","warning":"#fff0e8"},"light":{"ink":"#202020","secondary":"#202020","danger":"#48080d","warning":"#301c07"}});
function palette(light, confirmed) { return confirmed === true ? regular[light ? 'light' : 'dark'] : null }
function role(light, confirmed, name, fallback) { var p = palette(light, confirmed); return p && p[name] ? p[name] : fallback }
var textAlpha = Object.freeze({title:1.0,detail:1.0,activeDetail:1.0,section:1.0,hint:1.0});
function searchAlpha(confirmed,fallback) { return confirmed === true ? textAlpha : fallback }
function textOpacity(confirmed,fallback) { return confirmed === true ? 1.0 : fallback }
function selection(light,confirmed,fallback) { return confirmed === true ? (light ? '#ffffff' : '#000000') : fallback }
