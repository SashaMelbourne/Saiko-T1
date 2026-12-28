// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "Features.js" as Features

// Use the original text layout as the lens mask. Locale, variable fonts,
// tabular figures and the accessible text all stay with the native clock.
Text {
    id: time
    required property Item wallpaper
    required property Item surface
    // LockLayout receives the source image, the login hosts capture their
    // wallpaper with the contrast veil already composited onto it.
    property bool rawWallpaper: false
    property bool light: surface?.light ?? false
    property bool optical: true
    property real density: .1875
    property real depth: .8
    property real bend: .9
    property real frost: .35
    property real saturation: 1.2
    property real reflections: .65
    property bool glint: true
    property bool shaderFailed: false

    // Match the chosen clock at the default Saiko T1 settings. Keep the
    // endpoints of each global control, including zero displacement/blur.
    function calibrate(value: real, base: real, chosen: real): real {
        const t = Math.max(0, Math.min(value, 1))
        return t <= base ? t * chosen / base : chosen + (t - base) * (1 - chosen) / (1 - base)
    }
    readonly property vector4d clockProfile: Qt.vector4d(calibrate(depth, .80, .43),
        bend, calibrate(frost, .35, .55), calibrate(reflections, .65, .57))
    property vector4d lens: clockProfile
    // Relief, transmission, edge light and brightness are local to the digits.
    readonly property vector4d clockFinish: Qt.vector4d(.53, .67, .13, .46)
    property vector4d tuning: clockFinish

    FontLoader { id: face; source: Qt.resolvedUrl("Inter-SemiBold.ttf") }
    font.family: face.status === FontLoader.Ready ? face.name : Qt.application.font.family

    textFormat: Text.PlainText
    style: Text.Normal
    // Qt includes tracking after the final digit. Restore that advance to keep the optical centre.
    property int digitSize: 165
    font.pixelSize: digitSize
    font.letterSpacing: -digitSize * .022
    rightPadding: -font.letterSpacing
    layer.enabled: Features.shaderReady && optical && !!wallpaper && !!surface
        && !shaderFailed && width > 0 && height > 0 && visible
        && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Unknown
    layer.smooth: true
    layer.mipmap: true
    layer.textureSize: Qt.size(Math.max(1, Math.ceil(width * 2)), Math.max(1, Math.ceil(height * 2)))
    layer.effect: ShaderEffect {
        property var source
        property var wallpaper: time.wallpaper
        property vector2d viewport: Qt.vector2d(Math.max(1, time.surface?.width ?? 0),
                                              Math.max(1, time.surface?.height ?? 0))
        property vector2d paneSize: Qt.vector2d(time.width, time.height)
        property vector2d origin: {
            let x = 0, y = 0
            for (let item = time; item && item !== time.surface; item = item.parent) {
                x += item.x
                y += item.y
            }
            return Qt.vector2d(x,y)
        }
        property vector4d optics: Qt.vector4d(time.lens.x, time.lens.y, time.lens.z,
                                             time.lens.w * (time.glint ? 1 : .36))
        property real saturation: time.saturation
        property vector4d tuning: time.tuning
        property vector4d material: Qt.vector4d(time.density, time.rawWallpaper ? 1 : 0,
                                               time.light ? 1 : 0, time.color.a)
        vertexShader: Qt.resolvedUrl("glass.vert.qsb")
        fragmentShader: Qt.resolvedUrl("clock.frag.qsb")
        onStatusChanged: if (status === ShaderEffect.Error) time.shaderFailed = true
    }
}
