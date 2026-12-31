# Full-Scope Review Workflow

This module defines the mandatory 10-step workflow for `progcheck`. Every review MUST cover the full project scope. Quick Review, Focused Review, and dashboard-only review modes are prohibited.

---

## Step 1: Establish Project Scope

- Identify `project-root` from the active workspace or the directory specified by the user.
- If `project-root` is a Git repository, enumerate **all local and remote branches** per [multi-branch-inspection.md](multi-branch-inspection.md) so the review covers the whole codebase across branches, not only `main`/`master`.
- Check whether the project is accessible. If the project root or critical files cannot be read, stop immediately, report the exact access gap, and ask the user for access. Never fabricate inspection results.
- Locate all available requirement sources: `README`, specifications, PRDs, design docs, issue/task lists, roadmaps, and planning notes.
- Use the project's own documented intended scope as the source of truth. If the user specifies a milestone, release, or sub-project root, constrain scope to that documented target while still inspecting its full implementation and verification evidence.

## Step 2: Inspect Requirements and Project Files

- Read requirement documents and extract concrete, testable deliverables.
- Distinguish mandatory requirements from optional enhancements, future ideas, or nice-to-haves. Never classify optional enhancements as mandatory remaining tasks.
- If a requirement is ambiguous or undocumented, mark it as unconfirmed rather than inventing a requirement.
- Map the project directory structure to locate source modules, configuration, entry points, tests, and build scripts.

## Step 3: Inspect Actual Implementation

For every requirement or feature in scope (across the whole codebase and all discovered local/remote branches per [multi-branch-inspection.md](multi-branch-inspection.md)):
- Read the actual implementation code — do not stop at filenames, directory names, class/function signatures, or UI stubs.
- Trace imports, call chains, data flow, state management, configuration wiring, and external/internal integration points.
- Flag placeholders, `TODO`/`FIXME` comments, stubbed handlers, hardcoded mock data, and dead/unwired code.
- Never assume a feature is complete merely because a file or declaration exists.

## Step 4: Verify Completed Functionality

Gather concrete verification evidence before marking any task `completed`:
- **Tests:** Run relevant test suites when safe and permitted, or inspect verifiable test execution logs/results. Never claim tests ran unless you observed them run.
- **Builds:** Check build/compile/lint outputs when applicable to confirm the implementation integrates without errors.
- **Runtime evidence:** Inspect runtime logs, CLI execution output, UI/API responses, or verifiable artifacts. Never claim runtime verification without observed runtime evidence.
- **Insufficient evidence:** If code appears implemented and wired, but tests/builds/runtime behavior cannot be verified, do NOT mark it `completed`. Classify it as `needs_verification` and record exactly what must be checked.

## Step 5: Classify Tasks

Assign each task to exactly one status:

| Status | Criteria | Required Fields |
| :--- | :--- | :--- |
| `completed` | Implemented, wired, and supported by sufficient verification evidence. | `evidence` + `verification` details |
| `remaining` | Required functionality is missing, stubbed, unwired, or only partly implemented. | Specific description of what is missing + relevant file/module paths |
| `needs_verification` | Implementation appears to exist, but evidence is insufficient to confirm it works. | Specific `what_needs_checking` instructions |

Additional classification rules:
- Group tasks under clear `category` / `feature` names when grouping improves readability.
- Assign deterministic, actionable task IDs (e.g., `TASK-001`, or preserve existing IDs from prior `progress.json`).
- Identify **genuine task dependencies** (`dependencies`) only when one task actually blocks or must precede another. Do not invent artificial dependencies.
- Keep descriptions specific enough that a developer can act on them without guessing.

## Step 6: Reconcile Previous Progress Records

- Check `project-root/docs/progress/` for existing `progress.json`, `progress-history.json`, `progress.md`, and `progress.html`.
- If prior records exist, follow [../data/merge-and-history.md](../data/merge-and-history.md) to:
  - Preserve stable task IDs.
  - Preserve unresolved tasks (`remaining` and `needs_verification`).
  - Update statuses only when newly inspected evidence supports the change.
  - Merge newly discovered required tasks without creating duplicates.
- Never trust an old checklist without reinspecting the latest project state.

## Step 7: Resolve Required User Preferences Through the Asking Window

- Follow [../interaction/asking-window.md](../interaction/asking-window.md) to collect user preferences before finalizing calculations and generating outputs.
- Batch related questions efficiently and never ask for information already known from the workspace or user prompt.
- Required per-project / per-review decisions:
  1. **Progress calculation method** (for each project): Equal task weighting, Weighted task progress, or Feature-based progress. (If Weighted is selected and weights are not yet defined, collect weights from the user — never invent weights.)
  2. **Dashboard complexity** (for each project): Simple, Standard, or Detailed (with an auto-recommended option based on task/feature count).
  3. **Review history handling** (asked each time when existing progress/history records exist): Preserve previous review history, Keep only the latest state, or Keep the latest dashboard and archive previous reviews.

## Step 8: Update Canonical Task Data

- Compute progress statistics strictly according to [../data/progress-calculation.md](../data/progress-calculation.md).
- Clearly separate verified completion statistics (`completed` count and percentage) from `needs_verification` and any weighted/estimated percentage.
- Assemble the complete, schema-compliant `progress.json` object per [../data/schema.md](../data/schema.md).

## Step 9: Generate Synchronized HTML, JSON, Markdown, and History Files

Write all outputs automatically to `project-root/docs/progress/` (creating the directory if needed):
1. `progress.json` — canonical structured data source.
2. `progress-history.json` — updated according to the user's selected history mode.
3. `progress.md` — generated human-readable checklist derived strictly from `progress.json`.
4. `progress.html` — generated read-only HTML dashboard derived strictly from `progress.json` using [../dashboard/dashboard-spec.md](../dashboard/dashboard-spec.md) and [../dashboard/templates/progress-template.html](../dashboard/templates/progress-template.html).

Never modify application source code, config, or requirement files during this step.

## Step 10: Validate the Generated Outputs

Before finishing, verify every generated file:
- `progress.json` and `progress-history.json` are valid JSON and conform to [../data/schema.md](../data/schema.md).
- `progress.md` and `progress.html` reflect the exact same task IDs, counts, statuses, calculations, and review metadata as `progress.json` (zero drift).
- `progress.html` is a complete, self-contained, genuine HTML document with no task-editing controls (read-only).
- No `needs_verification` task is counted or displayed as verified completion.
- Any unresolved limitations, unverified areas, or skipped questions/assumptions are recorded honestly in `progress.json` and summarized in the final response.
