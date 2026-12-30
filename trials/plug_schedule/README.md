# Plug schedule without a time server: trial firmware

Temporary firmware for [issue 6](https://github.com/psol/chaudavant/issues/6). It runs on the
Metro and is driven by its serial console. The BLE link is the one of [`plug_ble`](../plug_ble).

Plug a lamp, no heater: the firmware switches the plug on. It also replaces the jobs, the time and
the time zone of the plug.

The plug is seen through short BLE sessions, just before and just after each expected change. It is
alone in between. So a change is known within about 20 seconds, for the 60 seconds of `EXE-02`.

## Sequence

1. **Start.** `scan`, then `clock <Unix seconds>` with the time of the Mac. The Metro has no other
   source of time. `help` lists the commands.
2. **`quick`,** about 25 minutes, no gesture. The time of the plug is moved to simulate midnight and
   the following days. It ends with `clean`.
   - `exec`: 20 jobs, 3 slots observed (criteria 1 and 4).
   - `replace`: the previous schedule no longer runs (`EXE-03`).
   - `midnight`: no cut between two slots (`PLG-03`).
   - `repeat`: the same day three times, sent once (criterion 5, simulated days).
3. **`outage`,** about 6 minutes: cut the power of the plug when asked (criterion 3).
4. **`button`,** about 3 minutes: press the button of the plug when asked (criterion 3).
5. **`dated`** and **`partial`,** about 6 and 13 minutes, no gesture, for
   [issue 22](https://github.com/psol/chaudavant/issues/22): jobs with a date, then tomorrow changed
   job by job while a slot of today runs. Run `clean` afterwards.
6. **`long 24`** or more, at the real time: drift, with a single time setting (criterion 2). With
   `long 72`, it also covers three real days (criterion 5).
7. **`clean`.**

`journal` prints the last 400 lines again, `stop` ends the trial.

## Long trial without the Mac

`long` survives a restart of the Metro: its readings are in flash, and the Metro takes the time of
the plug when it starts. So, once `long` has started, move the Metro to a USB charger near the plug.

Opening the serial port may restart the Metro. That is harmless for `long`, not for other trials.

### Follow it over WiFi

Optional. The Metro joins the WiFi of the house, serves read-only pages and takes the time of a time
server, so the drift it gives is exact.

- **Set up, once:** `wifi <network name>`, then type the password, which is not echoed. Restart the
  Metro. `wifi` alone gives the address.
- **Read:** `curl http://chaudavant-banc.local/` for the current state, `/records` for the readings
  of the long trial, `/journal` for the last lines.

The name and the password stay in the flash of the Metro, unencrypted.

### At the end

- **With WiFi:** read `/records`. The last exact gap minus the one of the start gives the drift.
- **Without:** with the Metro back on the Mac, `records`, then `stop`, `scan`,
  `clock <Unix seconds>`, `gap`. The drift is this gap minus the one of the start.

Then `clean`, by the console.
