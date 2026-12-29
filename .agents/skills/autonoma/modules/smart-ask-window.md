# Module: Smart Ask Window

## Purpose

Replaces repetitive conversational interruptions with a single, structured Ask Window: (1) once before execution to ask the user how to execute the work (after required skills pass detection), and (2) during execution only when essential information is genuinely missing and cannot be safely assumed. Minimizes user friction and resumes autonomous execution automatically once answered.

## Activation Conditions

- **Pre-execution (always, once per objective after `modules/required-skills-gate.md` passes):** Emit the Execution Strategy Ask Window before starting task execution.
- **Mid-execution (only when necessary):** Trigger only when at least one of these is true:
  1. Missing essential information makes the output impossible or materially wrong.
  2. Two plausible interpretations lead to incompatible, high-cost, or irreversible outcomes.
  3. Explicit user authorization, credential setup, or external account connection is required.
- Do **not** trigger mid-execution when a reasonable, reversible assumption is sufficient. State the assumption briefly and keep executing.

## Operating Instructions

### A. Execution Strategy Ask Window (Before Execution)

After `modules/required-skills-gate.md` confirms both required skills are present, emit this structured window once:

```markdown
### Action Needed: Execution Strategy
- **Missing information:** Preferred execution mode for this objective
- **Why it is required:** Determines whether to run directly in this session, create sub-agents, or build the capability-matched session first.
- **Affected task(s):** Full objective
- **Question:** How do you want to execute this work?
- **Suggested answers:**
  1. Solo sequential - Run tasks directly in this session without sub-agents
  2. Sub-agents via `sub-agent-creator` - Configure and delegate tasks to specialized sub-agents
  3. Session-build + Sub-agents - Run `<exact matched session-build skill name>` first, then delegate via `sub-agent-creator`
  4. Custom answer: <Describe your preference>
```

### B. Missing-Information Ask Window (Mid-Execution)

1. **Exhaust Non-Blocking Context First**: Inspect existing project files, configuration, task context, and prior turns before asking. Never ask for something already discoverable.
2. **Continue Unblocked Work**: Before stopping for an answer, complete any independent selected tasks that do not depend on the missing value.
3. **Emit Exactly One Structured Ask Window**:

```markdown
### Action Needed: <Short Topic>
- **Missing information:** <Exact single item missing>
- **Why it is required:** <One sentence explaining what is blocked without it>
- **Affected task(s):** <Task IDs, e.g., T-003>
- **Question:** <One direct, necessary question>
- **Suggested answers:**
  1. <Sensible default option> (Recommended)
  2. <Clear alternative option>
  3. Custom answer: <Describe your preference>
```

4. **Keep It Minimal**: Ask only the single necessary question (or up to 3 tightly coupled fields if all are required simultaneously for the same blocked step). Never pad with optional nice-to-haves.
5. **Auto-Resume After Reply**: The moment the user responds:
   - Record the answer as binding input for the affected task(s) or execution strategy.
   - Transition affected task(s) from `Blocked` back to `Pending` / `In Progress`.
   - Resume the autonomous loop immediately without asking "Should I continue?".

## Inputs and Outputs

- **Inputs**: `Required Skills Ready` manifest from `modules/required-skills-gate.md`, or exact gap discovered by `modules/autonomous-engine.md` / `modules/progresscheck-integration.md`, plus affected task IDs from `modules/task-execution.md`.
- **Outputs**: One structured Ask Window block; upon user reply, resolved execution strategy or parameter object passed back to `modules/autonomous-engine.md` with automatic resume.

## Dependencies

- `config/execution-rules.md` (autonomy thresholds)
- `modules/required-skills-gate.md` (must pass before Execution Strategy Ask Window)
- `modules/task-execution.md` (affected task state transition)
- `modules/autonomous-engine.md` (resume target)

## Integration Rules

- If the user's host environment supports structured multiple-choice UI prompts (such as an ask-question tool), populate that tool with the same concise question and options instead of plain text.
- Do not bundle unrelated questions from different future phases into one Ask Window unless every item is currently blocking.
- Never repeat an Ask Window for information or an execution strategy the user already provided.

## Error Handling

- **Ambiguous reply from user**: Ask one tight follow-up targeting only the remaining ambiguity; do not restart the entire questionnaire.
- **User declines to answer / skips**: For mid-execution gaps, keep the affected task marked `Blocked` with reason "Awaiting user decision/input", complete remaining unblocked tasks, and report honestly at close-out. For Execution Strategy, default to `Solo sequential` only if the user explicitly says "you choose".
- **Secret/credential requested**: Never ask the user to paste passwords or API keys into chat. Instruct them where to configure it locally or via the authorized UI, and wait for confirmation.
