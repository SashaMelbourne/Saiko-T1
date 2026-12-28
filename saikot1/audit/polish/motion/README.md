# Window and shell motion

Both themes ran at 125% and 150% scale with animation factors of 1 and 0. An isolated Plasma session used virtual KWin at 1920 × 1080 and 60 Hz, a real Dolphin window and Qt test widgets. The tests recorded geometry, opacity and the active window during rendering. Distances use logical pixels. Frame rates on a physical monitor depend on the hardware.

## Changes

- [Windows](../../../motion/saikot1scale/contents/code/main.js) reverse an opening animation from the current position when closed early. Stock Scale first made the window fully opaque. The [comparison](scale.csv) covered close requests after 0, 40, 100, 170 and 380 ms, a child dialog, a Qt menu and minimized, hidden and fullscreen windows. Timings are intervals between KWin signals.
- The [dock effect](../../../motion/saikot1minimize/contents/code/main.js) releases both animation components after a second reversal. [Previously](before.csv), three clicks left a minimized window rendering invisibly for another 11 frames in one phase. [Frame measurements](reversal.csv) show rendering now stops after the final frame, and the next restore follows its own curve.
- With motion disabled, windows, the dock, Cachy and the top tray start without an invisible frame. Stock Fading Popups still controls ordinary QMenu windows, with one transitional frame each on show and hide.

The example closes the window after 40 ms at 125%. Stock Scale is above Saiko T1. From left to right, the frames show the last two frames before the request, the first closing frame and the first and third frames after it.

![Closing early with Scale and Saiko T1](close-40.png)

## Results

Across [152 phases and 5,723 frames](shell.csv), single and repeated actions ended with the expected focus. The anchored edges of the menu and tray moved less than 0.001 px. No visible window frame crossed the dock. Minimum clearance from the dock window was 10.19 px during minimization and 14.69 px during restore. The menu stayed 7.6–8 px from the visible dock, including fractional scaling rounding. The tray remained 8 px from the top panel.

`max_delta` is the largest opacity step on a 0–1 scale. `max_invisible_run` counts consecutive zero-opacity frames in one window state. Reopening the tray before it finishes closing creates a new Plasma window. In three runs, the old window faded out over the new one within 1–2 frames. Neither an abrupt jump to full opacity nor a shift of the anchored edge occurred. With animations disabled, the final state appears immediately by design.

[16 switching tests](reload.csv) used a separately installed Python module. They covered palette changes, reapplying the theme, restoring Scale and Glide and removing the new effect directory. Stock Scale loaded when the package was absent. Only one window opening effect was active after each transition.

Run `python3 -B -m unittest -v saikot1.motion.test_motion` from the project root for the offline tests.
