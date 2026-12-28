.import "../Language.js" as Lang

// Open-Meteo WMO interpretation codes. Use no weather glyph for an unknown
// observation, never imply sunshine, cloud or precipitation when data is absent.
const codes = {
    0: [Lang.pick("Ясно", "Clear"), "clear", "clear-night"],
    1: [Lang.pick("Малооблачно", "Mostly clear"), "few-clouds", "few-clouds-night"],
    2: [Lang.pick("Переменная облачность", "Partly cloudy"), "few-clouds", "clouds-night"],
    3: [Lang.pick("Пасмурно", "Overcast"), "overcast"],
    45: [Lang.pick("Туман", "Fog"), "fog"],
    48: [Lang.pick("Туман с изморозью", "Rime fog"), "fog"],
    51: [Lang.pick("Слабая морось", "Light drizzle"), "showers"],
    53: [Lang.pick("Морось", "Drizzle"), "showers"],
    55: [Lang.pick("Сильная морось", "Heavy drizzle"), "showers"],
    56: [Lang.pick("Ледяная морось", "Freezing drizzle"), "freezing-rain"],
    57: [Lang.pick("Сильная ледяная морось", "Heavy freezing drizzle"), "freezing-rain"],
    61: [Lang.pick("Небольшой дождь", "Light rain"), "showers"],
    63: [Lang.pick("Дождь", "Rain"), "showers"],
    65: [Lang.pick("Сильный дождь", "Heavy rain"), "showers"],
    66: [Lang.pick("Слабый ледяной дождь", "Light freezing rain"), "freezing-rain"],
    67: [Lang.pick("Ледяной дождь", "Freezing rain"), "freezing-rain"],
    71: [Lang.pick("Небольшой снег", "Light snow"), "snow"],
    73: [Lang.pick("Снег", "Snow"), "snow"],
    75: [Lang.pick("Сильный снег", "Heavy snow"), "snow"],
    77: [Lang.pick("Снежные зёрна", "Snow grains"), "snow"],
    80: [Lang.pick("Кратковременный дождь", "Light showers"), "showers-scattered-day", "showers-scattered-night"],
    81: [Lang.pick("Ливень", "Showers"), "showers"],
    82: [Lang.pick("Сильный ливень", "Heavy showers"), "showers"],
    85: [Lang.pick("Снежный заряд", "Snow showers"), "snow-scattered-day", "snow-scattered-night"],
    86: [Lang.pick("Сильный снежный заряд", "Heavy snow showers"), "snow"],
    95: [Lang.pick("Гроза", "Thunderstorm"), "storm"],
    96: [Lang.pick("Гроза с градом", "Thunderstorm with hail"), "storm"],
    99: [Lang.pick("Гроза с сильным градом", "Thunderstorm with heavy hail"), "storm"]
}
function condition(code, day) {
    const row = Number.isInteger(code) && codes[code]
    if (!row) return { text: Lang.pick("Нет данных", "No data"), icon: "" }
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
    if (!Number.isFinite(x)) return "—"
    const number = x.toFixed(decimals || 0)
    return (Lang.russian ? number.replace(".", ",") : number) + " " + unit
}
function wind(degrees) {
    if (!Number.isFinite(degrees)) return ""
    const compass = Lang.russian ? ["С", "СВ", "В", "ЮВ", "Ю", "ЮЗ", "З", "СЗ"]
                                 : ["N", "NE", "E", "SE", "S", "SW", "W", "NW"]
    return compass[Math.round(degrees / 45) % 8]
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
    return "https://geocoding-api.open-meteo.com/v1/search?count=6&language=" + Lang.pick("ru", "en") + "&name=" + encodeURIComponent(query)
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
    const names = Lang.russian ? ["Вс", "Пн", "Вт", "Ср", "Чт", "Пт", "Сб"]
                               : ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"]
    const days=d.time.slice(0,7).map((iso, i) => {
        // Use the city's calendar date even when the desktop is in a different time zone.
        const weekday=new Date(iso+"T12:00:00Z").getUTCDay()
        return {label:names[weekday] || "—",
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
    const speed=value(c.wind_speed_10m, Lang.pick("м/с", "m/s"), 1)
    return {
        degrees:temperature(c.temperature_2m), feels:temperature(c.apparent_temperature),
        condition:condition(c.weather_code,c.is_day), wind:speed,
        days:days, hours:hours, time:clock(c.time),
        details:[
            [Lang.pick("Ветер", "Wind"), speed === "—" ? speed : [wind(c.wind_direction_10m),speed].filter(x=>x).join("  ")],
            [Lang.pick("Влажность", "Humidity"),percent(c.relative_humidity_2m)],
            [Lang.pick("Давление", "Pressure"),value(c.surface_pressure,Lang.pick("гПа", "hPa"))],
            [Lang.pick("Облачность", "Cloud cover"),percent(c.cloud_cover)],
            [Lang.pick("Восход", "Sunrise"),clock(d.sunrise?.[0])],
            [Lang.pick("Закат", "Sunset"),clock(d.sunset?.[0])]
        ]
    }
}
