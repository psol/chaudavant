# Day screen trial

Temporary firmware of tickets #34 to #36, for the M5Paper v1.1. It runs the product components: day screen, dial, message band, main loop,
state machine and drivers. The clock and the plug are simulated, and choices are not saved. The
journal is real: it goes to the microSD card, if there is one, and to the `journal` partition.

The clock starts on Wednesday 13 January 2027 at 7:30. The plug always answers, in 2 seconds, or 4 when it
needs a correction.

| Wheel | Effect |
|---|---|
| Down | Unlocks the screen |
| Up | Restarts with the next example: 4, 5, 3, then 2 slots |

Build it as described in the `firmware` skill, and flash `bootloader.bin`, `partition-table.bin` and `day_screen.bin` at the addresses
in `flasher_args.json`. Do not use the full file: it would erase the touch calibration.

The serial log gives each drawing and its time, the hours of all slots at each change, and each journal line. It also gives each
stroke of the finger, one point per line, between `STROKE` and `LIFT`. Host tests can play these `ms,x,y` lines back.
