# Progress Calculation Rules

Ask the user which calculation method to use for each project (via the Asking Window in Step 7). Never fabricate weights or misrepresent unverified work as completed.

---

## Core Principle: Verified Completion vs. Estimated Progress

1. **Verified Completion** includes **ONLY** tasks with `status === "completed"`.
2. **Needs Verification** tasks (`status === "needs_verification"`) MUST NEVER be counted as verified completion. They remain outstanding work until verified.
3. Always display **task completion counts** (`completed_count / total_tasks`, `remaining_count`, `needs_verification_count`) separately from any percentage or weighted estimate.

---

## Supported Calculation Methods

### 1. Equal Task Weighting (`equal`)
- Every task in `tasks` has equal weight (`1`).
- Formulas (when `total_tasks > 0`; if `0`, all percentages are `0.0`):
  - `verified_completion_pct = round((completed_count / total_tasks) * 100, 1)`
  - `needs_verification_pct = round((needs_verification_count / total_tasks) * 100, 1)`
  - `remaining_pct = round((remaining_count / total_tasks) * 100, 1)`
  - `estimated_progress_pct = null` (not applicable when using exact equal task counts).

### 2. Weighted Task Progress (`weighted`)
- **Strict rule: Never invent task weights.**
- Weights may come ONLY from:
  - Explicit weights provided by the user during the review, OR
  - Explicit, documented numeric weights in the project's own requirements/planning files (with `weights_source: "documented"`).
- If the user selects `weighted` and weights are missing for some or all tasks:
  - Ask the user to supply the weights (or confirm falling back to `equal` for un-weighted tasks).
  - If the user still skips providing weights, fall back to `equal` and record that fallback in `review.assumptions` and `calculation.notes`.
- Formulas (when `sum(weights) > 0`):
  - `verified_completion_pct = round((sum(weight of completed tasks) / sum(all task weights)) * 100, 1)`
  - `needs_verification_pct = round((sum(weight of needs_verification tasks) / sum(all task weights)) * 100, 1)`
  - `remaining_pct = round((sum(weight of remaining tasks) / sum(all task weights)) * 100, 1)`
  - Keep raw counts (`completed_count`, `remaining_count`, `needs_verification_count`) clearly visible alongside weighted percentages.

### 3. Feature-Based Progress (`feature_based`)
- Tasks are grouped by `category` (feature area).
- For each category `c` with `total_c > 0`:
  - `category_verified_pct[c] = (completed_c / total_c) * 100`
- Overall project progress is the unweighted mean across all non-empty categories (unless the user explicitly provides feature weights):
  - `verified_completion_pct = round(mean(category_verified_pct[c]), 1)`
  - `needs_verification_pct = round(mean((needs_verification_c / total_c) * 100), 1)`
  - `remaining_pct = round(mean((remaining_c / total_c) * 100), 1)`
- Also report raw task counts (`completed_count / total_tasks`) so the user sees both feature-level balance and raw task totals.
