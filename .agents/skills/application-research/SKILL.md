---
name: application-research
description: Research comparable software applications, competing product pages, and reference showcase websites (such as roveuth.com/projects/) to produce positioning notes and UX benchmarks. Use when framing an application's value proposition, benchmarking showcase patterns, comparing similar tools, or gathering design reference observations before content or UI design.
---

# Application Research

Benchmark comparable applications and reference showcase sites to guide positioning, structure, and differentiation without inventing claims about the target application.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/research-notes.md`.
- **Does**: Research 3 to 5 relevant comparable applications and reference showcase websites, extract observable structural patterns (navigation, hero clarity, screenshot framing, CTA patterns), and note differentiation angles supported by evidence.
- **Does not**: Overwrite `project-brief.json`, fabricate competitor stats, copy competitor text/assets, dictate the final website tech stack, or invent unverified features for the target app.

## When to Use

- Before `content-development` or `ui-ux-design` to sharpen messaging and layout choices.
- Independently when evaluating how similar software tools present themselves online.
- When revisiting showcase positioning for a crowded software category.

## Inputs

- **Required**: At least the target application's name and category (or `.showcase-workspace/project-brief.json`).
- **Optional**: Explicit reference URLs provided by the owner (e.g., `https://roveuth.com/projects/`), known competitors, or target audience notes.

## Outputs

- `.showcase-workspace/research-notes.md` containing:
  - `meta`: `status`, `researched_at`, `sources_checked`.
  - `reference_showcase_patterns`: Observable layout, navigation, and storytelling patterns from owner-supplied reference sites (e.g., sticky minimal header, `All Projects` back link, concise section anchors, real UI previews, colophon footer).
  - `comparable_applications`: Table of 3 to 5 similar apps with columns: Name, Category, Primary Positioning, Notable Showcase Pattern, Verified URL.
  - `differentiation_opportunities`: Concrete angles comparing verified target app traits (if `project-brief.json` exists) against category norms.
  - `avoid_patterns`: Overused clichés, misleading claims, or bloated docs patterns to skip for a focused showcase site.
  - `sources`: Full list of verified URLs accessed.

## Dependencies

- **Upstream**: None strictly required; `project-brief.json` is optional for sharper differentiation.
- **Downstream consumers**: `content-development`, `ui-ux-design`.

## Workflow

1. **Confirm scope**: Read `project-brief.json` if present; otherwise extract app name, category, and reference URLs from the task handoff.
2. **Inspect reference sites**: Review owner-provided showcase references first (for example, `https://roveuth.com/projects/`). Document structural patterns rather than copying exact layouts or branding.
3. **Identify comparables**: Select 3 to 5 genuinely comparable tools in the same category and platform class.
4. **Verify live facts**: Confirm every competitor URL, name, and observable showcase pattern directly from fetched pages or reliable search snippets. Do not cite inaccessible pages as reviewed.
5. **Synthesize patterns**: Highlight what makes concise software showcases scannable (clear value proposition above the fold, real UI previews, concise feature grouping, honest CTA/status labels).
6. **Note differentiation**: Map only `verified` facts about the target app against comparable offerings. Mark unverified angles as `inferred`.
7. **Write `research-notes.md`**: Keep findings concise, scannable, and strictly cited.

## Validation Criteria

- Every listed competitor or reference site has a verified URL and observable note.
- No fabricated download numbers, user counts, ratings, or quotes appear.
- Any inaccessible URL is explicitly marked as inaccessible rather than guessed.
- File includes `reference_showcase_patterns`, `comparable_applications`, `differentiation_opportunities`, and `avoid_patterns`.

## Error Handling and Escalation

- **No web access or blocked reference URL**: Note the access limitation explicitly in `research-notes.md` and `blockers.md`. Continue using any owner-supplied descriptions or screenshots; never pretend a blocked site was read.
- **Missing target app category**: Set handoff status to `blocked` and ask for the app category or `project-brief.json`.
- **Niche app with few direct competitors**: Research adjacent workflow tools and note the broader comparison scope transparently.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-AR-<NNN>`). Record `status: completed` only when all cited sources have been checked and documented.
