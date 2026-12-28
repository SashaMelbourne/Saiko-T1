from pathlib import Path
import tempfile,shutil,subprocess,os,sys
project=Path(__file__).resolve().parents[2]
os.chdir(project)
if sys.argv[1:] not in (['downloads'],['player']):
    raise SystemExit('Specify downloads or player')
from fixture import make_widget
for kind in sys.argv[1:]:
 with tempfile.TemporaryDirectory() as dest:
    path=Path(dest)
    shutil.copytree(Path('org.saiko.'+kind)/'contents/ui',path,dirs_exist_ok=True)
    (path/'files').mkdir()
    (path/'user-dirs.dirs').write_text(f'XDG_DOWNLOAD_DIR="{path}/files"\n')
    for fname in ['system_x86_64_multilanguage_release_2026_12_24_latest_image.iso','system_x86_64_multilanguage_release_2026_12_21_edition.iso','Downloading.part','Partial.filepart','Temporary.TEMP','Backup~']:
        (path/'files'/fname).write_text('test')
    shutil.copyfile(Path.home()/'.config/kdeglobals',path/'kdeglobals')
    make_widget(path)
    test='''import QtQuick
import QtTest
import QtQuick.Layouts
import org.kde.plasma.components as PC3
Item {
    id: screen
    width: 430; height: 330
    Rectangle { anchors.fill: parent; color: "#191919" }
    Widget { id: widget; visible: false }
    Loader {
        id: panel
        x: 20; y: 8
        sourceComponent: widget.preferredRepresentation
        width: Math.max(1,widget.Layout.preferredWidth); height: 48
    }
    Rectangle {
        id: bg
        color: "#191919"
        x: 10; y: 66
        width: popup.width + 20
        height: popup.height + 20
        Loader { id: popup; x: 10; y: 10; sourceComponent: widget.fullRepresentation }
    }
    TestCase {
        name: "Widget"
        when: windowShown
        function test_check() {
            wait(600)
            TEST
        }
    }
}'''
    if kind=='downloads':
        test=test.replace('TEST','''
            const russian = Qt.locale().name.startsWith("ru_")
            compare(widget.toolTipMainText, russian ? "Загрузки" : "Downloads")
            compare(widget.sizeText(1536), russian ? "1,5 КБ" : "1.5 KB")
            compare(popup.item.paths.length,2)
            const icon=panel.item.children[0]
            const dims=()=>[icon.x,icon.y,icon.width,icon.height,icon.scale].join()
            mouseMove(screen, 400, 20)
            wait(250)
            const before=dims()
            mouseMove(panel.item,20,20)
            wait(300)
            compare(dims(),before)
            mousePress(panel.item,20,20)
            wait(200)
            compare(dims(),before)
            mouseRelease(panel.item,20,20)
            tryCompare(widget,"expanded",false)
            tryVerify(()=>!popup.item.directory)
            compare(popup.item.paths.length,0)
            mouseClick(panel.item,20,20)
            tryVerify(()=>!!popup.item.directory && popup.item.paths.length===2)
            mouseMove(popup.item,120,67)
            wait(300)
            console.log("same dock geometry idle/hover/press:", before)
            function findHovered(item) {
                if (item instanceof PC3.ItemDelegate && item.hovered) return item
                for (const child of item.children) {
                    const row=findHovered(child)
                    if (row) return row
                }
                return null
            }
            const row = findHovered(popup.item)
            verify(!!row)
            verify(row.hovered)
            compare(row.background.radius,8)
            verify(row.background.color.a>0)
            const paths = popup.item.paths
            popup.item.readFiles()
            verify(paths === popup.item.paths)
            verify(row === findHovered(popup.item))
        ''')
    if kind=='player':
        if not os.getenv("SAIKOT1_PRIVATE_PLAYER_TEST") or "org.mpris.MediaPlayer2.SaikoT1Test" not in subprocess.check_output(["qdbus6"],text=True):
            raise SystemExit("Use the private test bus and test player")
        # A controlled budget replaces only the shell's screen geometry.
        fixture = path / "Widget.qml"
        fixture.write_text(fixture.read_text().replace("id: root", "id: root\n    property alias testLimit: space.limit", 1))
        test=test.replace('id: screen','''id: screen
    objectName: "org.kde.desktop-CompactApplet"
    property Item plasmoidItem: widget
    property Item expandedFeedback: marker
    Rectangle { id: marker; visible: widget.expanded }
    PanelSpace { id: allocation; panel: null; view: null; player: screen }
''')
        test=test.replace('TEST','''
            // The first free interval can disappear when scaling up under a long track.
            const gap = Qt.rect(241, 0, 178, 52)
            const right = Qt.rect(540, 0, 240, 52)
            compare(allocation.available(960, 26, [gap, right], 245), 166)
            compare(allocation.available(960, 26, [right], 245), 167)
            compare(allocation.available(1536, 26, [Qt.rect(241, 0, 449, 52)], 245), 290)
            compare(allocation.available(960, 26, [Qt.rect(241, 0, 719, 52)], 245), 290)
            // Without a centre panel the current window may extend beyond
            // the midpoint. The next measurement must give the same answer.
            for (const end of [417, 535]) {
                compare(allocation.available(960, 26, [Qt.rect(end,0,780-end,52)], 245, end), 290)
            }
            compare(allocation.available(960, 26, [Qt.rect(0,52,960,488)], 245, 535), 0)
            compare(allocation.available(640, 26, [Qt.rect(380,0,80,52)], 245, 273), 7)
            compare(widget.singleLine("  Тихие\\nоблака\\tнад озером  "), "Тихие облака над озером")
            compare(widget.singleLine("  "), "")
            tryVerify(()=>widget.playing,2500)
            verify(widget.panelWidth > 0)
            widget.expanded=true
            verify(screen.expandedFeedback.visible, "visible before attaching the panel")
            widget.compactRepresentationItem = panel.item
            tryCompare(screen.expandedFeedback, "visible", false)
            const highlight = panel.item.children[0]
            const row = panel.item.children[1]
            const track = row.children[0], transport = row.children[1]
            const cover = track.contentItem.children[0]
            function findCover(parent) {
                if (parent.extent === 76 && parent.pixels) return parent
                for (const child of parent.children) {
                    const match = findCover(child)
                    if (match) return match
                }
                return null
            }
            const album = findCover(popup.item)
            verify(!!album)
            tryVerify(()=>!!cover.source && cover.source === album.source)
            compare(cover.pixels,25)
            compare(album.pixels,95)
            tryCompare(cover.children[0],"status",Image.Ready)
            compare(cover.children[0].sourceSize.width,25)
            const label = track.contentItem.children[1]
            const surface = highlight.children[0]
            tryCompare(surface, "opacity", 1)
            compare(highlight.height, 28)
            compare(surface.height, 26)
            compare(track.leftPadding, 7)
            compare(highlight.width, panel.width)
            verify(!label.truncated)
            compare(transport.width, 28)
            const labelEnd = label.mapToItem(panel, label.width, 0).x
            const playStart = transport.mapToItem(panel, 0, 0).x
            verify(Math.abs(playStart - labelEnd - widget.controlGap) <= 0.5)
            verify(label.width - label.implicitWidth <= 1)
            for (const height of [22, 28, 36, 48]) {
                panel.height = height
                wait(60)
                for (const button of [track, transport]) {
                    const mid = button.mapToItem(panel, button.width / 2, button.height / 2)
                    verify(Math.abs(mid.y - height / 2) <= 0.5)
                }
            }
            track.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Return)
            tryCompare(widget, "expanded", false)
            compare(album.source,"")
            verify(!!cover.source)
            keyClick(Qt.Key_Enter)
            tryCompare(widget, "expanded", true)
            compare(album.source,cover.source)
            keyClick(Qt.Key_Tab)
            tryCompare(transport, "activeFocus", true)
            keyClick(Qt.Key_Return)
            tryVerify(()=>!widget.playing,2000)
            keyClick(Qt.Key_Enter)
            tryVerify(()=>widget.playing,2000)
            verify(widget.expanded)
            for (const limit of [89,88,58,57,28,27,0,27,28,57,58,88,89]) {
                widget.testLimit = limit
                wait(45)
                verify(widget.panelWidth <= limit)
                compare(row.visible, limit >= 28)
                compare(track.visible, limit >= 28)
                compare(transport.visible, limit >= 58)
                compare(label.visible, limit >= 89)
                compare(!!cover.source, limit >= 28)
                if (limit >= 28) verify(track.Accessible.name.length > 0)
                if (limit === 57 && widget.expanded) {
                    verify(track.activeFocus && !transport.activeFocus)
                    keyClick(Qt.Key_Space)
                    tryCompare(widget, "expanded", false)
                    verify(widget.playing)
                    keyClick(Qt.Key_Space)
                    tryCompare(widget, "expanded", true)
                }
                if (limit < 28) {
                    verify(!widget.expanded && !track.activeFocus && !transport.activeFocus)
                    keyClick(Qt.Key_Space)
                    verify(!widget.expanded)
                }
            }
            widget.testLimit = allocation.maximum
            widget.expanded = true
            wait(65)
            verify(track.visible && transport.visible && !label.truncated)
            widget.compactRepresentationItem = null
            tryCompare(screen.expandedFeedback, "visible", true)
            widget.compactRepresentationItem = panel.item
            mouseMove(screen, 400, 40)
            mouseClick(track, 12, 12)
            mouseMove(screen, 400, 40)
            tryVerify(()=>!widget.expanded)
            tryCompare(surface, "opacity", 0)
            mouseMove(track, 12, 12)
            tryVerify(()=>track.hovered && !transport.hovered)
            tryCompare(surface, "opacity", 1)
            mouseClick(track, 12, 12)
            tryVerify(()=>widget.expanded)
            mouseMove(transport, 14, 14)
            tryVerify(()=>!track.hovered && transport.hovered)
            tryCompare(transport.background.children[0], "opacity", 1)
            compare(surface.opacity, 1)
            compare(transport.hint, "")
            const russian = Qt.locale().name.startsWith("ru_")
            compare(transport.Accessible.name, russian ? "Пауза" : "Pause")
            compare(widget.toolTipMainText, russian ? "Пауза" : "Pause")
            compare(widget.toolTipSubText, "")
            mouseClick(transport, 14, 14)
            tryVerify(()=>!widget.playing,2000)
            wait(200)
            verify(widget.expanded)
            verify(widget.showPlayer)
            compare(widget.toolTipMainText, russian ? "Продолжить" : "Resume")
            mouseMove(track, 12, 12)
            tryCompare(widget, "toolTipMainText", widget.title)
            console.log("expanded while paused",widget.expanded)
            widget.expanded=false
            tryVerify(()=>widget.panelWidth===0,16500)
            panel.item.visible = true  // CompactApplet owns outer visibility after expansion.
            verify(!highlight.visible && !row.visible)
            verify(!track.visible && !transport.visible)
            widget.player.PlayPause()
            tryVerify(()=>widget.panelWidth>0 && row.visible && transport.visible,2000)
        ''')
    (path/'tst_Applet.qml').write_text(test)
    env=dict(os.environ,XDG_CONFIG_HOME=dest,XDG_CACHE_HOME=dest+'/cache',QT_QPA_PLATFORM='offscreen',QT_QUICK_BACKEND='software',QT_FORCE_STDERR_LOGGING='1',QT_SCALE_FACTOR='1.25',QT_QPA_PLATFORMTHEME='kde')
    subprocess.run(['/usr/lib/qt6/bin/qmltestrunner','-input',str(path/'tst_Applet.qml')],env=env,timeout=25,check=True)
