# Screen speed: trial firmware

Temporary firmware for [issue 7](https://github.com/psol/chaudavant/issues/7). It runs on the
M5Paper v1.1, without the plug, and talks to the screen controller (IT8951) directly, so that no
library adds its own waits.

## Automatic measurements

`MESURE` starts them. They take about one minute and print to the serial port:

- `TRANSFER`: sending the image to the controller, at three SPI speeds.
- `REFRESH`: from the command to the end announced by the controller, per mode and zone size.
- `PAIR`, `MANY`: a drawing started while others are still running. Each bit of `engines` is one
  drawing engine of the controller.

Opening the serial port may restart the board.

## Trial with the finger

At the first start, touch the centre of four crosses to calibrate the touch screen. The result is
kept in flash; `CALER` starts again. A frame then follows the finger, centred on it. The first
five buttons choose the mode.

- `ATTEND` / `CUMULE`: wait for the end of a drawing, or start one elsewhere in the meantime.
- `FORCE`, third choice of the same button: start a drawing even where another one is running.
  The controller accepts it, but the result on the screen is not known.
- `NET GC` / `NET GL` / `NET 0`: 300 ms after the finger leaves, redraw the area in GC16, in GL16
  or not at all, to remove the traces.
- `TRACES`: 40 drawings per mode, then erased, to compare what remains.
- `GRIS`: 16 greys requested in each mode.
- `VIDER`: full cleaning.
- `MESURE`: the automatic measurements.

After each drag, the header gives the number of images, the image rate, the delay between reading
the finger and the end of the drawing (`RETARD`), and the time between two readings of the finger
(`DOIGT`). A `DRAG` line on the serial port gives more detail.

The firmware shows modes 6 and 7 by number, because sources disagree on their names.

The results are in [`specs/hardware.md`](../../specs/hardware.md).
