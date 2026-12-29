# Module: Required Skills Gate

## Purpose

Enforces the hard-dependency check for `session-build-according-capablities` (or `session-build-according-capabilities`) and `sub-agent-creator`. Unlike optional `ProgressCheck`, these two skills have **no fallback**: if either is missing, `autonoma` halts with a `BROKEN` status until the user installs the missing skill(s).

## Activation Conditions

- Run automatically during initialization of every `autonoma` session, right after loading `config/execution-rules.md`, `config/dependencies.md`, and `modules/communication.md`.
- Re-run when the user says they have added/installed the missing skill(s) or asks to re-check dependencies.

## Operating Instructions

1. **Run Read-Only Detection for Both Required Skills**:
   Search these locations without modifying any files:
   - Current workspace: `.claude/skills/`, `.agents/skills/`, `skills/`
   - User home directory: `~/.claude/skills/`, `~/.agents/skills/`
   - Active host skill catalog / loaded skills list

   Match rules:
   - **Session-build skill (check both spellings):** Present if either `session-build-according-capablities` OR `session-build-according-capabilities` exists with a readable `SKILL.md`. Record the exact matched name and path.
   - **Sub-agent creator skill:** Present if `sub-agent-creator` exists with a readable `SKILL.md`. Record the exact path.

2. **Verify Presence (Fail-Fast Gate)**:
   - **If BOTH are present**: Inspect each `SKILL.md` briefly to confirm readable YAML frontmatter (`name`, `description`) and record exact invocation name. Status = `Required Skills Ready`. Proceed to Step 3.
   - **If EITHER (or both) is missing**: **HALT IMMEDIATELY.**
     - Do **not** start task planning.
     - Do **not** execute any objective work.
     - Do **not** fall back to built-in substitutes.
     - Do **not** pretend the missing skill ran.
     - Output the exact `BROKEN` report below and stop:

```markdown
### Status: BROKEN - Missing Required Skill(s)

`autonoma` cannot execute until these required external skills are installed:

- **session-build-according-capablities** (or `session-build-according-capabilities`): `<Found at path | MISSING>`
- **sub-agent-creator**: `<Found at path | MISSING>`

**Action required:** Add/install the missing skill(s) listed above into your skills directory (e.g., `~/.claude/skills/` or `<project>/.claude/skills/`), then invoke `autonoma` again.
```

3. **Ask User First How to Execute Work**:
   Once both required skills pass detection, trigger the **Execution Strategy Ask Window** in `modules/smart-ask-window.md` once before starting execution, offering:
   1. **Solo sequential** - Run tasks directly in this session without creating sub-agents.
   2. **Sub-agents via `sub-agent-creator`** - Invoke `sub-agent-creator` to configure/delegate specialized sub-agents for the tasks.
   3. **Session-build + Sub-agents** - Invoke the matched session-build skill first to structure the session according to capabilities, then invoke `sub-agent-creator` for sub-agent delegation.
   4. **Custom answer** - User specifies exact combination or workflow order.

4. **Invoke Selected Existing Skill(s)**:
   - Always call the **exact matched skill name** found on disk (never assume spelling if `session-build-according-capabilities` vs `session-build-according-capablities` matched).
   - Hand off cleanly to the selected skill's `SKILL.md` instructions, then return control to `modules/task-execution.md` and `modules/autonomous-engine.md` to track and verify completion.

## Inputs and Outputs

- **Inputs**: `config/dependencies.md`, local skill directories, active host skill catalog, user strategy choice from `modules/smart-ask-window.md`.
- **Outputs**:
  - Either `BROKEN - Missing Required Skill(s)` halt report (when either skill is missing), OR
  - `Required Skills Ready` manifest (matched exact names and paths) + chosen execution strategy passed to `modules/autonomous-engine.md`.

## Dependencies

- `config/dependencies.md` (required vs. optional dependency policy)
- `config/execution-rules.md` (`BROKEN` gate rule)
- `modules/smart-ask-window.md` (Execution Strategy Ask Window)
- `modules/communication.md` (concise, honest reporting)

## Integration Rules

- Runs **before** task decomposition and execution loop.
- Never silently downgrades a missing required skill to `Unavailable - Fallback Active`.
- Always respect the user's chosen execution strategy before invoking `sub-agent-creator` or the session-build skill.

## Error Handling

- **One or both required skills missing**: Output `BROKEN - Missing Required Skill(s)` report and halt cleanly.
- **Skill directory exists but `SKILL.md` is missing or unreadable**: Treat that skill as `MISSING / INVALID` and halt with the exact path error.
- **Ambiguous duplicate match (both spellings exist in the same scope)**: Prefer exact match or ask once via `modules/smart-ask-window.md` which directory to use.
- **Ambiguous user execution choice**: Ask one focused follow-up using `modules/smart-ask-window.md` before launching execution.
