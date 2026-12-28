# Game Mode after a Plasma restart

When enabled, the [widget](../../../../org.saiko.gaming/contents/ui/GameSession.qml) requests three independent resources. It silences notifications, inhibits automatic sleep and requests the performance power profile. It saves a marker for the current session only after all three requests succeed.

On a Plasma restart within the same session, the widget requests all three again because the old request IDs expired with the D-Bus connection. Turning Game Mode off removes the marker immediately, then releases the widget's own requests. A new login or a change of KWin process clears the marker.

If services are still starting, the widget releases any partial requests and retries after 0.5, 1 and 2 seconds. After the final failure it displays an error and stops retrying automatically.

## CPU placement

In both themes, the user service checks the Saiko T1 hold in Power Profiles and verifies the Plasma owner. The [placement module](../../../gaming/cores.py) reads the available P-core and E-core lists from Linux. If either list is missing, it retains the previous CPU weight policy. Managing the user's own threads requires no additional authorization.

Every second the service checks user processes. It identifies games using Ananicy Game rules, executables in Steam libraries and known names including Fortnite. Game threads use P-cores. Background work, including launcher web processes, indexers and some background.slice services, uses E-cores. The launcher itself, Plasma, the compositor, audio and input services keep unrestricted core selection. The scheduler handles unknown apps. The service respects existing affinity and leaves it unchanged if it excludes all cores of the desired type.

Under cgroup v2, a recognized launcher group with CPU weight below 300 gets a weight of 300. Where separate core placement is available, this applies only while a game runs in that group. The user's background group gets half its previous weight. Weights matter when tasks compete for CPU time. The service leaves applications running.

Before making changes, the service records each thread's allowed cores and start time, plus group weights and inode numbers in the session directory. It restores them when Game Mode is disabled, the theme changes away from Saiko T1 or Plasma loses ownership. New threads can inherit temporary affinity, so disabling the mode triggers a second scan. Manual changes to affinity or weights take precedence. After a crash, systemd retries restoration through ExecStopPost. If a controller or process is unavailable, the rest of the widget still works.

## Optional RTX 4070 Ti profile

Overclocking is off by default. The first line of `$XDG_CONFIG_HOME/saiko-t1/gpu` holds one card's UUID for the local profile. Omitting the second line preserves the previous +30 MHz setting. The optional second line accepts only `30` or `90` as the offset in MHz. The usual path is `~/.config/saiko-t1/gpu`. The UUID stays on the local machine and out of the distribution. To stop authorization prompts, turn off the mode and remove the file.

Only a manual click to enable the mode triggers KDE's Polkit password prompt for [gpu_guard.py](../../../gaming/gpu_guard.py). Canceling leaves basic Game Mode active. Restarting Plasma does not repeat the prompt. Turn the mode off and back on to request authorization again.

The service checks the model, UUID, supported range and an initial core offset of zero. Below 75 °C it requests the selected P0 graphics core offset and verifies the result through NVML. At 80 °C, on sensor loss, shutdown or loss of communication, it removes its own offset. It preserves outside changes and leaves memory, voltage, power limit and fans untouched. Hover over the button to see the current result. A driver or system hang may prevent rollback.

**Overclocking can cause instability or hardware damage.** See [NVIDIA's warning](https://download.nvidia.com/XFree86/Linux-x86_64/550.54.14/README/xconfigoptions.html). Tests of the control logic cannot establish the stability of an individual card.

## Verification

Two isolated KWin sessions at 125% covered Light and Dark. In each session, plasmashell stopped and restarted while Game Mode was enabled, then restarted again after the mode was disabled. The Plasma notification service ran in the test session. Mock D-Bus power and sleep services logged the requests and checked who released them. Power settings in the primary session remained unchanged.

| State | Notifications silenced | Sleep and power profile requests |
|---|---|---|
| Marker from a previous session | No | None |
| After enabling | Yes | Both active |
| After restart | Yes | Both reacquired |
| After disabling | No | Both released |
| After the next restart | No | None |

In Light the profile service rejected one request during recovery. The widget released its partial requests and retried. After recovery exactly one request of each type remained.

The [automated test](../../../tst_game_session.qml) uses mock objects for restarts, session changes and rollback on failure.

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software /usr/lib/qt6/bin/qmltestrunner -input saikot1/tst_game_session.qml
```

The [priority and overclocking tests](../../../test_boost.py) use temporary files and a simulated driver. They cover canceled authorization, late confirmation, sensor loss, overheating and worker crashes.

```sh
python3 -B saikot1/test_boost.py
python3 -B saikot1/test_cores.py
```
