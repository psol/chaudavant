---
name: specs
description: Analyse what the product does and change the project documents in specs/ (requirements, UX, design, testing, hardware, glossary, retired identifiers). Use before asking the maintainer about a product behaviour, and before writing or editing any file in specs/.
---

## UX first

Read the purpose of the project at the top of `specs/ux.md`. The UX decides what we expose of
the plug, and how the product behaves in edge cases. Never the reverse.

- Before asking about a behaviour, check: could the answer change with the screen design? If
  so, it is a UX matter, not a functional requirement.
- Usability tests will choose the UX. Until then, do not guess such a behaviour or ask the
  maintainer to settle it. Record it in `specs/ux.md`, under the hypothesis it depends on.

## Steps

1. Discuss the substance in the conversation first. Do not edit a requirement or a decision
   while the maintainer and you still understand it differently.
2. Edit the file. Do not commit.
3. Send the review text described in `AGENTS.md`, "Working method", and wait for the
   maintainer's approval. After a correction, update it and say what changed since the
   previous one.
4. Then follow the commit rules in `AGENTS.md`.

Skip step 1 for a correction of form, or to record a test result. Steps 2 to 4 still apply.

## Choosing the file

- A requirement says what the product does, never how. Test: if the technical solution
  changed, would the sentence still be true? If not, it belongs in `design.md`.
- What the user sees or handles goes in `ux.md`. Other requirements go in
  `requirements.md`. A theme belongs to only one of these two files.
- A rule that stays true when a component or a hardware part is replaced goes in
  `development.md`. The description of the component or part goes in `design.md`.
- What is tested where, and why, goes in `testing.md`.
- A new term, or a French term that needs an English name in code, goes in `glossary.md`.
- Requirements carry no history, date or progress. Dates are allowed in `hardware.md` and
  `retired.md`.
- Write diagrams in Mermaid, in the document they explain.

If a file starts with the format of its entries, follow it.

## Writing a requirement

- State one behaviour, its justification, its fit criterion ("critère de satisfaction") and
  how it is verified. Other fields are allowed when they help.
- The criterion must let someone else decide yes or no: a value, a tolerance or an
  observable fact. "Fast" or "easy to read" is not a criterion.
- If you cannot write the criterion, ask the maintainer or write a UX hypothesis.

## Examples

The repository is public. Examples never describe the maintainer's life. Name the slots with
unrelated words of various lengths, which also shows realistic widths on screen: "Annuel",
"Objectif", "Long", "Tigre", "Glacier", "Lucarne", "Musique", "Balai". Use round daytime hours.

## Identifiers

- Format: three capital letters for the theme, a hyphen, two digits: `PLG-01`. The number
  continues within the theme.
- Before giving a number, run `python3 tools/check_identifiers.py`. It prints the next free
  number of each theme.
- A new requirement verified on the host ("hôte") needs a test, or a line in
  `tools/not_yet_tested.txt` with the issue that will write it.
- Rewording without a change in behaviour keeps the identifier. So does moving to another
  section.
- If the behaviour changes, retire the identifier and create a new one.
- Retiring means moving the entry to `retired.md` and removing the identifier from code
  and tests in the same topic.

### Check that the script sees the change

`tools/check_identifiers.py` finds requirements by their format, described in
`specs/requirements.md`. After you add, retire or change the verification of a requirement or
hypothesis, tell the script what it should see, for every identifier you touched:

```sh
python3 tools/check_identifiers.py --expect PLG-06=untested PLG-02=retired
```

| State | Meaning |
|---|---|
| `untested` | Verified on the host, no test yet |
| `tested` | Verified on the host, and a host test cites it |
| `not-host` | Not verified on the host, and no host test cites it. Also for `HYP` |
| `retired` | Listed in `retired.md`, no longer defined |

- Choose the state from what you intended, before running the script. Never copy it from the
  output.
- If the script disagrees, fix the document or the test, not the expected state.
- Give the result to the maintainer with the review text.

## UX hypotheses

- `HYP-01` marks something only real use can settle. If discussion or a quick test can
  settle it, do that instead.
- Once settled, move it to `retired.md` with its conclusion. If confirmed, create the
  requirement and give its identifier in the "Remplacé par" column.
