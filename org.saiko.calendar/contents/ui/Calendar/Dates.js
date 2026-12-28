// Civil dates. JS constructors otherwise convert years 1–99 to 1901–1999.
function date(year, month, day) {
    const value = new Date(2000, 0, 1)
    value.setFullYear(year, month, day)
    return value
}

function same(a, b) {
    return a.getFullYear() === b.getFullYear() && a.getMonth() === b.getMonth()
        && a.getDate() === b.getDate()
}

function inMonth(day, year, month) {
    const last = date(year, month + 1, 0).getDate()
    return date(year, month, Math.min(last, day))
}

function week(value) {
    // ISO weeks are labelled by their Thursday. Work in UTC across DST changes.
    const d = new Date(0)
    d.setUTCFullYear(value.getFullYear(), value.getMonth(), value.getDate())
    d.setUTCDate(d.getUTCDate() + 4 - (d.getUTCDay() || 7))
    const thursday = d.getTime()
    d.setUTCMonth(0, 1)
    return 1 + Math.floor((thursday - d.getTime()) / 604800000)
}

function title(s) {
    return s.charAt(0).toUpperCase() + s.slice(1)
}
