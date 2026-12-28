# Quick Look in Dolphin

Select one local file and press **Space**. Press **Space** again or **Esc** to close the preview. The `quickLook` setting in `saiko-t1/desktop.json` takes effect on the next keypress. Both Saiko T1 palettes enable it by default.

| File | Controls |
| --- | --- |
| JPEG, PNG, GIF, WebP, TIFF, BMP, AVIF | Images fit the screen and keep their aspect ratio. GIF previews show the first frame. Format support depends on Qt plugins. |
| MP4, MOV, WebM, MKV, AVI | Videos play muted. Click to pause or resume. Use the left and right arrow keys to seek by five seconds. |
| PDF | Use the arrow keys or Page Up and Page Down to turn pages. |
| UTF-8 text | Scroll with the wheel or Page Up and Page Down. The viewer shows the first 256 KB as plain text. |

Dolphin keeps its default behavior for folders, symbolic links, remote URLs, multiple selections, type-ahead search and renaming. Quick Look applies to the standard DolphinView. Other views, such as column view, handle Space themselves.

## How it works

`preview.install(DATA)` builds a local plugin and standalone viewer under `saiko-t1/preview` in the data directory. It requires a C++20 compiler, pkg-config, Qt6Quick, Qt6Widgets, KF6WindowSystem and KF6 KIO headers. Documents require QtQuick.Pdf, videos require QtMultimedia and images require the corresponding Qt plugins. The interface uses Kirigami.

The Saiko T1 style checks file list focus, the key and your preferences. Only Dolphin loads the bridge to the already loaded `libdolphinprivate.so.6`. The bridge reads the selection through `DolphinView::selectedItems()` and checks `handleSpaceAsNormalKey()`. These exports belong to Dolphin's private ABI. If the library or methods are missing, Dolphin handles the key. An ABI change in a Dolphin update may require a bridge update.

The selected path goes to a child process as a single argument. This uses no clipboard, shell commands or global shortcuts. The viewer validates the file type and local path again. Media decoding runs outside Dolphin.

## Tests

`python3 -B saikot1/preview/test_preview.py` builds the plugin in a temporary directory and runs the viewer offscreen. The video test uses ffmpeg. In a separate KWin session, also test Space with a single selection, behavior after disabling the setting, opening a folder and closing the viewer with each key.
