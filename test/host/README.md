# Host tests

They run on a computer or on GitHub, without ESP-IDF or hardware. What to test, and why, is in
[`specs/testing.md`](../../specs/testing.md#tests-sur-lhôte). This page says how to use the tools.

```sh
cmake -S test/host -B build-host
cmake --build build-host
ctest --test-dir build-host --output-on-failure

build-host/test_sim_plug                               # One test program.
cmake --build build-host --target update_references    # Replace the reference screens.
```

## Add a test

Declare it in `CMakeLists.txt`, with the product code it checks:

```cmake
add_host_test(test_slots
    SOURCES test_slots.c ${root}/components/slots/slots.c
    INCLUDES ${root}/components/slots/include)
```

The program is linked with Unity and with the tools below. Its name for a requirement is `test_PLG_01_…`: remove the
requirement from `tools/not_yet_tested.txt` at the same time.

## Tools

Each header in `support/` starts with an example.

| Header | Use |
|---|---|
| `sim_clock.h` | Simulated time, and the time in Paris as a reference for time change tests |
| `sim_plug.h` | Simulated plug and its failures: unreachable, link cut, power cut, button, drift |
| `sim_screen.h` | Simulated screen, as slow as you want |
| `reference.h` | Compare an image with `references/<name>.png` |
| `scenario.h` | Replay gestures and finger strokes, with checks and failures in between |
| `random_runs.h` | Repeat a test with random draws, and replay the one that fails |

Complete examples are in `examples/`. They also test the tools.

- `test_tools.c`: a short example of each tool.
- `test_sim_plug.c`: the failures of the plug, and a random series.
- `test_plug_trials.c`, `test_plug_revision.c`: the trials made on the real plug, with the results it gave.
- `test_screen_layouts.c`: a whole firmware, with simulated screen, touch, wheel and clock. Remove it, with its
  references, once the product has its own screens.

## When a test fails

- **Reference screen:** `build-host/differences/` holds the expected image, the actual one and their difference: added
  pixels in blue, removed pixels in red, in an orange frame. On GitHub, download `differences` from the page of the run. Read
  [what to do then](../../specs/testing.md#les-écrans-de-référence) before replacing a reference.
- **Random draw:** the message gives its number. `RANDOM_SEED=42 build-host/test_sim_plug` replays it alone, and
  `RANDOM_RUNS=20000` tries more of them.

## Limits of the simulated plug

It knows the methods listed at the end of `support/sim_plug.c`, and refuses the others. Its only time zones are
Europe/Paris and none. Where no trial tells what the real plug does, the code says « supposé »: do not base a decision on it.
Mostly:

- after it has missed its jobs because of summer time, the plug works again the next day;
- a job between 2:00 and 3:00 runs twice when winter time starts;
- a range after a comma, as in `1,3-5`, runs on the days it names: the real plug accepts it, but nobody saw it run.
