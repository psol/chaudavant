![chaudavant: /ʃo.da.vɑ̃/](assets/logo/chaudavant-horizontal.svg)

A one-click scheduler for a Shelly smart plug, for people whose mornings are never quite
the same.

**Status:** early development.

## Why

This project was born from the frustration of not finding "the" ready-made solution.

In the morning, I need an electric heater to run for a short while to warm the bathroom.
But _when_ is "morning"? Working from home, I start later. Going to the office, I start
earlier. Then there are weekends and days off.

Commercial plug timers assume a more orderly life: program the timer carefully, once.
You can change the program but it's a lot of buttons to push. Not something I would
want to do every night. I tried the most basic, easy-to-program one I could find.
It worked, but it still wasn't fun.

## The idea

Store the usual start times once. In the evening, pick the one for tomorrow. One click,
done.

I was not comfortable with controlling a 220V plug from a homemade circuit, so I opted for
a Shelly plug and a dedicated controller. The open, well documented API of the Shelly
is ideal for this sort of project.

The core idea isn't specific to heaters: it can switch any suitable appliance whose start
time varies between a few known options.

_Why not a HomeKit plug? Easy: I don't take my iPhone to bed._

## The name

_chaudavant_ is a pun on the French "chaud devant!", the waiter's warning when carrying
hot plates. Swap "devant" (in front) for "avant" (beforehand) and you get, roughly,
"warm beforehand".

Said separately, the two words sound like /ʃo.a.vɑ̃/, but I tend to link them with
a "d": /ʃo.da.vɑ̃/.

### The logo

![chaudavant logo](assets/logo/chaudavant-main.svg)

A sleeping cat in lineart whose outline extends into a cable ending in a plug.
Design variants act as state indicators.

- **The cat** is always the first to the warm spot.
- **Serene** as a sleeping cat. A plug that adapts to our schedules, not the other way around.
- **The plug** shows what the product controls.
- **The lettering gets bolder** from left to right: something is gradually rising,
like a room warming up.
- **Black and white** suits an e-ink screen.

> **Note:** the code is licensed under MPL 2.0, but the name "chaudavant", the cat and its
> variants are not included. See [name and logo terms](assets/logo/README.md).