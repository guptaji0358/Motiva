---
name: button-icon-transformation
description: Use when auditing or redesigning website buttons to replace text-only labels, raw Unicode symbols, or inconsistent controls with recognizable icons, tooltips, and accessible labels across all pages, components, and themes.
---

# Website-Wide Button Icon Transformation

Audit every page, component, modal, toolbar, navigation area, and dynamically rendered UI element in a website, then upgrade text-only or inconsistent buttons to a cohesive, accessible, icon-oriented design.

## 1. Website-Wide Audit
- Scan all HTML pages, JS/TS templates, modals, lightboxes, toolbars, and sub-sites (not just the homepage) for `<button>`, `[role="button"]`, `.btn` links, and dynamically created controls (`createElement('button')`).
- Classify each control into:
  1. **Already good**: Has a clear icon, consistent sizing, `aria-label`, and tooltip — preserve as-is.
  2. **Missing or inconsistent icon**: Text-only action (e.g. `Copy`, `Share`, `Grid`, `Cancel`, `Save`, `Download`) or raw Unicode/HTML entities (`&times;`, `▶`, `✨`, `→`, `−`, `+`).
  3. **Ambiguous / complex action**: Actions like `Export`, `Import`, `Generate`, `Publish`, `Connect` where an icon alone is unclear — keep the text label and optionally pair it with a leading icon.

## 2. Design & Icon System Rules
- **Reuse the existing icon library** (e.g. CSS `mask-image` classes like `.ic-*`, inline SVGs, or icon components) so icons inherit `currentColor` and adapt automatically to light and dark themes.
- **Add missing icons cleanly**: Match the project's SVG `viewBox`, `stroke-width`, `stroke-linecap`, and `stroke-linejoin` conventions.
- **Consistent layout**: Ensure button containers (`.btn`, toolbar buttons, pill buttons) use `display: inline-flex; align-items: center; gap: ...` so icons and labels align vertically and wrap cleanly across desktop, tablet, and mobile.
- **Avoid clutter**: Prefer crisp, recognizable icons over decorative graphics or unnecessary animations.

## 3. UX & Accessibility Requirements
- Mark decorative icon elements with `aria-hidden="true"` (and `alt=""` on `<img>` icons).
- Add descriptive `title` tooltips on hover (include keyboard shortcut hints where applicable, e.g. `(Esc)`, `(←)`, `(→)`).
- Ensure every icon-only button has an explicit `aria-label`.
- Preserve all existing click handlers, routing, form submission, and state management.

## 4. Implementation Pitfalls to Check
- **Dynamic label updates in JS**: Before adding an icon inside a button, search JS files for `.textContent =` on that button. If JS updates the button text (e.g. `"Copy"` → `"Copied"` or `"Share link"` → `"Link copied"`), wrap the text in a child `<span>` and update the span's `textContent` instead of overwriting the icon.
- **Segmented/paired controls**: If one button in a group already has an icon (e.g. `Landscape` has an icon while `Grid` does not, or `Download` has an icon while `Copy` does not), make the whole group symmetric.

## 5. Final Verification
- Confirm no unintended text-only, raw-entity, or emoji buttons remain.
- Verify light and dark theme contrast, hover/focus/disabled states, and mobile/desktop responsiveness.
- Run the project's test suite (including SEO/accessibility checks such as `alt` attributes on `<img>` tags) and report exact results.
