# Plug exchange trial

Temporary firmware of tickets #18 and #19, for the Metro ESP32-S3 or the M5Paper, and a real Shelly Plug M Gen3 in firmware 1.8.99. It runs the product
components: main loop, state machine, plug exchange, Bluetooth link, clock and console commands. The M5Paper also runs its
screen, touch, wheel and journal. The Metro has none of them: the console replaces touch and the wheel. Choices are kept in flash, in the format of the product.

Plug no heater during the trial: the firmware switches the plug on.

| Command | Effect |
|---|---|
| `wifi` | Product command: home network, only used to read the time |
| `plug setup` | Product command: puts a plug into service, or replaces it |
| `plug wifi on`, `plug wifi off` | Product command: WiFi of the plug, 30 minutes at most |
| `slots` | Product command: lists the slots. `slots add 14:00 15:30` and `slots rename 2` then ask for the name. `slots remove 2` |
| `plan 9:00-10:15 11:00-12:00.` | Replaces the slots and restarts. Active every day, or never with a final dot |
| `wheel up`, `wheel down` | Turns the wheel. The first turn only wakes the screen, the next one opens the sheet |
| `press on`, `off`, `back`, `retry`, `lock` | Presses a button of the sheet, which must be open |
| `slot 0` | Taps the first slot. The sheet must be closed |
| `shift 300` | Moves the controller clock 300 seconds ahead |
| `trace on` | Shows each message exchanged with the plug, on the Metro only |
| `clock`, `restart` | Time and free memory, restart |

The serial log gives each journal line, as the product would write it on the microSD card.

Build it for `esp32s3` (Metro) or `esp32` (M5Paper) as described in the `firmware` skill, and flash `bootloader.bin`, `partition-table.bin` and `plug_exchange.bin` at
the addresses in `flasher_args.json`. On the M5Paper, the application is not at the usual address. Do not use the full file: it would erase the WiFi network, and the touch calibration of the M5Paper.

`trial.py`, on the Mac, runs the sequence: first `setup`, then `auto`, with `caffeinate -i` to keep the Mac awake. Two checks remain, by
hand: a press on the button of the plug during a slot, then a power cut, each followed by `restart`. At the end, `plan 9:00-10:00. 11:00-12:00.`
leaves the plug with no task.

If the board goes silent after `restart`, its USB link may be stuck while the firmware still runs: press RESET. The first line then gives the
last contact with the plug.

## State kept in flash

`STATE` says at each start whether the state was read, missing or unreadable. `SAVED` gives the time of each save and the number of slots, then the
free memory. After `trial.py setup`, `trial.py state` checks the `slots` command, its refusals, and the state after 20 abrupt resets just after
a change: the list must be the old one or the new one. The reset stops the processor in the middle of a write, but the flash keeps its
power, unlike with an empty battery.

`spoil` damages the saved state, and nothing else in flash. `trial.py lost` uses it: the example slots come back, the plug is no longer in service, and
putting it into service again ends the problem. The screen does not show it yet.

## Memory of the M5Paper

On the M5Paper, the question is whether Bluetooth, WiFi and the screen fit together in internal memory. The page being drawn is in internal
memory, the copy of what the screen shows is in external memory. The settings that make everything fit are in `sdkconfig.defaults.esp32`. Unplug the Metro first: two controllers must not drive the same plug.
Run `trial.py setup`, then `trial.py paper`.

| Line | Meaning |
|---|---|
| `SPEED` | The same work with a page in internal, then in external memory |
| `MEMORY` | Internal memory free now, largest block, and the lowest since the start |
| `MEMORY REFUSED` | An allocation failed. An attempt in internal memory may then succeed elsewhere |
| `SHOW` | Time to send the image, and time from the gesture to the image being ready |

The results are in `specs/hardware.md`.

## Web server on the M5Paper

This measures whether the controller can open its own network and serve a page while Bluetooth talks to the plug, as entry from a browser would
need (issue 30).

| Command | What runs |
|---|---|
| `web` | The normal program and the web server |
| `web alone` | Restarts with only the web server and Bluetooth, then restarts normally |

When `WEB READY` appears, join the network `Chaudavant-essai`, password `essai-web`, and open `http://192.168.4.1` in a new tab. Keep the screen
on until the page says it has finished, in about two minutes. A phone may go back to the home network on its own, as this one has no internet access.
The page tests the server by itself and sends its result, shown as `WEB RESULT`.
