---
name: website-architecture
description: Evaluate technology options and define the justified tech stack, site map, routing, component hierarchy, directory structure, and content data schema for an application showcase website. Use before frontend coding to avoid forcing unnecessary frameworks, reuse existing project technologies when suitable, and establish a clear blueprint for implementation.
---

# Website Architecture

Select an evidence-backed, appropriately minimal technology stack and document the full site blueprint in `.showcase-workspace/architecture-spec.md`.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/architecture-spec.md`.
- **Does**: Evaluate existing project technologies, hosting constraints, complexity, performance, and maintainability; recommend one justified default stack (plus concise fallback note); define site map/routes, directory layout, component hierarchy, and data schema.
- **Does not**: Force a predetermined framework without justification, implement production website source code, invent content copy, or alter application repository code.

## When to Use

- Planning the technical architecture of a new application showcase website.
- Deciding whether to reuse an existing portfolio/static-site setup or adopt a new framework.
- Refactoring a messy showcase site into a clean, maintainable component structure.

## Inputs

- **Required**: `.showcase-workspace/project-brief.json` and `.showcase-workspace/design-system.md`.
- **Optional**: `.showcase-workspace/content-deck.md`, `.showcase-workspace/asset-manifest.json`, existing hosting/deployment notes (e.g., Cloudflare Pages, GitHub Pages, static server).

## Outputs

- `.showcase-workspace/architecture-spec.md` containing:
  - `meta`: `status` (`draft`, `review_required`, or `approved`), `decided_at`.
  - `stack_evaluation`: Matrix comparing candidate approaches (e.g., existing stack / plain static HTML+CSS+JS vs. lightweight SSG vs. SPA framework) across existing repo compatibility, complexity, bundle weight, hosting fit, and maintainability.
  - `selected_stack`: One clear default recommendation with rationale, required tooling, and build/output commands.
  - `site_map_and_routes`: Page routes and section anchors (including whether standalone showcase page or nested inside an existing multi-project index).
  - `directory_structure`: Target folder tree separating source, public assets, styles, components, and data.
  - `component_hierarchy`: Tree of reusable components mapped to `design-system.md` specs and `content-deck.md` sections.
  - `data_schema`: Structured data model if content is data-driven (e.g., projects JSON or API contract).
  - `performance_and_build_budget`: Target asset/JS weight, caching/static-export assumptions, and image-loading strategy.
  - `open_decisions`: Any unapproved hosting, domain, or tooling assumptions requiring owner sign-off.

## Dependencies

- **Upstream**: `project-brief.json`, `design-system.md` (required); `content-deck.md`, `asset-manifest.json` (optional).
- **Downstream consumers**: `frontend-development`.

## Workflow

1. **Inspect constraints**: Read `project-brief.json` and `design-system.md`. Note any existing website infrastructure or deployment pipeline already used by the project owner.
2. **Avoid over-engineering**: For single-app or small static showcase sites, strongly evaluate plain semantic HTML/CSS/JS or lightweight static generation before introducing heavy runtime SPA frameworks.
3. **Score stack options**: Compare at least 2 realistic options objectively using repository evidence, site complexity, compatibility, performance, available tools, and maintainability.
4. **Select one default**: Commit to a single clear stack choice with a brief escape hatch only if a concrete constraint changes.
5. **Define routes and structure**: Map every required page (e.g., `/`, optional `/get-started`, sibling cross-links) and clean folder layout.
6. **Map components to specs**: Verify every section in `design-system.md` and `content-deck.md` maps to a named component or semantic section.
7. **Specify data and build contract**: Document exact dev, build, and preview commands so `frontend-development` can execute deterministically.
8. **Write `architecture-spec.md`**: Set `meta.status` to `review_required` if a new unapproved framework or hosting change is proposed; otherwise `approved` when reusing an existing confirmed stack.

## Validation Criteria

- Stack decision is justified against existing project technologies, complexity, performance, and maintainability (not hardcoded by habit).
- Directory tree has zero ambiguous or overlapping asset/source folders.
- Every section from `design-system.md` appears in `component_hierarchy`.
- Build/preview commands match the selected stack.
- Unapproved hosting/domain/tooling choices are explicitly listed in `open_decisions`.

## Error Handling and Escalation

- **Conflicting hosting constraints**: Document the conflict in `blockers.md` and ask the owner to confirm deployment target before locking build configuration.
- **Missing design system**: Stop and request or generate `design-system.md` via handoff (`TASK-UX-...`), or scope strictly to stack evaluation and mark `status: review_required`.
- **Legacy browser/runtime requirement**: Factor compatibility directly into `stack_evaluation` and avoid unsupported modern features without fallbacks.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-WA-<NNN>`). Mark `status: completed` only after the stack decision, route map, and component tree are consistent with upstream files.
