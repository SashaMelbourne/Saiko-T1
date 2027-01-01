.pragma library

// Saiko T1 ships two languages. Keep month names and numbers in the same
// language as the labels, including on desktops using a third locale.
var russian = Qt.locale().name.split("_")[0] === "ru"
var locale = Qt.locale(russian ? "ru_RU" : "en_US")

function pick(ru, en) {
    return russian ? ru : en
}
