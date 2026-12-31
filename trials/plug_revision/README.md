# Schedule revision and timespec of the plug: trial firmware

Temporary firmware for [issue 22](https://github.com/psol/chaudavant/issues/22). It runs on the M5Paper, over
Bluetooth, and asks the plug in firmware 1.8.99:

- Does the revision of the schedule (`rev` in `Schedule.List`, `schedule_rev` in `Sys.GetStatus`) grow at each
  change, and only then? Does it survive a reboot and a power cut?
- Which ways of writing a list of days does it accept, and do they skip the missing day? It refuses `1-14,16-31`.
- Is the year field, `2026-2199`, accepted? Does it block a job when the plug does not know the time, since its
  internal clock restarts in December 2025?

Plug nothing into the plug: a job switches it on for 5 seconds, several times. The firmware stops without
changing anything if the plug has another version or already holds jobs.

## Sequence

1. Press the wheel of the M5Paper. It changes the schedule and reads the revision after each change.
2. When the screen asks for it, press the button of the plug once.
3. When the screen asks for it, unplug the plug, wait 5 seconds and plug it back.
4. The rest is automatic, in about 7 minutes. The firmware sets the time of the plug to several dates, reboots
   it, then erases the jobs and gives the time back.

All jobs are due every minute. Each one writes its own key in the storage of the plug (KVS), so jobs of the same
minute do not hide each other. One of them has no restriction: without its key, an observation proves nothing.

The report is on the serial port. It is kept in flash and printed again at each start.

## Build

With several plugs around, give the Bluetooth address of the only one to use. The others are never contacted:

```sh
idf.py -B build-esp32 -D SDKCONFIG=build-esp32/sdkconfig -D IDF_TARGET=esp32 -D PLUG_ADDRESS=0x<address> build
```

Add `-D AUTO_START=1` to start at once and skip the steps done by hand, with the revision tests.
