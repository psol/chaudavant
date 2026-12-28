---
name: manual-test
description: Prepare and guide a test done by the maintainer on the hardware. Use before asking the maintainer to try, observe or check anything on the board or the plug.
---

Read `specs/testing.md` first: it says what is tested on the host, on the bench and by a
person. Ask a person only for what a machine cannot judge.

## Prepare

1. List what is already proven by host tests, the bench or an earlier test
   (`specs/hardware.md`, issues). Leave it out.
2. Keep one representative value per behaviour. Do not repeat a test with 1, 5 and
   20 minutes.
3. If you fear a regression, write an automatic test. If that is not possible, you may
   propose repeating a proven test, with the reason in one line. The maintainer decides.
4. Group the checks so that one manipulation covers several of them.

## Guide

- Give one step at a time. Say what to do and exactly what to observe, before the
  maintainer acts. Wait for the answer.
- If an expectation proves wrong, note it. Do not improvise a fix.

## When a bug appears

1. Note what was observed.
2. Say which checks a fix would invalidate.
3. Ask the maintainer: fix now, or finish the session first?

## Afterwards

- Record what was learned about the hardware in `specs/hardware.md`, and the outcome of UX
  hypotheses in `specs/`, with the `specs` skill.
- If something cannot be tested realistically, record it as not verified, with the reason.
