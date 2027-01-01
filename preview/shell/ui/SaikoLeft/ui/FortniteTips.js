// SPDX-License-Identifier: GPL-2.0-or-later
.pragma library

// Evergreen offline fallback: deliberately not presented as live/AI news.
function fallback(ru) {
    return ru ? [
        {brief:"Дожидайся оверщита", line:"Не репикай до регена оверщита."},
        {brief:"Обходи гребни", line:"Ротируй ниже гребня, не по вершине."},
        {brief:"Разводи углы", line:"В дуо держите разные углы из укрытий."}
    ] : [
        {brief:"Reset overshield", line:"Wait for overshield before re-peeking."},
        {brief:"Rotate off ridges", line:"Rotate below ridgelines, not on top."},
        {brief:"Split peek angles", line:"In duos, play distinct angles from cover."}
    ]
}
function validTriple(value) {
    if (!Array.isArray(value) || value.length !== 3) return false
    const seen=new Set(),briefs=new Set()
    for (const tip of value) {
        if (typeof tip?.brief !== "string" || tip.brief.length<3 || tip.brief.length>20 ||
            typeof tip?.line !== "string" || tip.line.length<3 || tip.line.length>42 ||
            /[\r\n\t<>@]/.test(tip.brief+tip.line)) return false
        const b=tip.brief.toLowerCase(),l=tip.line.toLowerCase()
        if (seen.has(l)||briefs.has(b)) return false
        seen.add(l);briefs.add(b)
    }
    return true
}
