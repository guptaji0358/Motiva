# Smart Merging & Review History Rules

Every review reinspects the latest project state from scratch, then reconciles those findings against any existing files in `project-root/docs/progress/`.

---

## Smart Merging Rules (Step 6)

When `progress.json` (or legacy `progress.md` / `progress.html`) already exists:

1. **Inspect existing records first:** Read `progress.json` and `progress-history.json` (if present). If only an older `progress.md` exists without `progress.json`, parse its tasks and IDs as the baseline.
2. **Preserve stable task IDs:** Match newly inspected tasks to saved tasks by ID, title, or module/requirement correspondence, and keep the existing `id` (e.g., `TASK-004`). Preserve `first_seen_review_id`.
3. **Preserve unresolved tasks:** Never silently drop a saved `remaining` or `needs_verification` task.
   - If it is still unfinished or unverified in the latest codebase, keep it in `tasks` with updated evidence.
   - Only mark it `completed` if newly inspected implementation and verification evidence prove completion.
   - Only remove a previously saved task if documented requirements were explicitly deleted/descoped in the project; if removed, record the reason in `progress-history.json` `status_changes`.
4. **Update statuses only with evidence:**
   - `remaining` → `completed`: requires implementation + verification evidence.
   - `remaining` → `needs_verification`: implementation now exists, but verification evidence is insufficient.
   - `completed` → `remaining` or `needs_verification`: regression or broken wiring detected during reinspection.
5. **Merge newly discovered tasks without duplicates:**
   - Assign new sequential IDs (e.g., continuing from the highest existing `TASK-NNN`) to newly discovered required work.
   - Merge duplicate entries that refer to the same requirement/deliverable into a single actionable task, keeping the earliest stable ID.

---

## Review History Handling Modes

When prior progress or history records exist, ask the user in Step 7 which mode to apply:

### 1. Preserve Previous Review History (`preserve`) — *Recommended*
- Read existing `progress-history.json` (or initialize it from prior `progress.json` if missing).
- Append a new entry to `reviews[]` containing `review_id`, `reviewed_at`, `scope`, `calculation_method`, `statistics`, and `status_changes` (comparing previous `progress.json` task statuses to the current review).
- Never delete prior entries.

### 2. Keep Only the Latest State (`latest_only`)
- Only use this mode when the user explicitly selects it.
- Overwrite `progress-history.json` so `reviews[]` contains only the single current review entry (with `status_changes` still noting changes relative to the immediately preceding review if available, or empty if reset).
- Do not create archive files.

### 3. Keep Latest Dashboard and Archive Previous Reviews (`archive`)
- Before overwriting `progress.json`, `progress.md`, and `progress.html` with the new review:
  - Copy the previous review's `progress.json` and `progress.html` (if present) into `project-root/docs/progress/archive/<previous-review_id>/` (e.g., `docs/progress/archive/rev-20261201-101500/progress.json` and `progress.html`).
- Update `progress.json`, `progress.md`, and `progress.html` with the latest review.
- Append the new review entry to `progress-history.json` `reviews[]` and set `archive_path` on the archived previous review entry to its relative archive directory.
