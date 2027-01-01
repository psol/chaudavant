# External RTC of the M5Paper: trial firmware

Temporary firmware. How fast does the external RTC (BM8563) of the M5Paper v1.1 drift, switched off and in
deep sleep? The result matters for [issue 16](https://github.com/psol/chaudavant/issues/16) and
[issue 22](https://github.com/psol/chaudavant/issues/22).

The RTC is set once. A computer, itself on a time server, then reads the gap twice: the difference is the
drift. The M5Paper needs no WiFi.

## Sequence

Copy `run.sh`, `trial.py` and `rtc_drift.bin` (from `build-esp32/`) into one folder. The M5Paper is connected
to the computer for each command, and nowhere in between.

1. `bash run.sh start`: flashes, sets the RTC, reads the first gap. Then unplug the cable: the M5Paper
   switches off. The RTC switches it on every 30 minutes, to store in flash the temperature, the battery
   voltage and whether the RTC reports a power loss.
2. After a night or more, plug the cable and run `bash run.sh finish`: drift and records.
3. Optional: run `bash run.sh night` instead of `finish`. It also starts a second part, in deep sleep, with
   the cable plugged. The ESP32 wakes up every 30 minutes to store the same values. Run `finish` after a night.

Everything is written to `results.txt`. A failed command can be run again, except that `start` begins a new
trial. The commands restart the M5Paper: the RTC and the records are not affected.

Only the application is flashed, at `0x10000`: the touch calibration of the other firmwares stays in flash.
