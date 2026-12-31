---
name: content-development
description: Draft clear, concise, user-facing copy for an application showcase website strictly grounded in verified repository evidence. Use when writing hero headlines, taglines, feature descriptions, tech stack summaries, project card blurbs, privacy notes, calls to action, or owner-reserved placeholders for unpublished download or install details.
---

# Content Development

Produce accurate, scannable showcase copy in `.showcase-workspace/content-deck.md` without inventing features, metrics, or unverified distribution details.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/content-deck.md`.
- **Does**: Write all user-facing showcase text (index card copy, hero, overview, features, highlights, stack summary, privacy/colophon notes, CTA labels, and explicit placeholders for missing owner inputs).
- **Does not**: Invent unverified capabilities, write exhaustive API/technical manuals, alter `project-brief.json`, build HTML/CSS/JS, or create fake download/install URLs.

## When to Use

- Writing initial copy for a new application showcase website.
- Tightening, rewriting, or refreshing existing showcase text after an app update.
- Converting dry repository README content into clean user-facing showcase copy.

## Inputs

- **Required**: `.showcase-workspace/project-brief.json` (or equivalent verified fact sheet supplied directly).
- **Optional**: `.showcase-workspace/research-notes.md`, `.showcase-workspace/asset-manifest.json` (for caption alignment), existing site tone examples.

## Outputs

- `.showcase-workspace/content-deck.md` containing:
  - `meta`: `status` (`draft`, `review_required`, or `approved`), `tone_profile`, `source_brief_status`.
  - `project_index_card`: Category badge, title, 1 to 2 sentence summary (max ~28 words), attribution line (only if verified), and CTA label (`Open <App>`).
  - `navigation_anchors`: 4 to 6 concise anchor labels matching actual page sections.
  - `hero`: App name, concise tagline, 1 to 2 sentence intro, primary CTA (or `owner_input_required` notice), secondary CTA (only if verified link exists).
  - `overview_and_highlights`: Key value points strictly mapped to `project-brief.json` IDs.
  - `features`: Grouped feature cards/sections with benefit-first headline, concise 1 to 2 sentence explanation, and `[source: <brief_id>]` traceability.
  - `tech_stack_summary`: Clean user-facing summary of verified technologies (no raw config dumps).
  - `privacy_and_status`: Verified offline/privacy/local-data facts and release status badge (e.g., Released, Beta, Upcoming).
  - `download_and_install`: Verified links/instructions or an explicit owner-reserved placeholder block (never fake URLs).
  - `footer_and_colophon`: Copyright, brand attribution, and sibling project links only if verified.
  - `owner_input_required`: Consolidated checklist of any unresolved placeholders.

## Dependencies

- **Upstream**: `project-brief.json` (required); `research-notes.md` (optional).
- **Downstream consumers**: `frontend-development`, `seo-optimization`.

## Workflow

1. **Read inputs**: Verify `project-brief.json` exists and check its `meta.status`. Read `research-notes.md` if available.
2. **Enforce fact boundary**: Build a working list of `verified` facts only. Do not write marketing copy for `inferred` claims without explicitly flagging them for owner review.
3. **Set voice and density**: Favor clear, direct, calm developer-focused prose matching clean showcases like `https://roveuth.com/projects/` (no hype words, no unverified superlatives like "fastest" or "#1").
4. **Draft structured sections**: Write `project_index_card`, `navigation_anchors`, `hero`, `features`, `tech_stack_summary`, `privacy_and_status`, `download_and_install`, and `footer_and_colophon`.
5. **Handle missing links honestly**: When download, installer, or external links are missing, use a clear placeholder modeled on real showcase practice (e.g., `"Installation and distribution details are reserved for the project owner to add when ready."`) and list the item under `owner_input_required`.
6. **Add traceability**: Tag every feature or capability block with its corresponding `project-brief.json` feature/stack ID.
7. **Self-edit for scannability**: Trim filler, verify headings are parallel, and confirm hero and card copy stay concise.

## Validation Criteria

- Every factual claim in `content-deck.md` traces to a `verified` item in `project-brief.json` (or is explicitly flagged `inferred` / `owner_input_required`).
- Zero fake download URLs, fake testimonials, fake star counts, or unverified benchmarks exist.
- Index card description fits within ~28 words and hero intro stays within 2 crisp sentences.
- Navigation anchors match the actual sections drafted in the deck.
- All unresolved owner items are collected in `owner_input_required`.

## Error Handling and Escalation

- **Missing `project-brief.json`**: Mark handoff `blocked` and create a handoff to `project-analysis` (or ask the user for verified app facts).
- **Contradictory brief facts**: Append an entry to `.showcase-workspace/blockers.md` and leave the affected sentence marked `owner_input_required` instead of guessing.
- **Upcoming/early-stage app with few features**: Produce a tight, honest preview page copy deck (intro, confirmed direction, status) without padding invented features.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-CNT-<NNN>`). Set `status: review_required` if `owner_input_required` is non-empty, or `completed` when all copy is verified.
