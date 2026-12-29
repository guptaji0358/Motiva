# Module: Persistent Task Execution

## Purpose

Maintains the live, structured task checklist and persistent execution loop from initial objective decomposition until every selected task is verified complete or honestly marked `Blocked`. Guarantees no task is marked `Completed` without evidence.

## Activation Conditions

- Loaded whenever an objective requires 1 or more actionable subtasks.
- Stays active for the entire session until close-out.

## Operating Instructions

1. **Understand the Objective**: Restate the concrete deliverable, target location/environment, and measurable acceptance criteria internally.
2. **Decompose Into Actionable Subtasks**:
   - Break work into small, independent, verifiable units with sequential IDs (`T-001`, `T-002`, ...).
   - Assign each task a priority (`P0` to `P3`), dependencies (`None` or IDs), and a concrete verification check.
3. **Display the Live Checklist**: Render a compact table or checklist showing current state, priority, task, and evidence/notes:

```markdown
| ID | State | Priority | Task | Selected | Evidence / Notes |
| --- | --- | --- | --- | --- | --- |
| T-001 | `[ ]` Pending | P0 | Inspect project structure | Yes | - |
| T-002 | `[ ]` Pending | P1 | Implement core feature | Yes | - |
| T-003 | `[ ]` Pending | P1 | Run tests and verify output | Yes | - |
```

4. **Maintain Allowed States Only**: Use only the 5 canonical states from `config/execution-rules.md`:
   - `[ ]` `Pending`
   - `[/]` `In Progress`
   - `[?]` `Needs Verification`
   - `[!]` `Blocked`
   - `[x]` `Completed`
5. **Run the Persistent Loop**:
   - Find the highest-priority `Selected = Yes` task in `Pending` whose dependencies are `Completed`.
   - Set it to `In Progress` and execute via `modules/autonomous-engine.md`.
   - When implementation finishes, set it to `Needs Verification`.
   - Validate with `modules/completion-validator.md`.
   - If validation passes with concrete evidence, record the evidence and set `Completed`.
   - If validation fails, return to `In Progress` and fix root cause (respecting retry limits).
   - If blocked by external/permission/missing-info constraint, set `Blocked` with the exact reason and unblock action.
   - Re-scan the checklist for remaining unfinished selected tasks and repeat immediately.
6. **Persist State Across Turns**: Preserve every task's ID, status, and recorded evidence across follow-up turns, mid-run task additions, and Ask Window resumes. Never reset or drop previously completed tasks.

## Inputs and Outputs

- **Inputs**: User objective, task scope selections/edits from `modules/interactive-task-manager.md`, execution outcomes from `modules/autonomous-engine.md`, verification verdicts from `modules/completion-validator.md`.
- **Outputs**: Up-to-date checklist state, next eligible task ID, remaining unfinished task count, and final state table for close-out.

## Dependencies

- `config/execution-rules.md` (5 canonical states, priority order, evidence standard)
- `modules/autonomous-engine.md` (executes selected task)
- `modules/interactive-task-manager.md` (applies user edits without losing progress)
- `modules/completion-validator.md` (authorizes `Completed` transition)

## Integration Rules

- Never transition a task directly from `In Progress` to `Completed`.
- Only execute tasks marked `Selected = Yes`.
- Unselected tasks remain `Pending` with `Selected = No` unless the user selects them later.
- Record concise evidence right next to every `Completed` task (file path, test count, exit code, or validator result).

## Error Handling

- **Circular dependency**: Detect during planning, break into ordered steps or merge tightly coupled items, and note the adjustment.
- **Unverified claim detected**: Immediately revert state from `Completed` to `Needs Verification` and run verification.
- **All remaining selected tasks are `Blocked`**: Stop the loop cleanly, report completed work vs. blocked items with exact unblock actions, and do not falsely report full success.
