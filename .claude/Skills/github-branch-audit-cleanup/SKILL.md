---
name: github-branch-audit-cleanup
description: Audit Git branches across any repository, rank their health, identify dead or redundant branches, recover completed but unmerged work, and safely clean up only after explicit approval.
---

# GitHub Branch Audit & Cleanup

## Purpose

Perform a comprehensive, repository-independent Git branch audit and cleanup.

The primary objectives are to:

1. Identify genuinely dead, abandoned, or redundant branches.
2. Identify completed development branches that were never merged.
3. Identify completed work for which no Pull Request was opened.
4. Preserve valuable unmerged work and prevent accidental data loss.
5. Improve repository hygiene and recommend a sustainable branch lifecycle.

This skill applies to whichever Git repository is currently open. Do not assume a specific project, programming language, hosting provider, default branch name, or branch naming convention.

## Operating Defaults

- **Execution mode:** Audit first, then request explicit approval.
- **Backup strategy:** Do not create backup references by default. Explain the recovery implications and rely on Git recovery where possible. If a branch contains valuable unique commits, do not recommend deleting it merely because Git recovery might be possible.
- **Pull Requests:** Recommend missing PRs and prepare suggested titles and descriptions. Create a PR only after separate, explicit approval and only when GitHub access is available.
- **Frequency:** Run manually when requested. Do not schedule recurring cleanup or silently run destructive maintenance.
- **Destructive actions:** Never delete branches, close PRs, rewrite history, or remove tags before the user explicitly approves the exact proposed actions.

## Phase 1 — Repository Discovery

Before changing anything:

1. Confirm the repository root and inspect its Git status.
2. Identify the current branch and determine the actual default branch. Do not assume `main` or `master`.
3. Inspect configured remotes and verify which remote corresponds to the intended repository.
4. Fetch remote branch and PR metadata when network access and credentials are available.
5. Enumerate local branches, remote branches, and relevant remote-tracking references.
6. Identify protected branches where the hosting provider exposes that information.
7. Inspect open, closed, merged, and draft Pull Requests when GitHub access is available.
8. Record any limitations, such as unavailable credentials, inaccessible PR metadata, or incomplete fetches.

Use read-only commands for the initial audit. A fetch updates remote-tracking information but does not modify project files. Do not run destructive cleanup commands during discovery.

## Phase 2 — Branch Inventory and Evidence

For every branch, collect as much of the following as is available:

- Branch name
- Local, remote, or both
- Last commit date
- Last commit author
- Last commit message
- Commit count ahead of the default branch
- Commit count behind the default branch
- Unique commits not contained in the default branch
- Whether the branch is merged into the default branch
- Whether it is merged into another relevant integration branch
- Associated Pull Request and its state, if available
- Whether it contains unique changes
- Whether its changes appear complete, incomplete, or unclear
- Whether there has been recent development activity
- Whether the branch is protected
- Whether the local branch has an upstream and whether that upstream still exists

Use actual commit ancestry and diffs as evidence. Do not infer merge status from branch age, names, or commit-message wording alone.

If a remote PR lookup is unavailable, clearly mark PR status as **Unknown** rather than claiming that no PR exists.

## Phase 3 — Required Recovery Checks

### A. Completed but never merged

Find branches whose implementation appears complete but whose changes are not integrated into the default branch.

Inspect the diff, tests, documentation, and commit history where practical. State why the work appears complete and identify anything that remains uncertain.

Recommend the next step:
- Open or update a PR.
- Rebase or merge onto the current integration branch.
- Cherry-pick selected commits.
- Keep the branch for further work.

Do not merge automatically.

### B. Completed work with no Pull Request

Find branches that appear to contain finished work but have no associated PR.

For each candidate, provide:
- Suggested PR title
- Concise change summary
- Relevant commits
- Target base branch
- Test or validation evidence
- Potential risks or conflicts
- Readiness assessment

Do not create the PR until the user separately approves it.

### C. Abandoned or incomplete development

Identify inactive branches with unfinished work.

Distinguish between:
- Clearly abandoned work
- Temporarily paused work
- Work superseded by another branch
- Work whose purpose cannot be determined

Do not classify a branch as dead solely because it is old.

### D. Duplicate or overlapping work

Compare branch diffs and commit content to identify:
- Identical branches
- Branches containing equivalent changes
- Branches implementing overlapping features
- Branches superseded by a later implementation

Recommend consolidation only when the relationship is supported by evidence. Do not discard unique commits.

### E. Valuable unmerged commits

Identify unique commits that are not reachable from the default branch or another relevant integration branch.

For each, explain:
- What the commits appear to contain
- Whether equivalent changes exist elsewhere
- Whether the work may be recoverable or worth preserving
- Why deletion could lose valuable work

Treat any branch with unexplained unique commits as a **preserve/review** candidate, not a safe deletion.

### F. Pull Request lifecycle

When PR metadata is available, identify:
- Open PRs whose branches are stale
- Draft PRs that may need completion
- Closed-unmerged PRs with potentially valuable work
- Merged PRs whose source branches remain
- Branches whose PR was superseded by another PR

Do not close, reopen, or modify PRs without separate approval.

### G. Local and remote mismatch

Identify:
- Local branches whose upstream remote branch no longer exists
- Remote branches with no corresponding local branch
- Stale remote-tracking references
- Branches with no upstream configured
- Branches that are ahead locally and may contain unpushed commits

Never delete a local branch with unpushed or unique commits without explicit review.

## Phase 4 — Branch Ranking

Assign every branch one primary rank:

| Rank | Classification | Meaning | Default recommendation |
|---|---|---|---|
| S | Essential / protected | Default, release, production, or protected branch | Keep |
| A | Active development | Recent or ongoing work | Keep |
| B | Completed, awaiting integration | Appears complete but is not merged or lacks a PR | Recover / prepare PR |
| C | Inactive, potentially valuable | Old or paused work with unique or unclear value | Review |
| D | Dead / redundant candidate | Evidence indicates abandoned, obsolete, or duplicate work | Propose deletion |
| E | Already merged | Changes are integrated and the branch is no longer needed | Propose deletion |

Use one primary rank per branch. Add secondary flags when necessary, such as `PROTECTED`, `UNPUSHED`, `OPEN-PR`, `UNIQUE-COMMITS`, `CONFLICT-RISK`, or `UNKNOWN-PR-STATUS`.

A rank is a recommendation, not permission to delete.

## Phase 5 — Cleanup Recommendations

Present separate lists for:

1. Safe deletion candidates
2. Completed work awaiting a PR
3. Completed work awaiting merge
4. Abandoned or incomplete work requiring review
5. Active and essential branches to preserve
6. Duplicate or superseded branches
7. Stale local and remote-tracking references
8. Branches with unpushed or otherwise at-risk commits

For every deletion candidate, include:
- Branch name and local/remote scope
- Rank and reason
- Merge status
- Unique-commit status
- PR status
- Protection status
- Exact proposed action
- Any remaining uncertainty

Do not label a branch “safe to delete” unless the available evidence supports that conclusion.

## Phase 6 — Approval Gate

Stop before destructive operations.

Show the complete ranked inventory and a proposed action list. Ask the user to approve the exact branches and actions.

Approval must be explicit and unambiguous. A general request to “clean up” is not approval for every deletion discovered during the audit.

Never delete:
- The default branch
- Protected branches
- Branches containing unique unmerged commits
- Branches with valuable unfinished work
- Branches associated with unresolved PRs
- Branches whose purpose or contents cannot be determined

If the user approves only some actions, execute only those actions.

Do not force-push, rewrite shared history, close PRs, delete tags, or modify source code as part of branch cleanup unless the user separately requests and approves that specific operation.

## Phase 7 — Execute Approved Cleanup

After explicit approval:

1. Re-check the current repository state. Branches or PRs may have changed since the audit.
2. Verify each approved branch still matches the reviewed evidence.
3. Stop and ask again if a branch has new commits, changed PR status, changed protection status, or any unexpected difference.
4. Delete only the exact approved local and/or remote branches.
5. Prune obsolete remote-tracking references only if that action was approved or clearly included in the user's approval.
6. Do not delete tags or alter commit history.
7. Verify each requested deletion and confirm that protected and preserved branches remain.

Use precise branch names and the correct remote. Never use broad wildcard deletion commands.

## Phase 8 — Final Report

Report:

- Repository and default branch
- Total branches inspected
- Active branches
- Completed but unmerged branches
- Missing-PR candidates
- Inactive or abandoned branches
- Duplicate or superseded branches
- Already-merged branches
- Branches approved for deletion
- Branches actually deleted
- Branches preserved
- Actions not performed and why
- Remaining risks or unknowns

Include the final ranked branch inventory and a concise summary of the repository's remaining cleanup needs.

## Additional Repository Hygiene Recommendations

After the branch audit, optionally recommend—but do not automatically perform—the following:

- A consistent branch naming convention
- A PR requirement for feature and bug-fix branches
- Automatic deletion of source branches after successful PR merges, if supported and desired
- A documented branch lifecycle and ownership policy
- CI checks and required review rules for important branches
- Periodic manual review of stale branches
- Cleanup of obsolete tags only as a separate, explicitly approved task

Keep recommendations proportional to the repository's actual workflow. Do not impose GitFlow or another branching model without evidence that it fits the project.

## Safety and Quality Rules

- Be evidence-driven, not assumption-driven.
- Prefer recovery over deletion when valuable work exists.
- Inactivity does not prove that work is useless.
- A branch being ahead or behind does not by itself prove whether its work is complete.
- Do not confuse a missing PR lookup with proof that no PR exists.
- Do not modify application source code during this task.
- Do not create, merge, close, or delete PRs without separate explicit approval.
- Do not perform destructive operations before approval.
- Clearly distinguish facts, inferences, and unknowns.
- Make the audit repeatable and repository-independent.
