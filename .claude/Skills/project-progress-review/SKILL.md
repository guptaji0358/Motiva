---
name: project-progress-review
description: Review an existing software project and report only what is completed and what remains unfinished. Use when the user asks to review, refresh, or inspect project progress.
---

# Project Progress Review

## Purpose

Inspect the current project and give the user a precise, concise view of development progress.

The output is intentionally limited to:
1. **Completed** — work that is implemented and sufficiently verified.
2. **Remaining tasks** — required work that is missing, incomplete, or still needs verification.
3. **Task dependencies** — only when a dependency affects the order of remaining work.

Do not turn this into a general project audit, project-management report, architecture review, or project-health dashboard.

## Workflow

### 1. Establish the project scope

- Inspect the project files and any requirements, specifications, issue lists, or planning notes available in the workspace.
- Use the project's own documented intended scope as the source of truth.
- If the user identifies a particular milestone, release, feature set, or directory, keep the review within that scope.
- If the project cannot be accessed, say so and ask for access or the relevant files. Do not pretend to have inspected it.

### 2. Compare intended work with actual implementation

For each requirement or feature in scope:

- Inspect the implementation, not just filenames or declarations.
- Follow relevant calls, imports, wiring, configuration, and integration points when needed.
- Use tests, build results, runtime evidence, and documentation as supporting evidence where available.
- Distinguish a feature being present in code from it being functional and verified.
- Do not assume a task is complete merely because a class, function, UI screen, placeholder, TODO, or file exists.

### 3. Classify tasks

Use only these classifications:

- **Completed:** Implemented and supported by sufficient evidence.
- **Remaining:** Required functionality is missing or only partly implemented. Describe only the unfinished portion.
- **Needs verification:** An implementation appears to exist, but available evidence is insufficient to confirm it works. Keep it visible as outstanding work, and state what needs checking.

Do not list optional enhancements as required remaining tasks. Do not invent requirements. If the requirements are unclear, label uncertain expectations as unconfirmed rather than presenting them as definite missing work.

### 4. Keep the checklist current

When reviewing again:

- Reinspect the latest project state instead of trusting an old checklist.
- Preserve existing task IDs when the user provides or maintains them.
- Move a task from Remaining to Completed only when evidence supports completion.
- Remove completed items from the Remaining section.
- Add newly discovered required work only when it is supported by project requirements or clear implementation evidence.
- Merge duplicates and keep task descriptions actionable.
- Do not silently discard unresolved tasks.

## Required output

Use this structure and no extra sections unless the user explicitly requests them:

### COMPLETED

- [x] **Task or feature** — brief evidence-based description, when useful.

### REMAINING TASKS

Group tasks by meaningful feature area only when grouping improves readability.

- [ ] **Task or feature** — what is still missing and, where useful, the relevant file/module.
- [ ] **Needs verification: Task or feature** — what must be tested or checked to confirm completion.

### TASK DEPENDENCIES

Include this section only if a remaining task genuinely depends on another task. State the dependency briefly.

If there are no completed tasks or no remaining tasks, say so plainly. Do not pad the report.

## Output rules

- Show only completed work and outstanding work.
- Do not include project health, health scores, risk ratings, overall grades, generic recommendations, architecture summaries, technology-stack summaries, timelines, estimates, or release-readiness reports.
- Do not repeat completed tasks in the remaining list.
- Do not create duplicate or overly broad checklist items.
- Keep each task specific enough that a developer can act on it.
- Include file paths only when they help locate the work.
- Be transparent about limited access, missing requirements, or unverified behavior.
- Do not modify, create, delete, rename, or refactor project files during a review.
- Do not implement tasks unless the user explicitly asks.
- Do not claim tests or runtime checks were performed unless they actually were.

## Final behavior

The user wants a clean progress checklist, not a report about the project.

Before responding, remove any section or sentence that does not help answer:
- What is done?
- What remains?
- What must be completed first, if anything?
