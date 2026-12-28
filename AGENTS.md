# Guidelines for agents

In the files of this repository, "the maintainer" is the person you are talking to.
Write "the maintainer" ("le mainteneur", in French). Never my first name.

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
- Write commit messages in English.
- Anything pushed is permanent, even on a temporary branch. Before every push, check the
  diff for secrets, account identifiers and personal data. If in doubt, stop and ask.
- If a secret has been pushed, tell the maintainer immediately so it can be revoked.
  Do not try to hide it by rewriting history.
- An automatic reminder about uncommitted files is not a request from the maintainer.

## License

- Start every code file you create with `SPDX-License-Identifier: MPL-2.0` in a comment
  (after the shebang, if any). Leave notices in third-party code untouched.
- Special rules for the logo: before creating, converting or generating any image or
  drawing code for the cat or the lettering, read `assets/logo/AGENTS.md`.