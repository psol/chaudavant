# Time controls: trial firmware

Temporary firmware for [issue 9](https://github.com/psol/chaudavant/issues/9). It runs on the
M5Paper v1.1, without the plug, and compares gestures that set a time without lifting the finger.
It uses the screen and touch code of `screen_speed`, and its stored calibration.

Turn the wheel to change control: the times go back to 14:00 and 16:00. Press the wheel for the
settings.

1. **Dial under the finger.** Put the finger on a time: the dial opens over the page. Without lifting,
   slow down on the hour, then go out to the minutes. Lift: the dial stays open for
   2 seconds after the last touch, and can be tapped like the fixed one. Touching elsewhere closes it.
   A quick stroke to the edge changes only the minutes. Lifting without moving changes nothing. The
   dial is centred on the finger when the edge of the screen allows it. The top of the page shows
   how long the dial took to appear.
2. **One dial with rings:** hours 0 to 11, hours 12 to 23, then minutes at the edge. Tap a ring, or
   set both in one stroke: turning on the ring changes the hour, pulling straight freezes it and
   leads to the minutes, even across the dial. The current hour and minutes are
   shown in white on black. Tap a time to choose which one the dial sets.
3. **Turn anywhere.** Start on a time, then turn. One turn is one hour. The curvature of the
   stroke counts, not its centre, so a wider circle is more precise. From "Curve Dial: Eyes-Free
   Parameter Entry for GUIs" (schraefel, Smith and Baudisch, CHI 2005). Buttons choose the speed:
   five values for one turn, from 20 to 180 minutes, and "JS", where turning faster also goes
   further. That last idea comes from
   [Circular Scrolling Improved](https://github.com/galundin/circular-scrolling-improved) (Andrew
   Lundin, 2013); its code is not used.
4. **Touch, then wheel.** Tap a time, then move the wheel: one push is 5 minutes. Hold it to repeat:
   after a few steps, it moves by half hours. Tap again, or press the wheel, to finish; the wheel
   then changes control again.

Results, dropped controls and sources: [specs/time_control_trials.md](../../specs/time_control_trials.md).

The value kept is the last one shown. After each gesture, a line gives the change and its duration.
The area is cleaned 300 ms after the finger leaves, or one second on the dial.
