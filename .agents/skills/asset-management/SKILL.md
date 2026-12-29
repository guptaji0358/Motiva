---
name: asset-management
description: Audit, select, optimize, organize, and document real screenshots, app icons, logos, and visual previews for an application showcase website. Use when inventorying repo media assets, preparing web-optimized images, writing descriptive alt text, defining responsive aspect ratios, or flagging missing screenshots before frontend implementation.
---

# Asset Management

Catalog and prepare authentic visual assets into `.showcase-workspace/asset-manifest.json` so the showcase site uses crisp, fast, accurately labeled visuals.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/asset-manifest.json` and web-ready optimized asset copies placed in the designated website public/assets directory (never overwriting original app source assets unless asked).
- **Does**: Audit candidate icons, logos, screenshots, GIFs, and videos; verify dimensions, formats, file sizes, and transparency; define alt text, captions, and aspect ratios; recommend compression/conversion (e.g., WebP/AVIF/SVG/optimized PNG); flag missing visual slots.
- **Does not**: Fabricate fake screenshots claiming to show real UI that does not exist, modify application source icons in place, write HTML/CSS layout code, or alter `project-brief.json`.

## When to Use

- Preparing icons, logos, hero previews, and feature screenshots for a showcase website.
- Optimizing heavy PNG/GIF/video assets for fast web delivery.
- Auditing broken, oversized, blurry, or missing visual assets in an existing site.

## Inputs

- **Required**: `.showcase-workspace/project-brief.json` (specifically `assets_found`) or an explicit directory path containing application assets.
- **Optional**: `.showcase-workspace/content-deck.md` (to align image slots and captions), `.showcase-workspace/design-system.md` (target aspect ratios and surface backgrounds).

## Outputs

- `.showcase-workspace/asset-manifest.json` containing:
  - `meta`: `status`, `audited_at`, `source_dir`, `target_public_dir`.
  - `brand_assets`: Array of logos, wordmarks, favicons, and app icons with paths, formats, dimensions, and light/dark suitability.
  - `showcase_media`: Array of `{ id, slot, source_path, web_path, format, width, height, aspect_ratio, file_size_kb, kind, alt_text, caption, status }`.
    - `kind`: `screenshot`, `illustration`, `logo`, `icon`, `video`, or `placeholder`.
    - `status`: `verified_ready`, `needs_optimization`, `low_resolution`, or `owner_input_required`.
  - `optimization_actions`: Summary of any conversions, resizing, or poster-frame extractions performed or recommended.
  - `missing_slots`: Explicit list of desired visual slots lacking authentic assets (e.g., hero main window screenshot, dark/light theme pair, Open Graph social preview image `1200x630`).

## Dependencies

- **Upstream**: `project-brief.json` (or explicit asset directory).
- **Downstream consumers**: `frontend-development`, `seo-optimization`, `quality-assurance`.

## Workflow

1. **Locate and inspect assets**: Scan all candidate asset paths listed in `project-brief.json` (plus any owner-supplied screenshot folders).
2. **Verify technical properties**: Record actual pixel dimensions, aspect ratio, format, transparency, and file size (KB/MB) for each file.
3. **Classify authenticity**: Distinguish real screenshots from vector illustrations or icons. If a preview is an illustration rather than a live capture, label `kind: illustration` and note that clearly in its caption (just like `"Illustration of the main window"`).
4. **Select and map to slots**: Assign best assets to favicon, app icon, hero visual, feature previews, and OG social image (`1200x630`).
5. **Optimize non-destructively**: Copy selected assets to the website's public asset directory, converting oversized PNGs/JPGs to modern web formats where supported while keeping sharp SVG/PNG fallbacks for icons and favicons.
6. **Author alt text and captions**: Write concise, descriptive alt text describing what is visible (never keyword stuffing or vague labels like "image1").
7. **Flag gaps honestly**: Record missing visuals in `missing_slots` with `status: owner_input_required` and recommend exact capture specs (viewport, theme, window state).
8. **Write `asset-manifest.json`**: Validate JSON syntax and verify every `web_path` (when created) exists on disk.

## Validation Criteria

- `.showcase-workspace/asset-manifest.json` parses as valid JSON.
- Every `verified_ready` entry points to an existing file with non-zero size, recorded dimensions, and non-empty `alt_text`.
- No original application source assets were overwritten or deleted.
- Heavy raster images have optimization guidance or optimized copies recorded.
- Missing visual slots are explicitly marked `owner_input_required`.

## Error Handling and Escalation

- **Zero screenshots in repository**: Do not invent fake product captures. Record `missing_slots` for the owner to capture or ask whether an explicitly labeled schematic illustration is desired.
- **Corrupted or unreadable media file**: Skip it, record the error in `blockers.md`, and mark its status accordingly.
- **Missing image optimization tools**: Keep original verified files untouched, document exact target format/resize recommendations in `optimization_actions`, and avoid breaking builds.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-AM-<NNN>`). Set `status: review_required` when critical hero or OG images are missing.
