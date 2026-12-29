# Plug over BLE: trial firmware

Temporary firmware for [issue 5](https://github.com/psol/chaudavant/issues/5). It runs on the
Metro and is driven by its serial console. Type `help` for the commands. In parameters, write
JSON with single quotes: `rpc Switch.Set {'id':0,'on':true}`.

BLE 5 is disabled at build time, because the M5Paper stops at BLE 4.2. The same code also builds
for the M5Paper (`esp32`).

Plug no heater during the trial: the firmware switches the plug on.

## Sequence

1. **Identify.** `scan`, `connect open`, `rpc Shelly.GetDeviceInfo`. Note `ver` and `provision`.
   Before version 2.0.0 there is no pairing: skip step 2, `stranger` and `paired`.
2. **Pair, without any network.** `pair`, `rpc BLE.ListPairedDevices`, `leave`.
3. **Point 1.** `cycle 5 14 paired`: one connection every 5 minutes, for more than an hour after the
   plug started. Each line gives the uptime of the plug.
4. **If step 3 fails.** Power-cycle the plug, then `connect open`, `join`, `pair`, `leave` and
   step 3 again. If the plug closed BLE, use `http BLE.SetConfig {'config':{'rpc':{'enable':true}}}`
   and `http BLE.StartPairing` before `leave`.
5. **Point 2.** Cut the power of the plug, restore it, wait 20 minutes, then `cycle 0 1 paired`.
6. **Point 3.** `stranger`, more than 20 minutes after the power cut, then `cycle 0 1 paired` to check
   that the real pairing still works.
7. **Point 4.** `connect`, `join`, `cycle 0 1 paired`, `connect`, `leave`, `cycle 0 1 paired`.
8. **Point 5.** Reset the plug to factory settings, then `forget` and steps 2 and 3.

`stranger` changes the address of the Metro, so no second board is needed.
