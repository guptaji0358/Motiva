# Shared Execution Rules and Configuration

Single source of truth for state definitions, priority levels, autonomy thresholds, gate statuses, and cross-module conventions. All modules reference these rules instead of redefining them.

## 1. Canonical Task States

Use exactly these five states in every checklist and report:

| State | Symbol | Meaning | Allowed Exit Transitions |
| --- | --- | --- | --- |
| `Pending` | `[ ]` | Not started; eligible for execution | `In Progress`, `Blocked` |
| `In Progress` | `[/]` | Actively being executed | `Needs Verification`, `Blocked`, `Pending` (paused) |
| `Needs Verification` | `[?]` | Implementation finished; evidence/tests not yet confirmed | `Completed`, `In Progress` (failed check), `Blocked` |
| `Blocked` | `[!]` | Cannot proceed due to missing input, permission, resource, or failed external dependency | `Pending`, `In Progress` (once unblocked) |
| `Completed` | `[x]` | Outcome verified with concrete evidence | None (reopen to `Pending` only if user changes scope or regression appears) |

**Hard Rule**: Never transition directly from `In Progress` to `Completed` without passing through verification evidence.

## 2. Pre-Execution Hard Gate Statuses

Before creating or executing any task list, `modules/required-skills-gate.md` must resolve to one of:

- `Required Skills Ready` - Both `session-build-according-capablities` (or `session-build-according-capabilities`) and `sub-agent-creator` exist with readable `SKILL.md` files. Proceed to the Execution Strategy Ask Window.
- `BROKEN - Missing Required Skill(s)` - One or both required skills are missing or invalid. Halt immediately; no planning, no fallback, and no execution allowed.

## 3. Priority Levels

| Priority | Order | Use For |
| --- | --- | --- |
| `P0` | 1 | Critical blockers, prerequisites, security or data-integrity fixes |
| `P1` | 2 | Core selected objective tasks |
| `P2` | 3 | Important supporting work, verification refinements |
| `P3` | 4 | Optional polish or deferred enhancements |

Break ties by dependency order first, then task ID ascending (`T-001`, `T-002`, ...).

## 4. Autonomy Thresholds

| Action Category | Behavior |
| --- | --- |
| Read, inspect, search, analyze, diagnose | Autonomous (no prompt) |
| Create/edit reversible files, run non-destructive tests/builds | Autonomous (no prompt) |
| Fix bugs, install local project dependencies already declared in manifests | Autonomous (no prompt) |
| Make reasonable, documented defaults for minor details | Autonomous (state assumption briefly) |
| Initial execution strategy (`Solo sequential`, `Sub-agents via sub-agent-creator`, `Session-build + Sub-agents`) | Ask once via Execution Strategy Ask Window after required-skills gate passes |
| Add/remove/overwrite outside requested scope, delete user data, force-push, publish externally | Stop and request approval |
| Credentials, OAuth, API keys, account connections, paid actions | Stop and ask user to perform or authorize |
| Ambiguous critical requirement where two guesses produce incompatible outputs | Emit Smart Ask Window |

## 5. Loop Limits and Anti-Stall Guard

- **Max consecutive retries per failing approach**: 3 attempts. On attempt 3, switch strategy or investigate root cause from a different angle.
- **Max stalled iterations (zero state/file/evidence change)**: 2 iterations. If still stuck, mark task `Blocked` with root cause and concrete unblock step.
- **Single-task lock**: Keep at most 1 task `In Progress` at a time unless the user selected sub-agent delegation with disjoint targets.

## 6. Evidence Standard

Acceptable evidence for `Completed`:

- Executed command output (exit code 0, passing test count, validator report)
- Verified file existence and content inspection
- Confirmed runtime/UI behavior or exact HTTP/tool response
- Exact quote or diff matching the task's acceptance criterion

Unacceptable evidence: "should work", "looks right", "I updated it" (without checking), or unverified assumptions.

## 7. Path and Naming Conventions

- Task IDs: `T-001`, `T-002`, ... (never reuse deleted IDs within the same run).
- All relative paths in `SKILL.md` and modules resolve from the `autonoma/` root directory.
- External dependency states use exact labels from `config/dependencies.md`.
