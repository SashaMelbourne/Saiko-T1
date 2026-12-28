// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Pdf

PdfPageImage {
    id: page
    required property url localFile
    readonly property bool failed: status === Image.Error || document.status === PdfDocument.Error || needsPassword
    readonly property string info: document.pageCount ? (currentFrame + 1) + "  /  " + document.pageCount : ""
    property bool needsPassword: false
    document: PdfDocument { source: page.localFile; onPasswordRequired: page.needsPassword = true }
    // PdfPageImage treats a two-dimensional request as an exact render
    // size. Leave one axis free so portrait pages retain their aspect ratio.
    sourceSize: Qt.size(0, 1440)
    fillMode: Image.PreserveAspectFit
    asynchronous: true
    Shortcut {
        sequences: ["PgDown", "Right", "Down"]
        onActivated: if (page.currentFrame + 1 < page.document.pageCount) ++page.currentFrame
    }
    Shortcut {
        sequences: ["PgUp", "Left", "Up"]
        onActivated: if (page.currentFrame) --page.currentFrame
    }
}
