# Read-Only HTML Dashboard Specification

`project-root/docs/progress/progress.html` is the primary user-facing output of `progcheck`. It must be a genuine, self-contained, offline-capable HTML5 document — never a mockup, screenshot, or external-CDN-dependent page.

---

## Mandatory Content Sections

1. **Project Identification**
   - Project name, root path, reviewed scope, `review_id`, and `reviewed_at` timestamp.
2. **Overall Progress Visualization & Statistics**
   - Segmented progress bar and/or ring visualization clearly separating:
     - **Completed (Verified)** (`completed_count` / `verified_completion_pct`)
     - **Needs Verification (Unverified)** (`needs_verification_count` / `needs_verification_pct`)
     - **Remaining** (`remaining_count` / `remaining_pct`)
   - Stat cards for Total Tasks, Completed, Remaining, and Needs Verification.
   - Selected calculation method (`equal`, `weighted`, or `feature_based`) and any calculation notes.
3. **Completed Task Listings**
   - Task ID, title, category, description, supporting evidence (`evidence[]`), and verification method/details (`verification`).
4. **Remaining Task Listings**
   - Grouped by category (when helpful) or filterable, showing Task ID, title, what is missing, and relevant file/module paths.
5. **Needs Verification Listings**
   - Visually distinct from Completed tasks and explicitly labeled **"Not Verified Completion"**.
   - Displays `verification.what_needs_checking` so a developer knows exactly what to test or check.
6. **Task Dependencies** *(when applicable)*
   - Displayed when one or more tasks have `dependencies[]`, showing which task blocks which and why.
7. **Per-Branch Tabs & Sections** *(when multiple local/remote branches exist)*
   - When `branches[]` in `progress.json` contains inspected branches, render a **Branches** tab/section with per-branch selector tabs showing each branch's commit SHA, ref type (`local`/`remote`), completion statistics, and branch-specific task listings.
8. **Review Information**
   - Calculation method, history mode, interaction mode, any assumed defaults (`review.assumptions`), and any access/verification limitations (`review.limitations`).
   - Recent review history summary (from `progress-history.json`) when `detailed` complexity or history exists.

---

## Design & Navigation Rules

### Automatic Theme Selection
- Default to an adaptive, high-contrast modern theme (`auto`) that respects system light/dark preference (`prefers-color-scheme`) with clean neutral surfaces and semantic status colors:
  - Completed: Emerald/Green
  - Remaining: Slate/Amber-Orange
  - Needs Verification: Indigo/Blue-Violet (distinct from Completed!)
- You may set `data-theme="light"` or `data-theme="dark"` if the project's domain or user explicitly calls for it; otherwise keep `auto`.

### Complexity-Based Navigation
Ask the user for dashboard complexity for each project (defaulting to auto-detected):

| Complexity | Typical Project Size | Navigation & Layout |
| :--- | :--- | :--- |
| `simple` | ≤ 15 tasks, ≤ 3 categories | Single-column clean overview, compact stat bar, stacked Completed / Remaining / Needs Verification sections. No sidebar or tabs. |
| `standard` | 16–50 tasks | Top section tabs (`Overview`, `Remaining`, `Needs Verification`, `Completed`, `Dependencies`) + read-only search & category filter bar. |
| `detailed` | > 50 tasks or > 6 categories | Sticky left navigation sidebar with category jump-links, read-only search & multi-filter controls, category progress breakdown grid, dependency list, and review history timeline. |

### Strict Read-Only Rule
- **NO task-editing controls:** Do not include interactive checkboxes that toggle task status, add-task forms, delete buttons, edit modals, drag-and-drop boards, or localStorage state mutations for task data.
- Read-only viewing controls (search, status/category filter, section tabs, expand/collapse evidence details) are permitted and encouraged.

---

## Generation & Synchronization Method

Use [templates/progress-template.html](templates/progress-template.html) to generate `project-root/docs/progress/progress.html`:
1. Read `templates/progress-template.html`.
2. Replace the `<script id="progress-data" type="application/json">` payload with the exact JSON from `project-root/docs/progress/progress.json`.
3. Replace the `<script id="history-data" type="application/json">` payload with the exact JSON from `project-root/docs/progress/progress-history.json` (or `{"reviews":[]}` if none).
4. Write the resulting HTML to `project-root/docs/progress/progress.html`.
5. Update `<title>` to `<Project Name> — Project Progress Dashboard`.

Because the template renders directly from the embedded canonical JSON, `progress.html` is guaranteed to stay 100% synchronized with `progress.json`.
