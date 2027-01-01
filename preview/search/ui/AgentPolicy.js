// SPDX-License-Identifier: GPL-2.0-or-later
.pragma library

// Presentation only. Evaluating a query must never touch a provider.
var provider = Object.freeze({ name: "DeepSeek", icon: "assistant.svg" })

// Plain command lines need no flag or slash, e.g. "git status".
var localVerbs = new Set((
    "sudo doas env cd ls cat cp mv rm mkdir touch find grep rg git curl ssh wget man chmod chown " +
    "dnf pacman apt flatpak systemctl journalctl nmcli docker podman bash sh zsh fish shell echo node npm " +
    "pip cargo make kill pkill ping xdg-open dolphin konsole firefox kate open run launch search " +
    "show reboot shutdown poweroff restart открой открыть покажи найди найти запусти запустить " +
    "выключи выключить включи перезагрузи перезагрузить закрой"
).split(" "))

function plausible(word) {
    if (/^\d+$/.test(word)) return true
    // Keep technical terms in natural questions, including "что такое DNS".
    if (/^(kde|vpn|ssh|dns|tcp|http|https|html|css|pdf|ssd|hdd|usb|gpu|cpu|qt|ии|пк|цп|впн)$/.test(word)) return true
    if (/[a-zа-яё]\d[a-zа-яё]/.test(word) || (/[а-яё]/.test(word) && /[a-z]/.test(word))) return false
    // Repeated keys and runs across a keyboard often look like short words.
    if (/(.)\1\1|(..)\2\2|asdf|qwer|zxcv|hjkl|фыва|йцук|ячсм|олдж/.test(word)
            || /^(abc|qwe|qaz|asd|zxc|йцу|фыв|ячс)$/.test(word)) return false
    return word.length < 3 || /[aeiouyаеёиоуыэюя]/.test(word)
}

function contentWord(word) {
    return /^(ии|пк|цп|qt)$/.test(word) ||
        (word.length >= 3 && /[a-zа-яё]/.test(word)
             && !/^(the|are|does|can|could|would|такое|такой|такая|такие)$/.test(word))
}

// 0 = local only, 1 = offer as a secondary action, 2 = select that action.
// Classify a normalized copy. Only a user action can pass the actual query on.
function classify(query, count, strongMatch) {
    const text = String(query || "").trim().toLowerCase().replace(/\s+/g, " ")
    // Restrict suggestions to plain language. Reject paths, domains, file
    // extensions, shell/code syntax, flags and arithmetic even inside a query.
    if (!/^[a-zа-яё][a-zа-яё0-9 ,’'\-]*\??$/.test(text)
            || /(?:^|[^a-zа-яё])[-'’]|[-'’](?:[^a-zа-яё]|$)/.test(text)) return 0
    const words = text.replace(/\?$/, "").split(/[ ,]+/).filter(Boolean)
    const first = words[0]
    if (words.length < 2 || localVerbs.has(first) || /^python\d*$/.test(first)
            || !words.every(plausible) || words.every(word => word === first)) return 0

    const questionWord = /^(как|почему|зачем|когда|где|куда|откуда|кто|что|сколько|какой|какая|какие|какое|чем|how|why|when|where|who|what|which|whose|(what|who|where|when|how|why)['’]s)$/.test(first)
    const auxiliary = /^(можно ли|есть ли|нужно ли|стоит ли|правда ли|can i|can you|could you|do i|does it|is it|are there) /.test(text)
    const marked = text.endsWith("?")
    if (first === "which" && words.length === 2 && !marked) return 0
    const question = questionWord || auxiliary || marked
    // Do not surface the row while a question or phrase is barely started.
    const stem = first === "как" && /^(открыть|работает|настроить)$/.test(words[1])
    if (!words.slice(auxiliary || stem ? 2 : 1).some(contentWord)) return 0
    if (strongMatch) return question ? 1 : 0
    // A trailing question mark alone or an incomplete phrase is ambiguous.
    // In particular, never turn an empty local result into an implicit send.
    if (auxiliary || (questionWord && (words.length >= 3 || marked))) return 2
    return 1
}

function offer(query, count, strongMatch) {
    if (String(query).trim().startsWith("/")) return false

    return classify(query, count, strongMatch) > 0
}

function prefer(query, count, strongMatch) {
    return classify(query, count, strongMatch) === 2
}
