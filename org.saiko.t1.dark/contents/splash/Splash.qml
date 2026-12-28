pragma ComponentBehavior: Bound
import QtQuick
import QtCore
import QtQuick.Shapes
import org.kde.kirigami as Kirigami

// The same optical model as the lock-screen wallpaper. Before installation
// and when disabled, the three dots follow the original startup stages.
Rectangle {
    id: screen
    property int stage: 0
    property int speed: 100
    property string loginWallpaper: ""
    readonly property int motion: Math.round(Kirigami.Units.longDuration * speed / 100)
    Settings {
        id: settings
        category: "SaikoT1"
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/saiko-t1/glass.ini"
    }
    gradient: Gradient {
        GradientStop { position: 0; color: "#202020" }
        GradientStop { position: 1; color: "#191919" }
    }

    // KWin continues moving the wallpaper across the desktop handoff.
    // Only the activity indicator remains on the splash.
    Image {
        anchors.fill: parent
        source: crystal.status === Loader.Ready ? "" : screen.loginWallpaper
        fillMode: Image.PreserveAspectCrop
        autoTransform: true
        asynchronous: false
    }
    Loader {
        id: crystal
        anchors.fill: parent
        Component.onCompleted: {
            screen.speed = Number(settings.value("Motion", 100))
            if (String(settings.value("Enabled", false)) !== "true") return
            const photo = String(settings.value("Image", ""))
            const base = StandardPaths.writableLocation(StandardPaths.GenericDataLocation)
            if (String(settings.value("LoginWallpaper", false)) === "true"
                    && photo.startsWith("file:///") && !photo.startsWith("file:////")) {
                if (String(settings.value("JoinClock", false)) === "true" && screen.motion > 0) {
                    setSource(base + "/plasma/wallpapers/org.saiko.t1.glass/contents/ui/LoginBackdrop.qml", {
                        photoUrl: photo, profileUrl: settings.location,
                        active: false, continuing: true, clockEnabled: false,
                        stage: Qt.binding(() => screen.stage),
                        speed: screen.speed, light: "#ffffff" === "#000000"
                    })
                }
                screen.loginWallpaper = photo
                return
            }
            setSource(base + "/plasma/wallpapers/org.saiko.t1.glass/contents/ui/Glass.qml", {
                light: "#ffffff" === "#000000",
                photoUrl: photo,
                saturation: Math.max(0, Math.min(160, Number(settings.value("WindowSaturation", 120)))) / 100,
                motion: screen.speed,
                stage: Qt.binding(() => screen.stage)
            })
        }
    }
    Item {
        visible: !screen.loginWallpaper && crystal.status !== Loader.Ready
        anchors.centerIn: parent
        width: 96
        height: 96
        opacity: screen.stage >= 2 && screen.stage < 5 ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: screen.motion; easing.type: Easing.OutCubic } }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillColor: "#f3f3f3"
                PathSvg { path: "M25.52 16.83H63.03L53.54 33.25H33.25L24.94 47.77 33.34 62.72H73.19L63.41 79.66H24.71L6.03 47.31 23.91 16.35Z" }
            }
        }
        Repeater {
            model: [[73.62, 24, 5.03], [67.07, 42.8, 9.76], [83.55, 56.32, 12.86]]
            Rectangle {
                required property int index
                required property var modelData
                x: modelData[0] - radius
                y: modelData[1] - radius
                width: modelData[2]
                height: width
                radius: width / 2
                // Plain Qt uses blue while a desktop palette is unavailable.
                color: Qt.colorEqual(screen.palette.link, "#0000ff") ? "#79dcd2" : screen.palette.link
                opacity: screen.stage >= index + 2 ? 1 : 0.22
                Behavior on opacity { NumberAnimation { duration: screen.motion } }
            }
        }
    }
}
