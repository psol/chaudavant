# Plug schedule without a time server: trial firmware

Temporary firmware for [issue 6](https://github.com/psol/chaudavant/issues/6), extended for
[issue 31](https://github.com/psol/chaudavant/issues/31). It runs on the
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

## Last unknowns of the plug

Trials for [issue 31](https://github.com/psol/chaudavant/issues/31). Findings are in
[`specs/hardware.md`](../../specs/hardware.md#shelly-plug-m-gen3). Some of these trials end with
`ÉCHEC`: they show a fault of the plug, not of the trial.

| Command | Question | Duration | Gesture |
|---|---|---|---|
| `night` | All the trials below marked `night`, then `clean` | 2 h 30 | No |
| `timers` | `toggle_after` and jobs (`night`) | 15 min | No |
| `reboot` | Jobs after a restart asked over BLE (`night`) | 6 min | No |
| `dst_days` | Slot of 14:00 around both time changes (`night`) | 12 min | No |
| `spring`, `spring_gap`, `autumn` | The plug crosses the time change alone (`night`) | 10, 36, 70 min | No |
| `wifi_jobs` | Jobs while the WiFi of the plug is on (`night`) | 9 min | No |
| `dst` | `spring_reset`, `spring_late`, `autumn`, `autumn_reset`, then `clean` | 3 h 45 | No |
| `spring_off`, `spring_day` | Switch-off after the change, later slots | 10 min, 2 h 10 | No |
| `spring_net` | Switch-on job that carries its duration | 9 min | No |
| `hidden` | Internal clock of a plug that does not know the time | 6 min | No |
| `presses` | Button outside a slot, during a timer, during a slot | 8 min | Three presses |
| `blind` | Jobs after a power cut | 17 min | One power cut |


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
