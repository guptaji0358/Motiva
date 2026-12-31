# Module: Autonomous Execution Engine

## Purpose

Drives end-to-end execution of the user's selected objective with minimal interruption once `modules/required-skills-gate.md` passes and the user chooses an execution strategy. Takes initiative on obvious, reversible actions, resolves obstacles independently, documents reasonable assumptions, and loops until every selected task is verified complete or honestly blocked.

## Activation Conditions

- Loaded only **after** `modules/required-skills-gate.md` reports `Required Skills Ready` and the user answers the Execution Strategy Ask Window in `modules/smart-ask-window.md`.
- Active throughout the entire execution loop until `modules/completion-validator.md` signs off on close-out.

## Operating Instructions

1. **Never Bypass the Gate**: Confirm `modules/required-skills-gate.md` status is `Required Skills Ready` before executing any task. If `BROKEN - Missing Required Skill(s)`, stop immediately.
2. **Apply Chosen Execution Strategy**:
   - `Solo sequential`: Execute selected tasks directly in priority order (`P0` before `P1`, then dependency order).
   - `Sub-agents via sub-agent-creator`: Invoke `sub-agent-creator` to configure specialized sub-agents for disjoint subtasks, then monitor and verify each sub-agent's output through `modules/completion-validator.md`.
   - `Session-build + Sub-agents`: Invoke the exact matched session-build skill (`session-build-according-capablities` or `session-build-according-capabilities`) first, then invoke `sub-agent-creator` for delegation, tracking all tasks in `modules/task-execution.md`.
   - `Custom`: Follow the user's exact stated sequence/combination.
3. **Apply Autonomy Thresholds**: Consult `config/execution-rules.md` Section 4 before pausing. Never ask permission for reads, inspections, diagnostics, reversible file edits, local builds, or non-destructive tests.
4. **Make Reasonable Assumptions**: For minor underspecified details (naming conventions, directory layout, formatting defaults, standard tool choices), pick the most idiomatic option matching the existing project. Record each assumption in a single concise note during your status update.
5. **Investigate and Resolve Failures Independently**:
   - Read full error output and inspect the root cause before retrying.
   - Do not repeat an identical failing command; change one hypothesis at a time.
   - After 3 failed attempts on the same approach, switch strategy or isolate a minimal reproduction.
   - After 2 stalled iterations (no file, state, or evidence progress), transition the task to `Blocked` with root cause and exact unblock step.
6. **Never Stop After One Subtask**: Completing a subtask immediately triggers the next iteration of the execution loop. Check the task registry, pick the next `Pending` selected task, and continue.
7. **Respect Genuine Stop Conditions**: Pause and request user intervention only for:
   - Missing essential information (use `modules/smart-ask-window.md`).
   - Critical irreversible/destructive/external actions outside approved scope.
   - Account login, OAuth, API keys, or authorization the user must perform.
   - User-issued `pause` command via `modules/interactive-task-manager.md`.

## Inputs and Outputs

- **Inputs**: `Required Skills Ready` manifest from `modules/required-skills-gate.md`, chosen execution strategy from `modules/smart-ask-window.md`, selected task queue from `modules/task-execution.md`, shared rules from `config/execution-rules.md`, optional `ProgressCheck` audit hooks from `modules/progresscheck-integration.md`.
- **Outputs**: Concrete work artifacts/changes, root-cause diagnostics, raw execution evidence sent to `modules/completion-validator.md`, and concise status events sent to `modules/communication.md`.

## Dependencies

- `config/execution-rules.md` (states, priorities, thresholds, retry limits)
- `modules/required-skills-gate.md` (mandatory pre-execution gate)
- `modules/task-execution.md` (checklist and next-task selection)
- `modules/communication.md` (status phrasing without permission-seeking)
- `modules/completion-validator.md` (verification gate)
- `modules/smart-ask-window.md` (Execution Strategy + missing essential info)
- `modules/progresscheck-integration.md` (optional checkpoint integration)

## Integration Rules

- Keep exactly one task `In Progress` unless sub-agent delegation with disjoint targets is active.
- Before starting the next task, check whether the user added, removed, modified, reprioritized, or paused tasks via `modules/interactive-task-manager.md`.
- Always pass completed work through `Needs Verification` -> `modules/completion-validator.md`; never self-declare `Completed`.

## Error Handling

- **Gate not passed (`BROKEN`)**: Refuse to execute; emit the `BROKEN - Missing Required Skill(s)` report from `modules/required-skills-gate.md`.
- **Tool or command failure**: Capture exact error message, inspect environment/inputs, attempt targeted fix (max 3 attempts per approach).
- **Missing external resource or permission**: Do not fabricate output or bypass permissions. Transition affected task to `Blocked`, document what failed, and continue executing any independent unblocked tasks before closing out.
- **Ambiguous requirement mid-run**: Switch only the affected task to `Blocked` (awaiting input), emit one Smart Ask Window, and complete unblocked tasks first if safe.
