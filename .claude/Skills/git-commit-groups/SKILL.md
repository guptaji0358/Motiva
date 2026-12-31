---
name: git-commit-groups
description: Commit the pending changes as groups, one commit per group, using the LIAS git-commit-push automation. Use when the user says "commit", "commit them", or "commit in groups". Writes each commit message from the diff, and commits without pushing unless the user says "commit with push".
---

# Git commit groups

## Defaults (apply unless the user says otherwise)

1. **Grouping.** "Commit" or "commit them" means: split the pending changes into groups and make one
   commit per group. A group is one file, unless the user gives another grouping. If the user names
   groups, use theirs.
2. **Message.** Write each message yourself, from the group's own diff, as its reasoning and work.
   Do not ask the user for messages. Tell the user the exact text you used in the final report.
3. **Push.** Commit only. Pass `"no_push": true`. Push only when the user says "commit with push".

## Steps

1. Run `git status --short` and `git diff --cached --name-only`. If files outside the planned groups
   are already staged, stop and tell the user (the automation commits everything staged).
2. Plan the groups (default: one per changed file). Read each group's diff with `git diff -- <paths>`.
3. For each group, in order, write the message:
   - Subject: imperative, under about 72 characters, says what changed and why.
   - Body: short bullets, one per behaviour change, only if there is more than one idea.
   - Do not invent behaviour the diff does not show.
4. Run the automation once per group:

   ```
   python .claude/lias/cli.py run git-commit-push --input '{"paths":["<path>"],"message":"<subject>\n\n<bullets>","no_push":true}'
   ```

   `paths` is always a JSON array; never an empty list and never `.`. Add `"branch"` only if the user
   names one. Stop at the first failure and report it.
5. Verify with `git status --short` and `git log --oneline -n <count>`.
6. Report: each commit hash and subject, the message text used, whether anything was pushed, and
   anything not committed.

## Notes

- The user's global rule asks for the user's own words in commit messages. This skill overrides that
  for this flow: the user has delegated the message to the reasoning.
- If the automation reports an error, report it and do not retry with a different form without asking.
