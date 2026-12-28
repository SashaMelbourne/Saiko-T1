// Open-Meteo WMO interpretation codes. Use no weather glyph for an unknown
// observation, never imply sunshine, cloud or precipitation when data is absent.
const codes = {
    0: ["Ясно", "clear", "clear-night"],
    1: ["Малооблачно", "few-clouds", "few-clouds-night"],
    2: ["Переменная облачность", "few-clouds", "clouds-night"],
    3: ["Пасмурно", "overcast"],
    45: ["Туман", "fog"],
    48: ["Туман с изморозью", "fog"],
    51: ["Слабая морось", "showers"],
    53: ["Морось", "showers"],
    55: ["Сильная морось", "showers"],
    56: ["Ледяная морось", "freezing-rain"],
    57: ["Сильная ледяная морось", "freezing-rain"],
    61: ["Небольшой дождь", "showers"],
    63: ["Дождь", "showers"],
    65: ["Сильный дождь", "showers"],
    66: ["Слабый ледяной дождь", "freezing-rain"],
    67: ["Ледяной дождь", "freezing-rain"],
    71: ["Небольшой снег", "snow"],
    73: ["Снег", "snow"],
    75: ["Сильный снег", "snow"],
    77: ["Снежные зёрна", "snow"],
    80: ["Кратковременный дождь", "showers-scattered-day", "showers-scattered-night"],
    81: ["Ливень", "showers"],
    82: ["Сильный ливень", "showers"],
    85: ["Снежный заряд", "snow-scattered-day", "snow-scattered-night"],
    86: ["Сильный снежный заряд", "snow"],
    95: ["Гроза", "storm"],
    96: ["Гроза с градом", "storm"],
    99: ["Гроза с сильным градом", "storm"]
}
function condition(code, day) {
    const row = Number.isInteger(code) && codes[code]
    if (!row) return { text: "Нет данных", icon: "" }
    return {text: row[0], icon: "weather-" + (day === 0 && row[2] ? row[2] : row[1]) + "-symbolic"}
}
function temperature(x) {
    if (!Number.isFinite(x)) return "—"
    return String(Math.round(x)).replace("-", "−") + "°"
}
function percent(x) {
    return Number.isFinite(x) ? Math.round(x) + "%" : "—"
}
function value(x, unit, decimals) {
    return Number.isFinite(x) ? x.toFixed(decimals || 0).replace(".", ",") + " " + unit : "—"
}
function wind(degrees) {
    if (!Number.isFinite(degrees)) return ""
    return ["С", "СВ", "В", "ЮВ", "Ю", "ЮЗ", "З", "СЗ"][Math.round(degrees / 45) % 8]
}
function clock(iso) {
    return typeof iso === "string" && iso.length >= 16 ? iso.slice(11,16) : "—"
}
function station(s) {
    if (!s || typeof s.name !== "string" || !s.name.trim() ||
        !Number.isFinite(s.latitude) || !Number.isFinite(s.longitude) ||
        Math.abs(s.latitude) > 90 || Math.abs(s.longitude) > 180) return null
    return {name:s.name.trim(), latitude:s.latitude, longitude:s.longitude}
}
function kdeStation(info, label) {
    const parts = String(info || "").split("||")
    if (parts.length !== 3 || !parts[1].trim() || !parts[2].trim()) return null
    return station({name:label || parts[0].split(",")[0], latitude:Number(parts[1]), longitude:Number(parts[2])})
}
function readStation(raw) {
    try { return station(JSON.parse(raw)) } catch (_) { return null }
}
function forecastUrl(s) {
    return "https://api.open-meteo.com/v1/forecast?latitude="+s.latitude.toFixed(5)+"&longitude="+s.longitude.toFixed(5)
        + "&timezone=auto&wind_speed_unit=ms&forecast_days=7"
        + "&current=temperature_2m,apparent_temperature,weather_code,is_day,wind_speed_10m,wind_direction_10m,relative_humidity_2m,surface_pressure,cloud_cover"
        + "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_mean,sunrise,sunset"
        + "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"
}
function citiesUrl(query) {
    return "https://geocoding-api.open-meteo.com/v1/search?count=6&language=ru&name=" + encodeURIComponent(query)
}
function cities(data) {
    return (data.results || []).filter(r => station(r)).slice(0,6).map(r => ({
        place:station(r), description:[r.admin1, r.country].filter(s => s && s !== r.name).join(", ")
    }))
}
function parse(data) {
    const c=data.current, d=data.daily, h=data.hourly || {}
    if (!c || !Number.isFinite(c.temperature_2m) || !d || !Array.isArray(d.time) || !d.time.length)
        throw new Error("forecast")
    const days=d.time.slice(0,7).map((iso, i) => {
        // Use the city's calendar date even when the desktop is in a different time zone.
        const weekday=new Date(iso+"T12:00:00Z").getUTCDay()
        return {label:["Вс","Пн","Вт","Ср","Чт","Пт","Сб"][weekday] || "—",
            condition:condition(d.weather_code?.[i],1),
            high:temperature(d.temperature_2m_max?.[i]), low:temperature(d.temperature_2m_min?.[i]),
            rain:percent(d.precipitation_probability_mean?.[i])}
    })
    const hours=[]
    for (let i=0; i<(h.time || []).length && hours.length<7; ++i) {
        if (h.time[i] < String(c.time || "").slice(0,13)+":00") continue
        hours.push({label:h.time[i].slice(11,16), condition:condition(h.weather_code?.[i], h.is_day?.[i]),
            high:temperature(h.temperature_2m?.[i]), low:"", rain:percent(h.precipitation_probability?.[i])})
    }
    const speed=value(c.wind_speed_10m,"м/с",1)
    return {
        degrees:temperature(c.temperature_2m), feels:temperature(c.apparent_temperature),
        condition:condition(c.weather_code,c.is_day), wind:speed,
        days:days, hours:hours, time:clock(c.time),
        details:[
            ["Ветер", speed === "—" ? speed : [wind(c.wind_direction_10m),speed].filter(x=>x).join("  ")],
            ["Влажность",percent(c.relative_humidity_2m)],
            ["Давление",value(c.surface_pressure,"гПа")],
            ["Облачность",percent(c.cloud_cover)],
            ["Восход",clock(d.sunrise?.[0])],
            ["Закат",clock(d.sunset?.[0])]
        ]
    }
}
