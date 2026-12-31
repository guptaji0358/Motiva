# Module: Interactive Task Management

## Purpose

Allows the user to inspect and control the active task queue at any point (before or during execution) without losing existing progress, IDs, or verified evidence.

## Activation Conditions

- Activated whenever the user specifies a task subset, selects all tasks, adds/removes/modifies tasks, changes priorities, pauses/resumes execution, or asks to review progress.

## Operating Instructions

Handle each interactive command cleanly while preserving all unaffected tasks and completed evidence:

| Action | Example User Phrase | Required Behavior |
| --- | --- | --- |
| **Select individual tasks** | "Run T-001 and T-003" | Set `Selected = Yes` for listed IDs, `Selected = No` for others; do not delete unselected tasks. |
| **Select all tasks** | "Run all tasks" / "Select all" | Set `Selected = Yes` for all non-removed tasks; begin or continue loop. |
| **Add new task(s)** | "Add a task to write docs" | Assign next unused ID (e.g., `T-004`), default `Pending`, `Selected = Yes`, priority `P1` (or specified), insert cleanly, keep all prior states intact. |
| **Remove task(s)** | "Remove T-002" | Mark removed or drop from queue without renumbering existing IDs. If another task depended on it, flag the dependency immediately. |
| **Modify task** | "Change T-003 to target Python 3.12" | Update description/acceptance criteria in place. If the task was `Completed`, reopen it to `Pending` because criteria changed. |
| **Change priority** | "Make T-004 P0" | Update priority immediately; next loop iteration respects the new execution order. |
| **Pause execution** | "Pause" / "Hold on" | Finish any atomic write cleanly if mid-step, move active task to `Pending` (or note checkpoint), print current checklist, stop looping. |
| **Resume execution** | "Resume" / "Continue" | Reload preserved checklist and restart loop at highest-priority eligible `Pending` selected task. |
| **Review progress** | "Status" / "Review progress" | Display current checklist, counts by state, active `ProgressCheck` status, and next eligible task without changing state. |

### Mid-Run Addition Safety Rules

1. Never reset completed (`[x]`) tasks when inserting new work.
2. Never overwrite or reuse an existing task ID.
3. Recompute dependency order after edits; if the new task is a prerequisite (`P0`) for the current unfinished task, finish the current atomic action cleanly and schedule the new `P0` next.
4. Immediately display the updated checklist summary in 1 compact block and resume execution automatically (unless paused).

## Inputs and Outputs

- **Inputs**: User task-management command and current task registry from `modules/task-execution.md`.
- **Outputs**: Mutated task registry (with preserved history/evidence), updated compact checklist, and resume/pause signal to `modules/autonomous-engine.md`.

## Dependencies

- `config/execution-rules.md` (states, priorities, ID rules)
- `modules/task-execution.md` (owns checklist state)
- `modules/communication.md` (concise confirmation phrasing)

## Integration Rules

- Do not ask for confirmation on reversible queue edits (adding, reprioritizing, selecting, pausing, reviewing).
- Only ask for clarification if a task edit is ambiguous (e.g., referencing a non-existent task ID or conflicting removal of an active dependency).
- Keep `Selected = No` tasks out of `modules/completion-validator.md`'s required completion gate, and note them clearly as unselected if present at close-out.

## Error Handling

- **Unknown task ID**: List available IDs briefly and ask which task the user meant.
- **Removing a task currently `In Progress`**: Stop work on it cleanly, confirm partial file changes (if any), and remove it from the active queue.
- **Removing a dependency of another selected task**: Re-evaluate whether the dependent task is still valid; if not, mark it `Blocked` or ask via `modules/smart-ask-window.md`.
