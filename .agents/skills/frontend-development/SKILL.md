---
name: frontend-development
description: Implement an application showcase website strictly from approved architecture specifications, design tokens, verified copy, and cataloged visual assets. Use when building or updating showcase site pages, responsive layouts, accessible components, theme toggles, or static builds after specs are ready.
---

# Frontend Development

Build the application showcase website strictly adhering to upstream specs, verified copy, and cataloged assets, and record implementation evidence in `.showcase-workspace/build-log.md`.

## Responsibility and Execution Boundaries

- **Owns**: The showcase website source directory and `.showcase-workspace/build-log.md`.
- **Does**: Implement semantic HTML, CSS tokens/styles, responsive components, progressive-enhancement interactions, and verified asset wiring following `architecture-spec.md`, `design-system.md`, `content-deck.md`, and `asset-manifest.json`.
- **Does not**: Invent unverified features or copy, fabricate download links, alter existing desktop/backend app source code, override design tokens without documenting why, or skip accessibility basics.

## When to Use

- Implementing a new application showcase website from completed specs.
- Adding a new project page to an existing showcase portfolio using shared tokens.
- Fixing implementation bugs or applying approved updates from `quality-assurance` or `seo-optimization`.

## Inputs

- **Required**:
  - `.showcase-workspace/architecture-spec.md`
  - `.showcase-workspace/design-system.md`
  - `.showcase-workspace/content-deck.md`
  - `.showcase-workspace/asset-manifest.json`
- **Optional**: Existing website codebase when adding to a portfolio site, or bug-fix handoff records from `quality-assurance`.

## Outputs

- Working showcase website source files in the target directory specified by `architecture-spec.md`.
- `.showcase-workspace/build-log.md` containing:
  - `meta`: `status`, `built_at`, `output_dir`, `stack_used`.
  - `files_created_or_modified`: Concise inventory of site files.
  - `implemented_sections`: Checklist mapping rendered sections to `content-deck.md` and `design-system.md`.
  - `placeholder_items_rendered`: Any `owner_input_required` items rendered intentionally as honest placeholders.
  - `verification_commands_run`: Exact build/lint/preview commands executed and their pass/fail outputs.
  - `deviations`: Any minor deviation from upstream specs with rationale.

## Dependencies

- **Upstream**: `architecture-spec.md`, `design-system.md`, `content-deck.md`, `asset-manifest.json`.
- **Downstream consumers**: `seo-optimization`, `quality-assurance`.

## Workflow

1. **Preflight check**: Verify all 4 required input files exist and check their `meta.status`. If a required spec is missing, stop and mark handoff `blocked`.
2. **Initialize structure**: Create the directory layout defined in `architecture-spec.md` using the selected stack (no unapproved extra packages).
3. **Wire design tokens and theme toggle**: Implement color, typography (`Inter` with system sans-serif fallback, modular heading scale, `-0.025em` to `-0.035em` display tracking, `1.6` line-height, balanced padding), spacing, radii, and reduced-motion rules as CSS custom properties matching `design-system.md`. Include a working dark/light theme toggle persisted via `localStorage` wrapped in `try/catch`.
4. **Configure Icon Libraries (all 4 supported)**:
   - **Lucide Icons** via CDN: `https://unpkg.com/lucide@0.460.0/dist/umd/lucide.min.js` (render `<i data-lucide="..."></i>` and call `lucide.createIcons()`).
   - **Font Awesome** via CDN: `https://cdnjs.cloudflare.com/ajax/libs/font-awesome/6.5.2/css/all.min.css` (render `<i class="fa-solid ..."></i>`).
   - **Bootstrap Icons** via CDN: `https://cdn.jsdelivr.net/npm/bootstrap-icons@1.11.3/font/bootstrap-icons.min.css` (render `<i class="bi bi-..."></i>`).
   - **Inline SVG icons**: Use clean inline `<svg>` for brand marks and critical UI icons so they always render offline or if a CDN fails.
   - Default to **Lucide** or **inline SVG** for core UI chrome (navbar, buttons, stats) so nothing ever renders as a blank icon box, while supporting Font Awesome and Bootstrap Icons where needed.
5. **Apply Visual Polish Standards**:
   - **Icons everywhere they belong**: Navigation links, hero badges, CTA buttons, feature/project cards, form labels, status indicators, and footer social links.
   - **Smooth hover, transitions & micro-interactions**: Use `cubic-bezier` transitions, subtle card lift on hover, button press feedback, scroll-reveal animations (respecting `prefers-reduced-motion`), and non-blocking toast notifications for user actions (copy, submit, theme switch). Never use `alert()`.
   - **Mobile responsiveness**: Use fluid CSS Grid/Flex layouts and include a collapsible mobile navigation drawer with accessible toggle state and keyboard support.
6. **Build semantic layout**: Use proper landmarks (`<header>`, `<nav>`, `<main>`, `<section>`, `<footer>`), one `<h1>` per page, hierarchical headings, and keyboard-accessible controls.
7. **Populate verified content and media**: Bind exact copy from `content-deck.md` and exact `web_path` / `alt_text` / `width` / `height` from `asset-manifest.json`. Reserve explicit dimensions to prevent layout shift.
8. **Handle pending owner items cleanly**: Render `owner_input_required` links (e.g., unpublished installers) as clearly labeled neutral notices, never broken `#` dead links or fake download URLs.
9. **Build and smoke test**: Run the exact build command from `architecture-spec.md` and confirm zero build errors, zero broken local asset paths, and clean console output if a dev/preview server is run.
10. **Write `build-log.md`**: Record files, verification results, and any deviations. Create follow-up handoffs for `seo-optimization` and `quality-assurance`.

## Validation Criteria

- Website builds cleanly with zero errors using the command specified in `architecture-spec.md`.
- Iconography uses Lucide or inline `<svg>` by default for core UI chrome (with `lucide.createIcons()` called when Lucide is loaded), supports Font Awesome and Bootstrap Icons CDNs when referenced, and renders zero blank icon boxes.
- Icons are present across navigation links, hero badges, CTA buttons, feature/project cards, form labels, status indicators, and footer social links.
- Typography uses `Inter` (with system sans-serif fallback), modular heading scale, `-0.025em` to `-0.035em` display tracking, `1.6` line-height, and balanced padding.
- Micro-interactions use `cubic-bezier` transitions, subtle card lift, button press feedback, scroll-reveal, and non-blocking toast notifications (zero `alert()` calls).
- Fluid CSS Grid/Flex layout includes a collapsible mobile navigation drawer and a dark/light theme toggle driven by CSS custom properties and `localStorage` wrapped in `try/catch`.
- Every local image/icon reference resolves to an existing file in the output directory with explicit `alt` text and dimensions.
- Zero invented marketing claims, dead placeholder links (`href="#"` with no behavior), or lorem ipsum text exist.
- CSS variables/tokens match `design-system.md` including `focus-visible` and `prefers-reduced-motion`.
- Build log records exact commands run and actual results (never claiming a build passed without running it).

## Error Handling and Escalation

- **Missing asset referenced in `asset-manifest.json`**: Do not substitute an unrelated image. Render a clean labeled placeholder matching the design system, log in `blockers.md`, and hand off to `asset-management`.
- **Ambiguous layout or missing copy section**: Check `content-deck.md` and `design-system.md`; if genuinely absent, log in `blockers.md` and create a targeted handoff to the owning skill rather than improvising content.
- **Build or dependency failure**: Capture the exact error output in `build-log.md`, fix only within website scope, or mark handoff `blocked` if an environment tool/network requirement is missing.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-FE-<NNN>`). Mark `status: completed` only after the build command passes and `build-log.md` is updated.
