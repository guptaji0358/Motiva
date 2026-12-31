---
name: progcheck
description: Conduct a full-scope, evidence-based review of a software project and generate synchronized, read-only progress outputs (HTML dashboard, JSON canonical store, Markdown checklist, and review history). Use when the user asks to review, refresh, or inspect project progress.
---

# ProgCheck

## Purpose

Inspect the complete project in scope and produce a precise, evidence-based view of development progress across three strict classifications:

1. **Completed** — implemented and supported by sufficient verification evidence.
2. **Remaining** — required functionality that is missing or only partly implemented.
3. **Needs verification** — implementation appears to exist, but available evidence is insufficient to confirm it works.

The primary user-facing deliverable is a synchronized, read-only HTML dashboard at `project-root/docs/progress/progress.html`, backed by a canonical JSON model (`progress.json`), a generated Markdown checklist (`progress.md`), and a review history log (`progress-history.json`).

**Scope boundary:** This skill must NOT become a general project audit, project-management system, architecture review, or project-health report. Do not include health scores, risk ratings, overall grades, generic recommendations, architecture summaries, technology-stack summaries, timelines, or release-readiness reports.

## Modular Architecture

Read and follow the dedicated instruction modules as directed by the workflow:

| Module | Responsibility | File |
| :--- | :--- | :--- |
| Review Workflow | 10-step full-scope inspection, verification, and classification rules | [workflows/review-workflow.md](workflows/review-workflow.md) |
| Multi-Branch Inspection | Whole-codebase & all local/remote branch inspection rules | [workflows/multi-branch-inspection.md](workflows/multi-branch-inspection.md) |
| Asking Window | Default interactive preference collection and 3 fallback modes | [interaction/asking-window.md](interaction/asking-window.md) |
| Data Schema & Sync | Canonical `progress.json`, `progress.md`, `progress-history.json` schemas and sync rules | [data/schema.md](data/schema.md) |
| Progress Calculation | Equal, weighted, and feature-based calculation rules | [data/progress-calculation.md](data/progress-calculation.md) |
| Merge & History | Smart reconciliation, ID preservation, and history handling modes | [data/merge-and-history.md](data/merge-and-history.md) |
| Dashboard Spec | Read-only HTML dashboard requirements, auto-theme, and complexity navigation | [dashboard/dashboard-spec.md](dashboard/dashboard-spec.md) |
| HTML Template | Self-contained, read-only HTML/CSS/JS dashboard template | [dashboard/templates/progress-template.html](dashboard/templates/progress-template.html) |

## Review Policy

- **Always perform a full project-scope review.** Do not offer or execute Quick Review, Focused Review, or dashboard-only review modes.
- If the user identifies a specific project root or documented milestone/release scope, inspect the full scope of that target rather than skipping implementation verification.
- **Automatic documentation updates:** Create and update files inside `project-root/docs/progress/` automatically without asking for approval on each file write. This permission applies **only** to `docs/progress/` documentation files.

## 10-Step Review Workflow

Execute these steps in order (detailed rules in [workflows/review-workflow.md](workflows/review-workflow.md)):

1. **Establish project scope** — Locate the project root, documented requirements, specs, issue lists, planning notes, and all local/remote Git branches (per [workflows/multi-branch-inspection.md](workflows/multi-branch-inspection.md)). Verify access.
2. **Inspect requirements and project files** — Extract concrete, documented requirements. Never invent requirements.
3. **Inspect actual implementation** — Trace calls, imports, wiring, configuration, and integration points; never rely on filenames or declarations alone.
4. **Verify completed functionality** — Gather test results, build outputs, and runtime evidence.
5. **Classify tasks** — Assign `completed`, `remaining`, or `needs_verification`, plus genuine task dependencies and feature/category groupings.
6. **Reconcile previous progress records** — Inspect existing `docs/progress/` files (if present) and perform smart merging per [data/merge-and-history.md](data/merge-and-history.md).
7. **Resolve required user preferences through the Asking Window** — Collect dashboard complexity, progress calculation method, and (when prior records exist) history handling per [interaction/asking-window.md](interaction/asking-window.md).
8. **Update canonical task data** — Build and validate `progress.json` (and weights/calculations per [data/progress-calculation.md](data/progress-calculation.md)).
9. **Generate synchronized HTML, JSON, Markdown, and history files** — Write `progress.json`, `progress-history.json`, `progress.md`, and `progress.html` from the single canonical model per [data/schema.md](data/schema.md) and [dashboard/dashboard-spec.md](dashboard/dashboard-spec.md).
10. **Validate the generated outputs** — Verify JSON validity, schema consistency, synchronization across all 4 files, read-only dashboard behavior, and honest reporting of any gaps.

## Strict Operational Boundaries

1. **Never claim that tests were executed unless they actually were** in this review or directly observed in verifiable output.
2. **Never claim runtime verification without runtime evidence.**
3. **Never classify a feature as completed merely because its file, class, function, UI screen, placeholder, TODO, or declaration exists.**
4. **Never invent requirements.** If expectations are unclear, label them as unconfirmed rather than presenting them as definite missing work.
5. **Never classify optional enhancements as mandatory remaining tasks.**
6. **Never silently discard unresolved tasks or historical records.**
7. **Never modify, create, delete, rename, or refactor application source code, configuration, requirements, or other project files** during a review (only `docs/progress/` files may be written).
8. **Never implement remaining tasks** during a review unless the user explicitly asks in a separate instruction.
9. **Never pretend to have accessed an unavailable project.** If the project or key files cannot be accessed, state the exact gap and stop.
10. **Never present `Needs verification` tasks as verified completion.**

## Final Response Behavior

After a successful review:
- **Do not repeat the full checklist in chat.**
- Direct the user to `docs/progress/progress.html` as the primary review output.
- Report the exact generated file locations (`progress.html`, `progress.json`, `progress.md`, `progress-history.json`, and any archive path if used).
- Report a brief high-level count summary (Completed, Remaining, Needs verification) and any failures, unverified areas, or limitations honestly.
