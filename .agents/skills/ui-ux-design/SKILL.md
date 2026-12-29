---
name: ui-ux-design
description: Define the visual design system, design tokens, typography, color palette, spacing, light/dark surface rules, responsive page wireframes, and accessibility targets for an application showcase website. Use when translating app branding and showcase references into a cohesive, implementable design specification before architecture or frontend coding.
---

# UI/UX Design

Create a clean, cohesive, accessible design system in `.showcase-workspace/design-system.md` tailored to the target application's verified branding and showcase goals.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/design-system.md`.
- **Does**: Define design tokens (colors, typography, spacing, radii, shadows, motion), component specifications (nav, hero, feature cards, screenshot frame, stack pills, CTA button, colophon footer), responsive grid/breakpoints, light/dark theme guidance, and WCAG contrast targets.
- **Does not**: Implement production frontend code, invent application features/copy, choose deployment/backend architecture, or generate fake product screenshots.

## When to Use

- Designing the look, feel, and layout structure of a new application showcase website.
- Aligning an existing showcase page to match the application's actual desktop or brand identity.
- Establishing consistent visual tokens across a multi-project portfolio (such as sibling showcases under a shared brand).

## Inputs

- **Required**: `.showcase-workspace/project-brief.json` (or owner-supplied brand guidelines/reference colors).
- **Optional**: `.showcase-workspace/research-notes.md`, `.showcase-workspace/asset-manifest.json`, `.showcase-workspace/content-deck.md`.

## Outputs

- `.showcase-workspace/design-system.md` containing:
  - `meta`: `status`, `theme_direction`, `brand_source_refs`.
  - `color_tokens`: Semantic surface, text, border, accent, and status tokens (hex values) with verified WCAG contrast ratios (`>= 4.5:1` for body text, `>= 3:1` for large text/UI controls).
  - `typography`: Display, body, and monospace font families (`Inter` with system sans-serif fallback), modular heading scale, tight display tracking (`-0.025em` to `-0.035em`), generous line-height (`1.6`), balanced padding, and weights.
  - `iconography`: Support for Lucide, Font Awesome, Bootstrap Icons, and inline `<svg>` (for brand marks and critical UI icons), defaulting to Lucide or inline SVG for core UI chrome, with required icon placement across nav links, hero badges, CTA buttons, feature/project cards, form labels, status indicators, and footer social links.
  - `layout_and_spacing`: Max content width, spacing scale, fluid CSS Grid/Flex columns, collapsible mobile navigation drawer, and responsive breakpoints (mobile, tablet, desktop).
  - `section_wireframe`: Ordered structural blueprint for the showcase page (e.g., Sticky minimal header -> Hero with brand mark/CTA -> Visual preview frame -> Feature highlights -> Tech stack summary -> Privacy/install/status block -> Sibling project cross-links & colophon footer).
  - `component_specs`: Rules for navigation bar, mobile drawer, cards, buttons (primary/secondary/placeholder-disabled), media frames, captions, badges, non-blocking toast notifications (never `alert()`), and focus states.
  - `motion_and_reduced_motion`: Smooth `cubic-bezier` transitions, subtle card lift on hover, button press feedback, scroll-reveal animations, plus `prefers-reduced-motion` fallback.
  - `accessibility_requirements`: Focus-visible outline rules, keyboard navigation, semantic landmarks, dark/light CSS custom property theme toggle, and touch target minimums (`>= 44px` where interactive).

## Dependencies

- **Upstream**: `project-brief.json` (required); `research-notes.md`, `asset-manifest.json`, `content-deck.md` (optional).
- **Downstream consumers**: `website-architecture`, `frontend-development`, `quality-assurance`.

## Workflow

1. **Extract brand cues**: Read `branding_found` in `project-brief.json` to reuse authentic app colors, icons, and visual character instead of applying a generic template.
2. **Incorporate showcase benchmarks**: Review `research-notes.md` (if present) for clean structural patterns such as compact sticky nav with back-link, focused single-column or asymmetric hero, clear visual framing, and restrained decoration.
3. **Define semantic color tokens**: Build light/dark palettes as needed using CSS-variable-friendly token names (`--bg-canvas`, `--bg-surface`, `--text-primary`, `--text-muted`, `--accent-primary`, `--border-subtle`). Verify contrast ratios numerically.
4. **Set typography and scale**: Specify `Inter` (with system sans-serif fallback), a modular heading scale, tight display tracking (`-0.025em` to `-0.035em`), generous body line-height (`1.6`), and balanced section/card padding.
5. **Specify iconography and visual polish**: Require icons everywhere they belong (nav links, hero badges, CTA buttons, feature/project cards, form labels, status indicators, footer social links), defaulting to Lucide or inline `<svg>` for core UI chrome while supporting Font Awesome and Bootstrap Icons. Define `cubic-bezier` hover/press/scroll-reveal micro-interactions and non-blocking toast notifications (never `alert()`).
6. **Blueprint page wireframe and mobile drawer**: Order sections to mirror the planned content deck, specify fluid CSS Grid/Flex layouts with a collapsible mobile navigation drawer, and ensure the visual preview and primary value proposition appear prominently above or near the fold on desktop.
7. **Specify component states and theme toggle**: Document default, hover, active, focus-visible, and disabled/owner-placeholder states, plus a dark/light theme toggle driven by CSS custom properties.
8. **Write `design-system.md`**: Keep specifications concrete and unambiguous so `frontend-development` can translate tokens directly without guessing.

## Validation Criteria

- Every primary text/background color pair meets WCAG AA (`>= 4.5:1` normal text, `>= 3:1` large text/UI).
- Complete semantic token set covers surface, text, border, accent, and state colors.
- Responsive behavior is explicitly specified for mobile (~360-480px), tablet (~768px), and desktop (>=1024px).
- `prefers-reduced-motion` and keyboard focus-visible states are defined.
- No unapproved brand renames or fabricated visual assets are introduced.

## Error Handling and Escalation

- **No existing branding in repo**: Propose one neutral, clean developer-showcase palette labeled `inferred` and set `meta.status: review_required`.
- **Low-contrast brand accent color**: Preserve the brand accent for decorative elements or large headings, and define a darkened/lightened accessible text-safe variant for buttons and links.
- **Conflicting theme requirements**: Record conflict in `blockers.md` and ask owner whether light, dark, or system-toggle is preferred.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-UX-<NNN>`). Mark `status: completed` only after contrast checks and responsive specs are documented.
