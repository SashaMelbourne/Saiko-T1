// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import "SaikoType.js" as T1

// SaikoText owns the selected UI family. Keep just two roles per rail.
// Match the measurement contract without inheriting its heavier weight.
SaikoText {
    property bool primary: false
    required property bool compact
    textRole: primary ? (compact ? T1.action : T1.title)
                      : (compact ? T1.caption : T1.navigation)
    font.features: ({ "tnum": 1 })
}
