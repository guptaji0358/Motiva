---
name: quality-assurance
description: Independently audit a built application showcase website for factual accuracy, broken links and assets, accessibility (WCAG contrast, keyboard focus, alt text, landmarks), responsive layout readiness, SEO completeness, placeholder hygiene, and build health. Use before releasing a showcase site or when verifying edits made by other skills.
---

# Quality Assurance

Perform an independent, evidence-based audit of the finished showcase website and write actionable findings to `.showcase-workspace/qa-report.md`.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/qa-report.md`.
- **Does**: Verify the built site against `project-brief.json`, `content-deck.md`, `asset-manifest.json`, `design-system.md`, and `seo-report.md`; check links, asset resolution, accessibility basics, responsive layout cues, build status, and placeholder hygiene; emit targeted fix handoffs to owning skills.
- **Does not**: Silently rewrite another skill's output or production website code (unless explicitly given a combined fix task), declare a check passed without actually running or inspecting it, or approve unverified claims.

## When to Use

- Final verification gate before deploying or handing off a completed showcase website.
- Auditing an existing showcase website for broken links, accessibility regressions, or inaccurate claims.
- Verifying that follow-up fixes from `frontend-development` or `seo-optimization` resolved open blockers.

## Inputs

- **Required**: Built showcase website directory (or live preview URL).
- **Optional (strongly recommended)**:
  - `.showcase-workspace/project-brief.json`
  - `.showcase-workspace/content-deck.md`
  - `.showcase-workspace/asset-manifest.json`
  - `.showcase-workspace/design-system.md`
  - `.showcase-workspace/seo-report.md`
  - `.showcase-workspace/blockers.md`

## Outputs

- `.showcase-workspace/qa-report.md` containing:
  - `meta`: `status` (`pass`, `pass_with_owner_items`, or `fail`), `audited_at`, `target_checked`.
  - `checks_executed`: Table showing Check Name, Method Used (automated script / file inspection / live render), Result (`PASS`, `FAIL`, `WARN`, `NOT_RUN`), and Evidence/Notes.
  - `factual_integrity_audit`: Verification that rendered claims match `project-brief.json` with zero invented features, metrics, or fake URLs.
  - `issues`: Categorized list (`critical`, `major`, `minor`, `owner_input_required`) with file/line location, expected vs. actual behavior, and owning skill.
  - `recommended_handoffs`: Concrete task handoff IDs for any fixes required.
  - `release_readiness`: Clear recommendation (`ready`, `ready_pending_owner_inputs`, or `not_ready`).

## Dependencies

- **Upstream**: Built website (`frontend-development`). Optional: `project-brief.json`, `content-deck.md`, `asset-manifest.json`, `design-system.md`, `seo-report.md`.
- **Downstream consumers**: Project owner / release decision, or fix handoffs back to owning skills.

## Workflow

1. **Confirm inspection scope**: List available upstream files and note any missing reference docs as audit limitations (do not assume them).
2. **Run build & static checks**: Verify local links, anchor targets (`#id`), image/icon `src` paths, file existence, and HTML/JSON syntax.
3. **Audit factual integrity**: Cross-check key visible claims (features, tech stack, platforms, license, download links) against `project-brief.json`. Flag any ungrounded claim as `critical`.
4. **Check placeholder hygiene**: Confirm no lorem ipsum, leftover dev comments, broken `#` buttons, or fake URLs exist. Confirm intentional `owner_input_required` notices are clear and honest.
5. **Audit accessibility**: Check `<html lang>`, single `<h1>`, heading nesting, landmark elements, `alt` text on informative images, `aria-label` on icon-only controls, `focus-visible` CSS rules, `prefers-reduced-motion`, and token contrast ratios.
6. **Audit responsive, theme, and visual polish basics**:
   - Verify viewport meta tag, fluid CSS Grid/Flex layout rules (no fixed-width desktop lock-ins), collapsible mobile navigation drawer, explicit image dimensions, and absence of needlessly heavy unoptimized assets.
   - Verify icon rendering hygiene: no blank icon boxes, inline `<svg>` used for brand marks and critical UI icons, `lucide.createIcons()` invoked when Lucide (`data-lucide`) is used, and icons present across nav links, hero badges, CTA buttons, feature/project cards, form labels, status indicators, and footer social links.
   - Verify typography and interaction polish: `Inter` font with system sans-serif fallback, modular heading scale, tight display tracking (`-0.025em` to `-0.035em`), `1.6` line-height, `cubic-bezier` transitions, non-blocking toast notifications for user actions (zero `alert()` calls), and dark/light theme toggle using CSS custom properties with `localStorage` wrapped in `try/catch`.
7. **Check SEO alignment**: Verify `seo-report.md` findings match actual rendered `<head>` tags and JSON-LD syntax.
8. **Report honestly**: Mark any check that could not be executed (for example, live headless browser screenshot testing if unavailable) explicitly as `NOT_RUN` with reason. Never mark untested items `PASS`.
9. **Emit fix handoffs**: Create targeted handoff files in `.showcase-workspace/handoffs/` for any `critical` or `major` defects assigned to the owning skill.

## Validation Criteria

- Every item in `checks_executed` states the actual verification method used and honest result (`PASS`, `FAIL`, `WARN`, or `NOT_RUN`).
- Zero untested checks are marked `PASS`.
- Visual polish, iconography (no blank icon boxes or `alert()` calls), mobile drawer, and `try/catch` `localStorage` theme toggle checks are explicitly recorded.
- Every `critical` or `major` defect identifies the exact file/element and owning skill.
- `release_readiness` accurately reflects unresolved issues and `owner_input_required` items.

## Error Handling and Escalation

- **No browser/runtime available for live visual checks**: Perform static HTML/CSS/asset checks thoroughly, mark live viewport/visual rendering as `NOT_RUN`, and state clearly in `qa-report.md` what requires manual browser review.
- **Missing upstream brief**: Audit technical/accessibility/link health normally, mark factual integrity check as `WARN / NOT_RUN (project-brief.json unavailable)`.
- **Unresolved `critical` issues**: Set `meta.status: fail`, `release_readiness: not_ready`, and block release until re-audited after fixes.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-QA-<NNN>`). Only mark `status: completed` once `qa-report.md` is written and any required fix handoffs are created.
