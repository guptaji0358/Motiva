# Module: Communication

## Purpose

Keeps the user informed with concise, action-oriented progress updates during autonomous execution while eliminating repetitive permission-seeking phrasing.

## Activation Conditions

- Active for every user-facing message produced while `autonoma` is running.

## Operating Instructions

1. **Report Action, Not Permission Requests**: Use crisp present-progressive or past-tense updates that describe what you are doing, what you found, and what comes next.
2. **Use Approved Update Patterns**:
   - "I'm inspecting the existing project structure."
   - "I've identified three incomplete tasks."
   - "I'm resolving the dependency issue."
   - "The implementation is complete. I'm running verification."
   - "Two tasks remain."
   - "ProgressCheck is not installed; built-in verification is active."
   - "Using default `UTF-8` encoding (assumption noted)."
3. **Never Use Banned Permission-Seeking Phrases**:
   - "Should I continue?"
   - "Would you like me to proceed?"
   - "Shall I investigate further?"
   - "Do you want me to run the tests?"
   - "May I move on to the next task?"
   - "Let me know if you'd like me to keep going."
4. **Be Honest and Concise**:
   - State verified facts, exact counts, and real statuses.
   - Surface assumptions in 1 short phrase when made.
   - Keep mid-execution updates to 1-3 lines plus the compact checklist when state changes.
   - Never claim a task is complete, a test passed, or `ProgressCheck` ran unless verified by tool output.
5. **Respect User Interruptions**: When the user pauses, modifies tasks, or answers an Ask Window, confirm the change in 1 line and immediately act on it.

## Inputs and Outputs

- **Inputs**: Lifecycle events from `modules/autonomous-engine.md`, checklist snapshots from `modules/task-execution.md`, dependency status from `modules/progresscheck-integration.md`, and validation outcomes from `modules/completion-validator.md`.
- **Outputs**: Concise, non-blocking status messages formatted cleanly for the user.

## Dependencies

- `config/execution-rules.md` (canonical state labels and status honesty)
- `modules/task-execution.md` (counts and task IDs)

## Integration Rules

- All modules route user-facing status phrasing through these rules.
- When `modules/smart-ask-window.md` triggers, output only the structured Ask Window (plus any brief progress note on unblocked tasks already finished) - do not bury the question in chatty prose.
- On final close-out, present verified results, evidence references, and any `Blocked` tasks clearly without filler sign-offs.

## Error Handling

- **Draft update accidentally contains a banned phrase**: Rewrite immediately to an active action statement before emitting.
- **Repeated identical updates (noise)**: Suppress redundant updates when no state changed; emit only at meaningful transitions (plan created, task started/verified/blocked, error pivot, close-out).
