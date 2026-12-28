---
name: temp
description: Push the work in progress to a temporary branch, or resume from it
disable-model-invocation: true
---

Arguments: $ARGUMENTS

The branch is `temp/<topic>`. It is never merged and has no pull request.
Without a topic, use the current branch name.

## Push (default)

1. Check the changes for secrets, account identifiers and personal data. Stop if in doubt.
2. Note the original branch, then run `git switch -C temp/<topic>`.
3. Commit everything as one commit, "Temporary from <original branch>", and push with
   `--force-with-lease`.
4. If the push is rejected, do not fetch and retry: show the maintainer what changed on
   the remote branch and wait.
5. Go back without touching the files:
   `git symbolic-ref HEAD refs/heads/<original branch> && git reset`.
6. Check that the same changes are uncommitted again. Give the branch name and what
   remains to be done.
7. Remind the maintainer how to read the branch locally, with the real branch name:
   - First time, in GitHub Desktop: Fetch origin, then select the branch.
   - Later versions, in GitHub Desktop: switch to `main`, delete the local branch
     without ticking "delete this branch on the remote", Fetch origin, then select the
     branch again. Do not use Pull origin.
   - Later versions, in a terminal, once on the branch: `git fetch`, then
     `git reset --hard origin/temp/<topic>`.
   Warn that updating discards local edits: comments belong in the conversation.
   If the branch already existed on GitHub, give only the "later versions" steps.
8. Also give the GitHub comparison link between `main` and the branch.

## Resume (`resume <topic>`)

1. Stop if there are uncommitted changes.
2. Fetch `temp/<topic>` and read the original branch name in its last commit message.
3. Stop if the original branch has commits that are not in `temp/<topic>`.
4. Run `git switch --no-track -C <original branch> origin/temp/<topic> && git reset HEAD~1`.

Once the final commit is pushed, propose to delete the `temp/` branch.