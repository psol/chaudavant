# Clock of the controller: trial firmware

Temporary firmware for [issue 16](https://github.com/psol/chaudavant/issues/16). It checks on the board what the host cannot
see: WiFi, time server, external RTC and the USB console. It runs the components of the product, on the Metro and on the
M5Paper. The plug is not used.

| Command | Effect |
|---|---|
| `wifi` | Asks for the network and its password, saves them, then reads the time |
| `read` | Reads the time server |
| `clock` | Prints the Unix time, the local time, and whether it is known and verified |
| `shift <seconds>` | Puts the clock wrong, external RTC included |
| `sleep <seconds>` | Deep sleep, then restart |

`trial.py`, on the Mac, does most of the sequence: `wifi` opens a console to type the password, `auto` runs steps 4 and 5, `read` step 6.
It writes what the board prints to `journal.log`, never what is typed.

## Sequence

1. `wifi`, with a wrong password of 8 characters or more: refused, and the reason is given.
2. `wifi`, with the right one: the time is read. The password must not appear in the serial log (`SEC-03`).
3. Restart the board: the network is still known, `read` works without typing it again.
4. `shift 300`, then `read`: the correction is -300 seconds, within two seconds.
5. M5Paper only: `shift 300`, `sleep 60`, then `clock` still shows the wrong time, 300 seconds ahead. `read`, `sleep 60`, then
   `clock`: the time is right, within 2 seconds of the Mac. So the external RTC is read and set.
6. Turn off the WiFi of the house, or move away: `read` fails within 25 seconds, and `clock` does not change.

The Metro has no external RTC: it keeps the time in deep sleep, but not after a power cut.

On the M5Paper, install the app only, at `0x10000`: the touch calibration stays in flash. The network name and the password also
stay there, unencrypted.
