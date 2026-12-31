# Screen layouts: trial firmware

Temporary firmware for [issue 8](https://github.com/psol/chaudavant/issues/8). It runs on the
M5Paper v1.1, without the plug, and tries the ring layout. The requirements are in
[specs/ux.md](../../specs/ux.md), the look and the exact behaviour in
[specs/screen_design.md](../../specs/screen_design.md). It reuses the screen and touch code of `screen_speed`, with its
stored calibration, and the gestures of `time_controls`.

- **Ring:** one turn is 12 hours, as on the three-ring dial. Morning slots are inside the line,
  afternoon slots outside, with the same area per hour. A chosen slot is solid. Slots that overlap
  share the thickness. A slot that passes noon crosses the line in one shape.
- **Middle of the ring:** the time while the controller is awake, in the style of the logo name. The logo
  comes back at rest. There is no status bar.
- **Slots:** 3 to 6 names, in time order (`AFF-09`). Touch a name to choose the slot. The times appear only
  under a chosen slot: touch one to change it. The middle of the dial says whether it is the start or the end. The
  chosen look has names on arcs, above and below the ring. Two rejected looks stay in the settings: the same, all below
  the ring; and words in a grid. A chosen name
  has a line as thick as the ring.
- **Week:** one small ring per day. Touch a day to show it.
- **Message:** a band at the bottom appears only when something matters. It announces a change that switches the plug
  at once, with "Annuler" (`SAI-11`), until the change is sent. On waking, it tells about a problem: plug or time server that does
  not answer, with a retry (`AFF-04`), or low battery. Touch anywhere else to ignore it. An unreachable plug cannot be
  ignored, and blocks the screen. Other changes show no message.
- **Sheet:** turn the wheel up to open it, down to close it. The ring moves up and the slot names give way. It
  undoes and redoes one action at a time, and says which one. The shown day follows the action. A new change clears what could be redone,
  and rest clears everything. The sheet also switches the plug, and shows a QR code. On waking, it opens by itself if the plug was
  switched by hand, against the schedule (`AFF-15`).
- **Greyed buttons:** the screen stays in pure black and white. A checkerboard of white pixels makes the grey.
- **Signs:** at rest, the signs of an action disappear, such as the dots under the times. Those of a state stay
  (`AFF-05`).

Press the wheel to open the settings.

| Setting | Choices |
|---|---|
| Slot names | Around the ring, below it, or underlined words |
| Number of slots | 3, 4, 5 or 6 |
| Time control | Three-ring dial, or Curve Dial |
| First slots | Apart, or overlapping at the same angle, morning and evening |
| Delay before sending | None, 5, 10 or 20 s (`SAI-03`) |
| Act on today | Yes (`SAI-09`) or no. |
| Simulated time | 20:30, 7:30 (a slot is running), 8:00 (it has just ended) or 10:00. The clock does not move |
| Plug | Answers, unreachable (`AFF-04`), or switched by hand, against the schedule (`AFF-15`) |
| Controller time | Checked, or not checked for 24 hours (`AFF-04`) |
| Dial pace | Without the action queue, or with it (`SAI-02`) |
| Very quick stroke | Keeps the aimed hour, or is dropped, when the finger lifts before any drawing |
| Battery | 82 %, or 10 %, which counts as low (`NRJ-02`). The real battery is not measured |

The plug is simulated. It holds one day (`EXE-03`), so a choice for a later day is not
sent, only confirmed. Changing the number of slots, the first slots, today or the time restarts the trial. Settings
are lost when the controller restarts.

In the product, pressing the wheel would put the controller to rest. Here, it opens the settings. "Allumer 1 h" switches
the simulated plug on, but the hour never ends, since the clock does not move. The QR code leads to the project site: there is no
web server yet.

Leaving the settings counts as waking the controller: the band or the sheet opens if there is something to say. The first retry
fails and the second succeeds, to show both.

After a change, the plug symbol shows three dots with "Modifié", then "Enregistrement…", then a check mark with
"Enregistré" for 10 seconds (`AFF-12`). It only shows "La prise répond" when the change is for a day the plug does not
hold. The controller never sleeps here. After 2 minutes without a touch, the screen
shows what it would show at rest: the planned day (`AFF-11`) and the logo. Only the wheel wakes it, as on the real controller.

Known defects, found by reading the code:

- With the dial open, touching another time can open the wrong slot, if the first change has just
  reordered the list.
- In the same case, the message of the first change stays until the second dial closes.

The serial log gives each action, the duration of each time change, and for each touch the drawing time and the longest
gap between two samples. A gap over a second is normal on the dial: the finger was lifted.

`make_assets.py` prepares the fonts (Inter and DM Sans, SIL Open Font License, in `third_party/`) and the cat
(`main/cat.c`, under the [logo rules](../../assets/logo/AGENTS.md)).
