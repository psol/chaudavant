# Day screen trial

Temporary firmware of tickets #34 to #37, for the M5Paper v1.1. It runs the product components: day screen, dial, message band, sheet, main loop,
state machine and drivers. The clock and the plug are simulated, and choices are not saved. The
journal is real: it goes to the microSD card, if there is one, and to the `journal` partition.

The clock starts on Wednesday 13 January 2027 at 7:30. The plug follows its tasks. It answers in 2 seconds, or 4 when it
needs a correction.

| Wheel | Effect |
|---|---|
| Up | Unlocks the screen, then opens the sheet |
| Down | Unlocks the screen, then closes the sheet |

| Serial command | Effect |
|---|---|
| `example 1` to `example 4` | Restarts with 4, 5, 3 or 2 slots |
| `button` | Presses the button of the plug. Lock the screen before, then unlock it: the sheet opens by itself |
| `plug out`, `plug in` | The plug stops answering, or answers again |

Build it as described in the `firmware` skill, and flash `bootloader.bin`, `partition-table.bin` and `day_screen.bin` at the addresses
in `flasher_args.json`. Do not use the full file: it would erase the touch calibration.

The serial log gives each drawing and its time, the hours of all slots at each change, and each journal line. It also gives each
stroke of the finger, one point per line, between `STROKE` and `LIFT`. Host tests can play these `ms,x,y` lines back.
