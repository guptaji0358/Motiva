# Multi-Branch & Whole-Codebase Inspection

`progcheck` inspects the **entire codebase across all local and remote branches**—not only `main` or `master`—so work in feature, release, or integration branches is accurately discovered, verified, and surfaced in per-branch dashboard tabs/sections.

---

## 1. Branch Discovery (Step 1)

1. Check if `project-root` is a Git repository (`git rev-parse --is-inside-work-tree`).
   - If **not** a Git repository (or only 1 branch exists), proceed with standard whole-codebase inspection without multi-branch tabs.
2. Enumerate **all local and remote branches**:
   - Local branches: `git for-each-ref --format="%(refname:short)|%(objectname:short)|local" refs/heads`
   - Remote branches: `git for-each-ref --format="%(refname:short)|%(objectname:short)|remote" refs/remotes` (excluding symbolic `*/HEAD` pointers).
3. **Optional remote refresh:** Do not run `git fetch` silently if network/auth is unavailable or slow; if remote refs are stale or unreachable, note that limitation honestly in `review.limitations`.
4. **Commit deduplication:** If a local branch and its remote tracking branch (e.g., `main` and `origin/main`) point to the exact same commit SHA, inspect the tree once and record the shared SHA clearly (or list the primary branch with its synced remote ref).

---

## 2. Safe, Read-Only Branch Inspection (Steps 3–4)

Never modify branches, overwrite dirty working-tree changes, merge, rebase, or delete refs during a review.

- **Static & wiring inspection:** Use read-only Git commands (`git ls-tree -r --name-only <branch>`, `git show <branch>:<path>`, `git log -n 20 --oneline <branch>`, `git diff <default-branch>..<branch>`) to inspect actual code, imports, wiring, and configuration on each branch.
- **Verification & runtime evidence:**
  - For the currently checked-out branch, run safe tests/builds or inspect verifiable build/test outputs directly.
  - For non-checked-out branches, only claim tests/builds passed if verifiable CI/test/build evidence exists for that branch's commit SHA, or if you inspect it via a temporary read-only `git worktree` (which must be removed cleanly afterward without touching the main working tree). Otherwise, classify implemented-but-untested branch work as `needs_verification` and state what must be tested.

---

## 3. Per-Branch Classification & Synchronization (Steps 5–9)

- Classify each branch's deliverables using the same strict statuses (`completed`, `remaining`, `needs_verification`).
- Preserve stable task IDs per branch (e.g., `BR-<branch-slug>-TASK-001` or matching canonical `TASK-NNN` when tracking the same requirement across branches).
- Store each branch's summary, statistics, and tasks in `progress.json` under `branches[]` per [../data/schema.md](../data/schema.md).
- Render separate **per-branch tabs/sections** inside `progress.html` and per-branch sections in `progress.md` so the user can inspect every branch in one synchronized dashboard.
