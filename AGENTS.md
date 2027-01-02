# Guidelines for agents

In the files of this repository, "the maintainer" is the person you are talking to.
Write "the maintainer" ("le mainteneur", in French). Never my first name.

## Where things are

Each fact is written in one place only. Other files link to it.

| File | Content |
|---|---|
| `specs/requirements.md` | Requirements, except UX |
| `specs/ux.md` | Purpose of the project, display and interaction requirements, open UX hypotheses |
| `specs/screen_design.md` | Look and exact behaviour of the screen: signs, ring, rejected layouts |
| `specs/state_machine.md` | Application state, transitions, and what the screen receives |
| `specs/design.md` | Current solution, decisions, rejected options |
| `specs/development.md` | Coding and build rules |
| `specs/testing.md` | What is tested where, accepted compromises |
| `specs/glossary.md` | Vocabulary, with the English names to use in code |
| `specs/hardware.md` | What our own tests taught us about the hardware |
| `specs/time_control_trials.md` | Controls tried to set a time, including the failures, and their sources |
| `specs/retired.md` | Retired identifiers |
| `docs/` | GitHub Pages site, not project documentation |

- Before writing or building code, read `specs/development.md`.
- Before planning, writing or running tests, read `specs/testing.md`.
- Before discussing what the product does, or changing a file in `specs/`, use the `specs`
  skill.
- Before guiding a manual test, use the `manual-test` skill.
- Before building or delivering a firmware, use the `firmware` skill.
- Do not add a `CLAUDE.md`: Claude Code would read it instead of this file.

## Working method

- Use the terms of `specs/glossary.md`, in conversation too. Check it before writing
  "composant", "élément matériel" or "module".
- A requirement identifier looks like `PLG-01`. Never renumber or reuse one.
- An analysis or planning session changes documentation, not code.
- A plan also says what the user sees for each failure, and checks that what the issue takes
  as settled still fits. List what the documents do not say, as questions.
- Settle a doubt the cheapest way. If a test takes a few minutes and cannot damage the
  hardware, run it instead of debating. If it is long or risky, rely on documentation and
  record the assumption. If the maintainer can decide, ask.
- Note a rejected option in `specs/design.md`, in one or two sentences with the reason, if
  reconsidering it would cost much more than reading the note: it took research, a test or
  a real discussion. This applies to every session, including development and testing.
- Move lasting knowledge from conversations and issues to `specs/`.
- To have changed documents reviewed, write a review text for the maintainer, not a diff:
  - It is a Markdown file outside the repository. Never commit it.
  - Group the changes by subject, in the order that reads best. Give each new or changed
    requirement or hypothesis in full, and say in one line what changes. Elsewhere, an
    excerpt is enough. Copy the text from the files, never retype it.
  - List what was removed, with the reason.
  - Run `python3 tools/check_review_text.py <file>`. It compares the text with `git diff` and
    lists what you forgot. Add it, until nothing is missing.
- A task is a GitHub issue that one agent completes once. Something to do every time is a
  rule or a workflow, not an issue.

## Languages

- French: files in `specs/` and code comments.
- English: names in code, file and folder names, `AGENTS.md`, skills, `README.md` and
  commit messages.

## Commits

A commit marks a coherent step that we may want to return to. It is not a file save.

- Writing or editing a file is never a reason to commit. Leave changes uncommitted
  while work and review are in progress.
- Commit and push only when the maintainer asks for it. If a step looks complete, propose
  the commit message and the list of files, then wait.
- A commit, except on `temp/` branches, covers one topic completely, including
  documentation.
- Fix an unpushed commit with `--amend`. Never rewrite a pushed commit, except on
  `temp/` branches.
- Code, tests, scripts and CI go through a pull request. Documents go directly to `main`.
  The maintainer merges, without squashing: each commit is worth keeping.
- Anything pushed is permanent, even on a temporary branch. Before every push, check the
  diff for secrets, account identifiers, bucket names and personal data. If in doubt, stop
  and ask.
- If a secret has been pushed, tell the maintainer immediately so it can be revoked.
  Do not try to hide it by rewriting history.
- An automatic reminder about uncommitted files is not a request from the maintainer.

## License

- Start every code file you create with `SPDX-License-Identifier: MPL-2.0` in a comment
  (after the shebang, if any). Leave notices in third-party code untouched,
  and keep that code in a `third_party/` folder.
- Special rules for the logo: before creating, converting or generating any image or
  drawing code for the cat or the lettering, read `assets/logo/AGENTS.md`.
