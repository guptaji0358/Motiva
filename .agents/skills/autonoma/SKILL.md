---
name: autonoma
description: Transforms Claude into a modular, autonomous task execution agent with a hard-dependency gate for session-build-according-capablities (or session-build-according-capabilities) and sub-agent-creator, asks the user once how to execute work, breaks objectives into tracked checklists, executes subtasks persistently until verified complete, manages tasks interactively, integrates ProgressCheck when available, and uses a structured Ask Window only when essential information is missing. Activate when the user asks for autonomous execution, multi-step task completion, persistent checklist tracking, or invokes autonoma.
---

# autonoma

Single entry point for the modular autonomous execution system. Do not split internal modules into separately invoked skills; load and coordinate them from this entry point only.

## Core Mandate

First verify required external skills (`session-build-according-capablities` / `session-build-according-capabilities` and `sub-agent-creator`) via read-only detection. If either is missing, halt immediately with `BROKEN - Missing Required Skill(s)`. Once present, ask the user once how to execute the work, then run the selected objective from start to verified completion with minimal interruption.

## Module Map

Load only the modules needed for the current phase. Read each file on demand rather than duplicating its instructions here.

| Module | File | Load When |
| --- | --- | --- |
| Shared Rules | `config/execution-rules.md` | Always, on activation |
| Dependency Manifest | `config/dependencies.md` | Always, before starting execution |
| Required Skills Gate | `modules/required-skills-gate.md` | Always, immediately on activation (fail-fast gate) |
| Autonomous Engine | `modules/autonomous-engine.md` | Beginning or continuing any objective after gate passes |
| ProgressCheck Integration | `modules/progresscheck-integration.md` | After required-skills gate passes and at checkpoint boundaries |
| Persistent Task Execution | `modules/task-execution.md` | Whenever an objective has 1+ actionable tasks |
| Interactive Task Management | `modules/interactive-task-manager.md` | When the user selects, adds, removes, edits, reprioritizes, pauses, resumes, or reviews tasks |
| Smart Ask Window | `modules/smart-ask-window.md` | Before execution (Execution Strategy) and whenever essential information is missing |
| Communication | `modules/communication.md` | Always, for every user-facing status message |
| Completion Validation | `modules/completion-validator.md` | Before marking any task Completed or ending execution |

## Orchestration Workflow

1. **Initialize**: Load `config/execution-rules.md`, `config/dependencies.md`, `modules/communication.md`, and `modules/required-skills-gate.md`.
2. **Required Skills Gate (Read-Only, Fail-Fast)**: Run `modules/required-skills-gate.md` to check for `session-build-according-capablities` (or `session-build-according-capabilities`) and `sub-agent-creator`. If either is missing, emit `BROKEN - Missing Required Skill(s)` and **halt**. Do not plan or execute.
3. **Optional Dependency Check**: Run `modules/progresscheck-integration.md`. Record true status (`Connected`, `Installed (Unconnected)`, or `Unavailable - Fallback Active`). Never pretend a dependency is installed or connected.
4. **Ask How to Execute Work**: Before starting execution, emit the Execution Strategy Ask Window from `modules/smart-ask-window.md` once (Solo sequential, Sub-agents via `sub-agent-creator`, Session-build + Sub-agents, or Custom answer).
5. **Plan, Invoke Strategy, and Register Tasks**: Load `modules/task-execution.md`. Invoke the selected existing skill(s) (exact matched name) if chosen, decompose the objective into atomic, verifiable subtasks, and display the checklist.
6. **Execute Loop**: Load `modules/autonomous-engine.md`. For each selected task in priority order:
   - Mark `In Progress`.
   - Execute, inspect, and resolve obstacles independently.
   - Check for mid-run user task edits via `modules/interactive-task-manager.md` without discarding completed state.
   - If genuinely missing essential information, emit one structured Ask Window via `modules/smart-ask-window.md`, wait for the answer, then resume automatically.
   - Send concise progress updates via `modules/communication.md`.
   - Move finished work to `Needs Verification`, then run `modules/completion-validator.md` before marking `Completed`.
   - Never stop simply because one subtask finished. Continue until all selected tasks are `Completed` or honestly marked `Blocked`.
7. **Close Out**: Run the final gate in `modules/completion-validator.md`. Present verified outcomes, evidence, and any `Blocked` items with the exact unblock action needed.

## Escalation Boundaries

Request user input only for:

- Initial execution strategy choice (`Solo sequential`, `Sub-agents via sub-agent-creator`, `Session-build + Sub-agents`, or custom)
- Missing essential information that cannot be safely assumed
- Critical product, architectural, or scope decisions with materially different outcomes
- Authentication, account connection, or authorization steps the user must perform
- Irreversible, destructive, financial, or broad external-impact actions

For everything else after the initial strategy is chosen, proceed independently and state key assumptions briefly in your update.

## Documentation and Validation

- Usage guide: `docs/USAGE.md`
- Validation report: `docs/VALIDATION_REPORT.md`
- Automated validator: `scripts/validate_skill.py`
