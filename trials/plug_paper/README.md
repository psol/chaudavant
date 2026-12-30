# Plug over BLE from the M5Paper: trial firmware

Temporary firmware for [issue 11](https://github.com/psol/chaudavant/issues/11). The plug was tested from
the Metro and what it reports can be trusted, so this trial does not test the plug again. It checks that
the same BLE code works from the M5Paper: do the calls pass, and does the plug act on them?

It reuses the BLE link of [`plug_ble`](../plug_ble) and the screen code of `screen_speed`.

Plug a lamp, no heater: the firmware switches the plug on. It also replaces the jobs of the plug, and
moves its time during the trial. It erases the jobs, switches the plug off and restores the time at the end.

## Sequence

1. Press the wheel. The M5Paper looks for the nearest plug and switches it on.
2. If the lamp is on, press the wheel. If not, turn it. Nothing else to do.
3. The rest is automatic, in about 45 minutes. The result is on the screen and on the serial port.

The M5Paper is in deep sleep between two sessions, so each one starts with a restart and a new connection,
as in the product:

- 10 times: switch on, read back, switch off, read back.
- Send 20 jobs, the maximum, read them all back and compare. Then observe 3 slots, before and after each
  change. The plug must report that a job switched it (`loopback`).
- Move a slot and delete another, read back and observe.
- Sleep for 30 minutes, as between two periodic wake-ups (`EXE-04`). The plug switches on alone meanwhile.
- Clean.

The log also gives the time awake and the free memory of each session, and the signal strength at the start.

Do not open or close the serial port during the trial: that may restart the M5Paper. An unexpected restart
is reported as a failure. The result of the last trial stays in flash and is printed at start.
