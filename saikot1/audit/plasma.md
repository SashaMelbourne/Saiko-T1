# Saiko T1 in Plasma Shell

> Baseline before 1.4. See the [summary](README.md) for subsequent results.

This review covered Plasma and KWin 6.8.4, KSvg 6.33 and the built theme. We inspected SVG and QML, including resources embedded in installed modules. We kept user windows and notifications closed. The findings below distinguish code differences from possible visual effects.

After decompression, 31 of 122 SVGs in `saiko-t1-dock/` differed from `/usr/share/plasma/desktoptheme/default/`. All Breeze files were present. In `widgets/`, 21 of 43 files had changed. The others inherit settings including system colors. Matching Breeze can be intentional.

QML paths below are relative to `/usr/lib/qt6/qml/org/kde/`. The notation `applet/File.qml` identifies an embedded resource in `/usr/lib/qt6/plugins/plasma/applets/org.kde.plasma.<applet>.so`.

## Priority findings

| Area | Evidence and possible impact | Recommendation |
| --- | --- | --- |
| Dock download progress | `taskmanager/Task.qml:533` enables an indicator when progress is available. `TaskProgressOverlay.qml:41–42` looks for `progress` and then `hover` in `widgets/tasks`. The template lacks both sets. `normal-hover` covers another state. The [KSvg probe](progress.qml) produced an empty layer at 0%, 50% and 100% progress at all four scales (100%, 125%, 150% and 200%). The `focus` control sample displayed an indicator. | Add `progress` and a neutral fallback `hover` to `saikot1/templates/tasks.svg.in`. Test 0%, 50% and 100% independently of the active app marker. |
| Volume, brightness and progress meters | `plasma/workspace/osd/OsdItem.qml:77` uses `plasma/components/ProgressBar.qml:44–45`. Both `widgets/bar_meter_*` centers use `Highlight` at 50% opacity. Blending #363636 over #202020 gives about #2b2b2b, which can disappear against a dark track. The volume menu slider already uses the accent through `widgets/slider`. | Use `ColorScheme-TooltipFocus` on the filled portion of both meters. Check contrast against the empty track. Preserve neutral row selection and the separate overload warning. |
| Notification history and lists | `notifications/FullRepresentation.qml:340–342` and `plasma/components/private/DefaultListItemBackground.qml:18–27` use `widgets/listitem`. Its `hover/pressed` center uses 20/40% of `ViewFocus`. The launcher uses `widgets/viewitem` with white at 8.5/13.5%, which can make highlights look inconsistent. | Align fills and radii in `saikot1/render_frames.py`. Check hover, press, keyboard focus and grouped notifications. |

## Further checks

- **Notification banners** draw their background and content separately. `notifications/DelegatePopup.qml:55–97` has a 2 px timer bar and a 4 px critical marker. The timer depends on settings and selection color. Test sample notifications and retain the critical marker.
- **Window overview** uses a 6 px selection border in `kwin/private/effects/WindowHeapDelegate.qml:174–181`. Labels have separate rectangles. The frame can blend into dark windows. Editing `viewitem` leaves its geometry unchanged. Changing it needs a separate KWin effect. Alt+Tab already uses `widgets/viewitem` in `/usr/share/kwin/tabbox/thumbnail_grid/contents/ui/main.qml:195`.
- **Panels and widgets** use generated panel backgrounds for the default and transparent variants in `saikot1/build.py`. The `solid/` and `opaque/` directories have their own files. Both `translucent/widgets/background` and `solid/widgets/background` match Breeze. Test switching from floating to opaque panels and inspect desktop widgets. Generate variants from shared geometry and keep opaque surfaces where required.
- **Calendar and system icons** need a fallback color check. `plasma/workspace/calendar/DayDelegate.qml:202–218` uses gray selection for events without a color. All 66 SVGs in `icons/` match Breeze. Both `icons/osd` and `icons/notification` use `ButtonFocus`. Identify the actual icon selected with Saiko T1 installed. Preserve calendar and warning colors.

## Existing coverage

Dialog and tooltip backgrounds are generated for all four variants. KRunner uses Plasma search and Milou in the embedded `RunCommand.qml:135,361`. The highlight comes from `milou/ResultsView.qml:32` and the themed divider from `milou/ResultDelegate.qml:132`. Check long results and focus at 125%. QML still defines some buttons, icons and spacing.

At this point `org.saiko.t1.dark/contents/` contained only `defaults`. Splash, lock, logout, panel editing and activities retained the system layouts from `/usr/share/plasma/look-and-feel/org.kde.breeze.desktop/contents/splash/` and `/usr/share/plasma/shells/org.kde.plasma.desktop/contents/`. Some elements inherit the palette and button styling. Use a separate test session and preserve system files and unlock logic.
