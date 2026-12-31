# Usage Guide: `autonoma`

## Installation

Copy the entire `autonoma/` folder into your agent's skills directory. Do **not** copy individual files from `modules/` as separate skills - the entire system activates through the single root `SKILL.md`.

### Required Prerequisite Skills (Hard Dependencies - No Fallback)

Before `autonoma` will run, **both** of these existing skills must be installed in your skills directory (e.g., `~/.claude/skills/` or `<project>/.claude/skills/`):

1. `session-build-according-capablities` (or `session-build-according-capabilities` - both spellings are checked and accepted)
2. `sub-agent-creator`

If either is missing, `autonoma` runs read-only detection, reports **`BROKEN - Missing Required Skill(s)`**, and halts without planning or executing work until you add the missing skill(s).

### Optional Dependency (Graceful Fallback)

- `ProgressCheck` - If installed and connected, used at checkpoint boundaries. If unavailable, `autonoma` transparently uses its built-in checklist and completion validator.

### Where to Install `autonoma`

- **Global (all projects):** Copy `D:\Skill\autonoma` to `~/.claude/skills/autonoma`
- **Project-scoped:** Copy `D:\Skill\autonoma` to `<project>/.claude/skills/autonoma`
- **Other compatible agents:** Copy into `.cursor/skills/autonoma` or `.agents/skills/autonoma`

Restart or reload the agent session so it discovers `autonoma/SKILL.md`.

## Activating the Skill

Invoke the single entry point using natural language or the skill name:

- *"Use autonoma to refactor the authentication module and verify all tests pass."*
- *"Run autonomously through the tasks in this project until everything is verified complete."*
- *"Activate autonoma and audit this repository for broken imports."*

## What Happens on Activation

1. Runs read-only detection via `modules/required-skills-gate.md` for `session-build-according-capablities` / `session-build-according-capabilities` and `sub-agent-creator`. Halts with **`BROKEN - Missing Required Skill(s)`** if either is missing.
2. Checks optional `ProgressCheck` status (never pretends it is installed/connected when it is not).
3. Asks **once** via the Execution Strategy Ask Window how you want to execute the work:
   - `Solo sequential`
   - `Sub-agents via sub-agent-creator`
   - `Session-build + Sub-agents`
   - `Custom answer`
4. Invokes the selected existing skill(s) (using the exact matched spelling), builds the live task checklist (`T-001`, `T-002`, ...), and executes selected tasks persistently until verified complete or honestly marked `[!] Blocked`.

## Interactive Task Commands (Mid-Run or Before Start)

You can manage the checklist at any point without losing completed progress:

- **Select specific tasks:** `"Run T-001 and T-003 only"`
- **Select all tasks:** `"Select all tasks and continue"`
- **Add new tasks:** `"Add a task to update the README"`
- **Remove a task:** `"Remove T-004"`
- **Modify a task:** `"Change T-002 to output JSON instead of CSV"`
- **Reprioritize:** `"Make T-005 P0"`
- **Pause / resume:** `"Pause"` / `"Resume"`
- **Check status:** `"Review progress"`

## Running the Automated Validator

```powershell
python D:\Skill\autonoma\scripts\validate_skill.py
```

Expected exit code: `0` with all structural and contract checks reporting `[PASS]`.
