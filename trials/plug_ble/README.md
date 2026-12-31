# Plug over BLE: trial firmware

Temporary firmware for [issue 5](https://github.com/psol/chaudavant/issues/5), extended for
[issue 25](https://github.com/psol/chaudavant/issues/25). It runs on the
Metro and is driven by its serial console. Type `help` for the commands. In parameters, write
JSON with single quotes: `rpc Switch.Set {'id':0,'on':true}`.

BLE 5 is disabled at build time, because the M5Paper stops at BLE 4.2. The same code also builds
for the M5Paper (`esp32`).

Plug no heater during the trial: the firmware switches the plug on.

**Protected plug:** the plug chosen during the trials of issue 5 is kept in the flash of the Metro. The
firmware shows it as `PROTÉGÉE` and refuses to connect to it. If the Metro was erased, the firmware
warns at start: check the address by hand.

## Sequence for a plug in 1.8.99

1. **Identify.** `scan` lists the plugs without connecting. `target <address>` chooses one. Then
   `connect open`, `rpc Shelly.GetDeviceInfo`. Note `ver` and `provision`.
2. **Point 1.** `leave`, then `cycle 5 14`: one connection every 5 minutes, for more than an hour after the
   plug started. Each line gives the uptime of the plug.
3. **Point 2.** Cut the power of the plug, restore it, wait 20 minutes, then `cycle 0 1`.
4. **Point 4.** `connect open`, `join`, `cycle 0 1`, `connect open`, `leave`, `cycle 0 1`.
5. **Point 5.** Reset the plug to factory settings, then steps 1 and 2.

## Sequence for a plug in 2.x

The plug must join a network once, or it closes BLE control 15 minutes after it starts. Findings are in
[`specs/hardware.md`](../../specs/hardware.md#prise-livrée-en-firmware-2x).

1. **Start the plug,** then within 15 minutes: `scan`, `target <address>`, `connect open`, `pair`, `join`.
2. **Wait about 5 minutes,** until `http Shelly.GetDeviceInfo` gives `"provision":"complete"`.
3. **Reopen BLE, then close WiFi:** `http BLE.SetConfig {'config':{'rpc':{'enable':true}}}`, `disconnect`,
   `connect`, `leave`, `disconnect`.
4. **Check:** `cycle 0 3 paired`, then `watch 5`, see below.
5. **Unknown client, last:** `stop`, `forget`, `stranger`. The plug then keeps a pairing that the Metro has lost: reset the
   plug, or delete the pairing within 15 minutes of a start, with `connect stranger`, `rpc BLE.ListPairedDevices` and
   `rpc BLE.DeletePairedDevice {'addr':'<address>'}`.

`stranger` changes the address of the Metro, so no second board is needed.

## Long trial

After `pair` and `leave`, `watch 5` runs one session every 5 minutes: the paired client switches the plug
on for 2 seconds. It covers points 1 and 2: cut the power
of the plug during the trial, the uptime in the readings shows it. After a failure, the Metro looks
whether the plug still advertises and whether it says it is locked, then tries once more.

No unknown client runs during `watch`. It shares the bonds of the Metro, and can make it lose its own:
use `stranger` at the end of a trial only.

- **The Mac is optional.** The Metro can stay on it, or run on a USB charger: `watch` resumes alone after a restart.
- **Read it over the WiFi of the house,** with the network saved by the `wifi` command of
  [`plug_schedule`](../plug_schedule): `curl http://chaudavant-banc.local/` for a summary, `/records`
  for all the readings. Without WiFi, `records` prints them on the console.
- **`stop`** ends the trial. The readings stay in flash until the next `watch`.
