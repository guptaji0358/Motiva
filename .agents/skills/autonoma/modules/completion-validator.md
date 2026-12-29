# Module: Completion Validation

## Purpose

Acts as the mandatory verification gate before any task is marked `Completed` and before the execution session ends. Confirms real outcomes with concrete evidence, runs applicable checks/tests, catches unfinished work, and reports `Blocked` items honestly.

## Activation Conditions

- **Per-task gate**: Whenever a task enters `Needs Verification`.
- **Final close-out gate**: Before ending execution when no eligible `Pending` or `In Progress` selected tasks remain.

## Operating Instructions

### A. Per-Task Verification Gate

1. Re-read the task's acceptance criterion.
2. Collect concrete evidence matching `config/execution-rules.md` Section 5:
   - Run relevant unit tests, linters, validators, or build commands where applicable.
   - Verify created/modified files exist and contain expected structure/content.
   - Inspect exact command exit codes and output rather than assuming success.
3. If `ProgressCheck` status is `Connected`, invoke its check for the task and compare findings.
4. Decide the exact transition:
   - **Pass**: All criteria verified with concrete evidence -> transition to `Completed` and record brief evidence note.
   - **Fail**: Test/check failed or requirement unmet -> transition back to `In Progress`, log exact failure, and trigger root-cause fix in `modules/autonomous-engine.md`.
   - **Cannot verify**: Missing permission, unavailable resource, or external dependency blocks verification -> transition to `Blocked` with exact reason and unblock step.

### B. Final Close-Out Validation

Before ending execution, verify every item in this checklist:

1. Re-scan all tasks where `Selected = Yes`.
2. Confirm **zero** selected tasks remain `Pending`, `In Progress`, or `Needs Verification`. (If any remain, return to the execution loop immediately.)
3. Confirm every `Completed` task has a recorded, non-empty evidence note.
4. Confirm every `Blocked` task clearly states:
   - What is blocked
   - Exact root cause (missing permission, unavailable resource, missing input, or external dependency)
   - Concrete action required to unblock
5. Confirm dependency status (`ProgressCheck`) is accurately reported (never implied as connected if `Unavailable - Fallback Active`).
6. Run final end-to-end validation if applicable (e.g., full test suite, build, or `scripts/validate_skill.py`).
7. Output a concise final status report:
   - Counts: `Completed`, `Blocked`, and `Unselected` (if any)
   - Final checklist table with evidence
   - Exact next step only if `Blocked` items exist

## Inputs and Outputs

- **Inputs**: Task checklist from `modules/task-execution.md`, execution artifacts from `modules/autonomous-engine.md`, optional `ProgressCheck` report from `modules/progresscheck-integration.md`.
- **Outputs**: Per-task verdict (`Completed`, `In Progress`, or `Blocked` + evidence) and final validated close-out report.

## Dependencies

- `config/execution-rules.md` (evidence standard and state transition rules)
- `modules/task-execution.md` (checklist state updates)
- `modules/progresscheck-integration.md` (optional external audit)
- `modules/communication.md` (honest close-out phrasing)

## Integration Rules

- No module may bypass this gate to write `Completed`.
- Do not fabricate test runs, fake passing counts, or hide partial failures.
- If a task is partially implemented but verification cannot run (e.g., missing credentials or offline service), keep it `Blocked` - never `Completed`.

## Error Handling

- **Verification tool/test runner missing**: Look for an alternative verifiable check (e.g., syntax check, structural script, direct file inspection). If the core requirement strictly requires the missing tool, mark `Blocked` and explain exactly what is missing.
- **Unexpected regression on an earlier `Completed` task**: Immediately reopen that task to `In Progress`, fix the regression, and re-verify before close-out.
- **Incomplete evidence found during final audit**: Revert that task to `Needs Verification` and execute verification before closing out.
