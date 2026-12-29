# Task Handoff Specification

Every handoff between skills (or between a user/agent and a skill) must be recorded as a JSON file at `.showcase-workspace/handoffs/HANDOFF-<task_id>.json` (or an equivalent Markdown block using the exact same 9 fields).

## Required Fields

| Field | Type | Description |
| :--- | :--- | :--- |
| `task_id` | string | Unique task identifier (format: `TASK-<SKILL-CODE>-<NNN>`, e.g., `TASK-UI-001`). |
| `assigned_skill` | string | Exact kebab-case name of the target skill folder (e.g., `ui-ux-design`). |
| `objective` | string | Single concise sentence describing what this task must achieve. |
| `required_inputs` | array of strings | Paths or explicit artifacts the assigned skill must read first. |
| `expected_outputs` | array of strings | Exact file paths or deliverables the skill must produce or update. |
| `dependencies` | array of strings | Upstream `task_id` values or skill outputs that must exist before starting. Use `[]` if none. |
| `completion_criteria` | array of strings | Measurable, checkable pass conditions confirming the task is done. |
| `status` | enum | One of: `pending`, `in_progress`, `blocked`, `review_required`, `completed`, `cancelled`. |
| `blockers` | array of strings | Open issues, missing owner inputs, or failed upstream checks preventing completion. Use `[]` if none. |

## Optional Traceability Fields

| Field | Type | Description |
| :--- | :--- | :--- |
| `created_from` | string | Calling skill name or `user` that initiated the handoff. |
| `updated_at` | string | ISO-8601 timestamp of the latest status update. |
| `notes` | string | Brief context for the receiving agent (no undocumented requirements). |

## Canonical JSON Template

```json
{
  "task_id": "TASK-CNT-001",
  "assigned_skill": "content-development",
  "objective": "Draft verified showcase copy for the application landing page using extracted repository evidence.",
  "required_inputs": [
    ".showcase-workspace/project-brief.json"
  ],
  "expected_outputs": [
    ".showcase-workspace/content-deck.md"
  ],
  "dependencies": [
    "TASK-PA-001"
  ],
  "completion_criteria": [
    "Every feature claim maps to a verified item in project-brief.json",
    "Missing download or install links use explicit owner_input_required placeholders",
    "Section headings match the planned showcase page sections",
    "Readability and length limits are satisfied for hero and card summaries"
  ],
  "status": "pending",
  "blockers": [],
  "created_from": "project-analysis",
  "updated_at": "2026-01-01T00:00:00Z",
  "notes": "Focus on concise user-facing benefits rather than API documentation."
}
```

## Status Lifecycle

- `pending` - Handoff created; assigned skill has not started.
- `in_progress` - Assigned skill is actively working.
- `blocked` - Cannot proceed because a required input, dependency, or owner decision is missing. Must populate `blockers`.
- `review_required` - Draft output exists, but contains `owner_input_required` items or unresolved conflicts needing human review.
- `completed` - All `completion_criteria` verified and expected outputs written.
- `cancelled` - No longer needed (explain reason in `notes`).

## Handoff Rules

1. Never pass undocumented requirements only in chat; write them into `objective`, `required_inputs`, or `notes`.
2. A skill receiving a handoff must verify every file in `required_inputs` exists before marking `status` as `in_progress`.
3. A skill may mark `status` as `completed` only after running its own validation criteria.
4. When creating follow-up work for another skill, emit a new handoff record with a unique `task_id` rather than mutating a completed handoff.
