# Glass in Saiko T1 Dark and Light

Each window has a single base surface. KWin blurs what shows through it. Dark places `#202020` at 68% opacity over the blur. Light uses `#F5F5F5` at 72%. Fields and buttons change only their own backgrounds. Enabled text keeps its color and opacity.

Standard nested controls add 3% to 6% white or black. Selection and hover share one layer. In a window using KDE’s standard palette, tabs, the sidebar, the table and the status bar let the underlying glass show through. An additional layer keeps filenames readable by adjusting opacity to the wallpaper’s brightness. Drop-down menus inside the window cover the text beneath them. Documents and areas with custom palettes retain their own backgrounds.

## Coverage

| Surface | Behavior |
|---|---|
| Open, Save and folder selection dialogs, including the KDE portal | The toolbar, path, list, table headings and spaces between rows share one background. The filename and file type fields have translucent backgrounds. |
| Application settings in KPageDialog | List and tree navigation and standard forms share the glass surface. Custom editors and previews keep their own backgrounds. |
| Qt Widgets menus, lists and tooltips | With Union, Saiko T1 sends KWin a region that follows the rounded outline of each separate window. The corner radius is 14 px. Menus and the standard date picker use 75% opacity in Dark and 78% in Light. Tooltips use 70% and 74% respectively. |
| KRunner and Cachy search, clipboard and quick reply | The standard Plasma field background uses 21% opacity in Dark and 18% in Light to maintain placeholder contrast in multiline fields. Hover changes the fill by 1.6%. Focus adds a 1 px outline. |
| System Settings and KDE modules | The heading, navigation, form and monitor diagram background in Display Configuration share one glass surface. When the page reloads, the style accounts for Kirigami palette changes. Buttons, checkboxes, sliders, lists and numeric inputs have distinct states. |
| GTK 3 and 4 popovers, menus and headers | In KDE-managed Breeze profiles, the popover arrow and body have the same fill. Buttons, fields and lists inside the popover add their own subtle layers. Popover opacity is 90% in Dark and 92% in Light. The CSS requests no additional blur from KWin. |

## Verification

The screenshots come from separate KWin Wayland sessions with two virtual outputs at 125% scale, Plasma 6.8.4 and Qt 6.12.1. A separate test switched from Display Configuration to Night Light and back. [Compare the themes in the UI kit](../../Saiko-T1-UI-Kit.html#windows).

| Screen | Dark | Light |
|---|---|---|
| Display Configuration | [Screenshot](../kit/examples/display-dark.png) | [Screenshot](../kit/examples/display-light.png) |
| Icons | [Screenshot](../kit/examples/system-dark.png) | [Screenshot](../kit/examples/system-light.png) |
| Open File | [Screenshot](../kit/examples/open-dark.png) | [Screenshot](../kit/examples/open-light.png) |
| Open File on a contrasting background | [White background](evidence/open-dark.png) | [Black background](evidence/open-light.png) |
| Fonts | [Screenshot](../kit/examples/fonts-dark.png) | [Screenshot](../kit/examples/fonts-light.png) |

Text contrast checks used solid white behind Dark and solid black behind Light. For each area, the measurement used the most common background color and fully covered pixels within the letters. The results apply to the tested components. The target contrast ratio for normal enabled text is at least 4.5 to 1.

| State | Dark | Light |
|---|---:|---:|
| Normal text and section headings | 5.02 | 7.60 |
| Selected settings row, OpenGL | 6.72 | 6.85 |
| Same row, software rendering | 4.73 | 5.58 |
| Quick Settings button and Fonts page list, OpenGL | 7.50 | 7.60 |
| Selected file, window buffer | 4.80 | 6.08 |
| Places in the Open dialog | 4.67 | 5.39 |
| Filename and Name column heading | 5.02 | 7.60 |
| Disabled Apply action | 3.52 | 5.18 |

The Places tests used lists of 7 and 23 locations. At 125% scale, standard rows were spaced 45 physical pixels apart in both themes. Additional checks covered sorting, file selection, an empty folder, view switching, and opening and saving through the KDE portal.

An embedded menu keeps a dense background where it covers form text. KWin blurs only what lies behind the window. Notifications, the calendar and Alt+Tab use their own Plasma surfaces. Images, editor content, applications with custom rendering and terminal profiles retain their colors.
