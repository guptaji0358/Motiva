# Interactive Asking Window

The **Asking Window** is the default interaction method for resolving user preferences during Step 7 of a review. Do not force a fixed interaction method if the user prefers otherwise or if the host environment does not support structured question widgets.

---

## Core Design Principles

1. **Present structured questions** using the host's structured question tool (e.g., `ask_question` or equivalent interactive prompt UI).
2. **Provide selectable options** with a clear `(Recommended)` default based on what you observed in the project.
3. **Support custom answers** (free-text / "Other") so the user is never boxed into preset choices.
4. **Allow multiple selections** where appropriate (for example, choosing optional dashboard sections or filtering/grouping preferences).
5. **Make it easy to skip optional questions** — clearly mark optional questions or include a "Skip / Use recommended default" option.
6. **Batch related questions efficiently** — ask all required project-review preferences in a single Asking Window turn whenever possible rather than interrupting repeatedly.
7. **Avoid asking for information already available** — if the user already specified a preference in their prompt (e.g., "use equal weighting and preserve history") or if it is unambiguously determined from the workspace (e.g., no prior history exists, so history-handling is not needed), do not ask that question again.

---

## Standard Questions to Resolve

### Required Per-Project Questions (when not already specified)

1. **Progress Calculation Method** *(Required per project)*
   - `Equal task weighting (Recommended for most projects)` — each task contributes equally (`1 / total_tasks`).
   - `Weighted task progress` — tasks use user-defined weights (if selected, follow up to collect weights from the user or use explicitly documented weights; **never invent weights**).
   - `Feature-based progress` — computes completion per feature/category and aggregates across features.
   - *(Optional skip)* `Use default (Equal task weighting)`

2. **Dashboard Complexity** *(Required per project)*
   - Suggest the complexity that best fits the inspected project size:
     - `Simple` — compact single-view layout (recommended for small projects, e.g., ≤ 15 tasks and ≤ 3 categories).
     - `Standard` — sectioned layout with category grouping and read-only status/search filters (recommended for medium projects, e.g., 16–50 tasks).
     - `Detailed` — full navigation sidebar, category breakdown cards, dependency view, and history timeline (recommended for large/multi-module projects, e.g., > 50 tasks or > 6 categories).
   - *(Optional skip)* `Use auto-detected complexity`

### Required Per-Review Question (only when existing `docs/progress/` records exist)

3. **Review History Handling** *(Asked each time prior progress/history exists)*
   - `Preserve previous review history (Recommended)` — keep all prior review entries in `progress-history.json` and append the new review snapshot.
   - `Keep only the latest state` — reset `progress-history.json` to contain only the current review state (only do this when explicitly chosen by the user).
   - `Keep the latest dashboard and archive previous reviews` — keep `progress.html` / `progress.json` reflecting the latest review, and save a timestamped snapshot of the previous review in `docs/progress/archive/` plus an archive pointer in `progress-history.json`.

### Optional Questions (skip if unnecessary)

- **Scope clarification** — only if multiple sub-projects or ambiguous milestone docs exist and the user didn't specify.
- **Custom visual theme override** — only if the user might want to override the auto-selected theme; otherwise auto-select a clean theme automatically.

---

## Fallback & Alternative Interaction Modes

If the user dislikes the Asking Window, expresses frustration with structured prompts, or if the Asking Window tool is unavailable in the current environment, support these three alternatives seamlessly:

1. **Offer other interaction methods:**
   Let the user know they can switch to:
   - **Plain-text numbered options** in chat (replying with numbers like `1a, 2b, 3a` or short phrases).
   - **Conversational Q&A** (free-form natural language answers).
   - **Pre-configured preferences** (reading a user-provided preference note in their prompt).
2. **Automatically switch to another method:**
   If the Asking Window tool fails, is unsupported, or the user rejects/dismisses it, immediately fall back to concise **plain-text numbered options** in a single message without retrying the rejected widget.
3. **Skip questioning and proceed with reasonable assumptions:**
   If the user asks to skip questions (e.g., "just run it", "skip questions", "use defaults"), proceed immediately with reasonable defaults:
   - Calculation method: `equal` (Equal task weighting).
   - Dashboard complexity: auto-detected from task/category count.
   - History handling (when prior records exist): `preserve` (Preserve previous review history — safest non-destructive default, never silently discarding history).
   - Record every assumed preference explicitly in `progress.json` under `review.assumptions` and mention it briefly in the final summary.
