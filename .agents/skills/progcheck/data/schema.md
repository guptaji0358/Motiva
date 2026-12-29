# Structured Data Architecture & Synchronization

`progcheck` uses a **hybrid data architecture** rooted in `project-root/docs/progress/`. All four files are generated from a single canonical source so they never drift or contradict each other.

---

## Output Files (`project-root/docs/progress/`)

| File | Role | Source of Truth |
| :--- | :--- | :--- |
| `progress.json` | Canonical structured data source for the latest project state | Primary canonical model |
| `progress-history.json` | Review history log and task-status change timeline | Updated from `progress.json` + prior history |
| `progress.md` | Human-readable Markdown checklist | Generated strictly from `progress.json` |
| `progress.html` | Primary user-facing, read-only HTML dashboard | Generated strictly from `progress.json` (+ `progress-history.json` summary if available) |

**Synchronization rule:** Never edit `progress.md` or `progress.html` with independent task data. Every task ID, title, status, category, evidence note, dependency, statistic, and review timestamp in `progress.md` and `progress.html` MUST match `progress.json` exactly.

---

## Canonical Schema: `progress.json`

```json
{
  "schema_version": "2.0.0",
  "project": {
    "name": "string",
    "root_path": "string",
    "scope": "string"
  },
  "review": {
    "review_id": "rev-YYYYMMDD-HHMMSS",
    "reviewed_at": "ISO-8601 timestamp",
    "history_mode": "preserve | latest_only | archive",
    "dashboard_complexity": "simple | standard | detailed",
    "theme": "light | dark | auto",
    "interaction_mode": "asking_window | plain_text | conversational | skipped_defaults",
    "assumptions": ["string"],
    "limitations": ["string"]
  },
  "calculation": {
    "method": "equal | weighted | feature_based",
    "verified_completion_pct": 0.0,
    "estimated_progress_pct": null,
    "needs_verification_pct": 0.0,
    "remaining_pct": 0.0,
    "weights_source": "none | user_provided | documented",
    "notes": "string"
  },
  "statistics": {
    "total_tasks": 0,
    "completed_count": 0,
    "remaining_count": 0,
    "needs_verification_count": 0,
    "categories": [
      {
        "name": "string",
        "total": 0,
        "completed": 0,
        "remaining": 0,
        "needs_verification": 0,
        "verified_completion_pct": 0.0
      }
    ]
  },
  "tasks": [
    {
      "id": "TASK-001",
      "title": "string",
      "description": "string",
      "status": "completed | remaining | needs_verification",
      "category": "string",
      "branch": "string or null",
      "weight": null,
      "evidence": [
        {
          "type": "code | test | build | runtime | doc",
          "location": "relative/path/to/file.ext",
          "detail": "string"
        }
      ],
      "verification": {
        "verified": false,
        "method": "test_run | build_check | runtime_observation | static_inspection | none",
        "detail": "string",
        "what_needs_checking": "string or null"
      },
      "dependencies": [
        {
          "task_id": "TASK-000",
          "reason": "string"
        }
      ],
      "first_seen_review_id": "rev-YYYYMMDD-HHMMSS",
      "last_updated_review_id": "rev-YYYYMMDD-HHMMSS"
    }
  ],
  "branches": [
    {
      "name": "main",
      "ref_type": "local | remote",
      "commit_sha": "abc1234",
      "is_default": true,
      "synced_refs": ["origin/main"],
      "statistics": {
        "total_tasks": 0,
        "completed_count": 0,
        "remaining_count": 0,
        "needs_verification_count": 0,
        "verified_completion_pct": 0.0
      },
      "tasks": []
    }
  ]
}
```

### Field Rules
- `status` MUST be one of `completed`, `remaining`, `needs_verification`.
- `verification.verified` MUST be `true` ONLY when `status === "completed"`. For `needs_verification` and `remaining`, `verification.verified` MUST be `false`.
- `verification.what_needs_checking` MUST be non-empty whenever `status === "needs_verification"`.
- `weight` MUST be `null` unless `calculation.method === "weighted"` and the user or project docs explicitly provided the weight. Never invent weights.
- `dependencies` MUST only reference valid `id` values present in `tasks` (or note an external blocker in `description` if outside task scope).

---

## History Schema: `progress-history.json`

```json
{
  "schema_version": "2.0.0",
  "project_name": "string",
  "history_mode": "preserve | latest_only | archive",
  "reviews": [
    {
      "review_id": "rev-YYYYMMDD-HHMMSS",
      "reviewed_at": "ISO-8601 timestamp",
      "scope": "string",
      "calculation_method": "equal | weighted | feature_based",
      "statistics": {
        "total_tasks": 0,
        "completed_count": 0,
        "remaining_count": 0,
        "needs_verification_count": 0,
        "verified_completion_pct": 0.0
      },
      "status_changes": [
        {
          "task_id": "TASK-001",
          "title": "string",
          "from_status": "remaining | needs_verification | null",
          "to_status": "completed | remaining | needs_verification",
          "reason": "string"
        }
      ],
      "archive_path": "string or null"
    }
  ]
}
```

---

## Generated Markdown Checklist: `progress.md`

`progress.md` is a clean, readable Markdown projection of `progress.json` containing:
1. Header with project name, scope, `reviewed_at`, `review_id`, and link/reference to `progress.html`.
2. Summary statistics table (Completed, Remaining, Needs verification, Total, Verified Completion %, and Calculation Method).
3. **Completed** section (`- [x] **TASK-ID: Title** — evidence summary`).
4. **Remaining Tasks** section grouped by `category` (`- [ ] **TASK-ID: Title** — what is missing & file/module`).
5. **Needs Verification** section (`- [ ] **Needs verification: TASK-ID: Title** — what must be checked`).
6. **Task Dependencies** section (included only when `dependencies` exist).
7. **Branch Breakdown** section (included when `branches[]` contains multiple local/remote branches, summarizing each branch's status and tasks).

If a section has zero items, state so plainly. Do not include audit scores, health grades, or timelines.
