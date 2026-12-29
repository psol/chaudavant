# Screen layouts: trial firmware

Temporary firmware for [issue 8](https://github.com/psol/chaudavant/issues/8). It runs on the
M5Paper v1.1, without the plug, and tries the ring layout. The requirements are in
[specs/ux.md](../../specs/ux.md), the look and the exact behaviour in
[specs/screen_design.md](../../specs/screen_design.md). It reuses the screen and touch code of `screen_speed`, with its
stored calibration, and the gestures of `time_controls`.

- **Ring:** one turn is 12 hours, as on the three-ring dial. Morning slots are inside the line,
  afternoon slots outside, with the same area per hour. A chosen slot is solid. Slots that overlap
  share the thickness. A slot that passes noon crosses the line in one shape.
- **List:** in time order (`AFF-09`). Touch a name to choose the slot, or a time to change it. The new
  time is shown in the middle of the ring.
- **Week:** one small ring per day. Touch a day to show it.
- **Message:** a band at the bottom confirms a new time for 5 seconds and offers to undo it (`AFF-08`).

Press the wheel to open the settings.

| Setting | Choices |
|---|---|
| Choosing a slot | Circle the chosen ones, or strike out the others |
| Time control | Three-ring dial, or Curve Dial |
| First slots | Apart, or overlapping at the same angle, morning and evening |
| Delay before sending | None, 5, 10 or 20 s (`SAI-03`) |
| Act on today | Yes (`HYP-11`) or no (`HYP-12`). With yes, a running slot is protected (`HYP-09`) |
| Simulated time | 20:30, 10:00, or 8:30. The clock does not move |
| Plug | Answers, or does not (`AFF-04`) |

The plug is simulated. It holds one day (`EXE-03`), so a choice for a later day applies at once,
without the delay. Changing the first slots, today or the time restarts the trial. Settings are lost
when the controller restarts.

The cat follows the choices on the screen, since there is no plug to read.

Known defects, found by reading the code:

- With the dial open, touching another time can open the wrong slot, if the first change has just
  reordered the list.
- In the same case, the message of the first change stays until the second dial closes.

The serial log gives each action, and the duration of each time change.

`make_assets.py` prepares the fonts (Inter, SIL Open Font License, in `third_party/inter`) and the cat
(`main/cat.c`, under the [logo rules](../../assets/logo/AGENTS.md)).
