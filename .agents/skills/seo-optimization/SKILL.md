---
name: seo-optimization
description: Audit and configure technical SEO, page metadata, Open Graph and social preview tags, semantic heading hierarchy, canonical URLs, JSON-LD SoftwareApplication structured data, sitemap, and robots rules for an application showcase website. Use after frontend implementation or when optimizing an existing showcase site for search discoverability and clean social link previews.
---

# SEO Optimization

Harden discoverability, social previews, and semantic metadata for the showcase website and document every change and check in `.showcase-workspace/seo-report.md`.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/seo-report.md` and metadata/SEO artifacts (`sitemap.xml`, `robots.txt`, `<head>` tags, JSON-LD blocks).
- **Does**: Audit and apply accurate `<title>`, meta description, canonical URL, Open Graph/Twitter card metadata, favicon/app icon links, heading hierarchy, structured data (`SoftwareApplication`), `sitemap.xml`, and `robots.txt`.
- **Does not**: Rewrite visible marketing copy drastically (coordinate via `content-development` handoff), stuff keywords, invent fake ratings/reviews/aggregateRating schema, or fabricate unconfirmed production domain URLs.

## When to Use

- After `frontend-development` completes the initial showcase website build.
- Independently to audit or repair SEO metadata and social previews on an existing site.
- Before deploying a new project page to a portfolio domain.

## Inputs

- **Required**: Built website source/output directory (from `frontend-development` or existing repo).
- **Optional**: `.showcase-workspace/content-deck.md`, `.showcase-workspace/asset-manifest.json`, `.showcase-workspace/project-brief.json`, confirmed production canonical domain.

## Outputs

- Updated `<head>` metadata, JSON-LD block, `robots.txt`, and `sitemap.xml` (only using confirmed domain URLs).
- `.showcase-workspace/seo-report.md` containing:
  - `meta`: `status`, `audited_at`, `pages_checked`, `canonical_domain_status`.
  - `metadata_checklist`: Per-page verification of `<title>`, meta description, viewport, lang, canonical, OG tags, Twitter card, and favicon.
  - `structured_data`: Summary of JSON-LD schema emitted and fields omitted due to missing evidence (e.g., no fake `offers` or `aggregateRating`).
  - `heading_and_semantic_audit`: Confirmation of single `<h1>`, sequential heading levels, and landmark structure.
  - `sitemap_and_robots_status`: Paths created or flagged pending confirmed domain.
  - `issues_found_and_fixed`: Before/after summary of actual edits made.
  - `owner_input_required`: Any missing canonical domain, OG image (`1200x630`), or verification meta tags.

## Dependencies

- **Upstream**: Built website (`frontend-development`). Optional: `content-deck.md`, `asset-manifest.json`, `project-brief.json`.
- **Downstream consumers**: `quality-assurance`.

## Workflow

1. **Inspect built pages**: Read HTML templates/pages and check existing `<head>` tags, `<h1>`..`<h6>` hierarchy, image `alt` attributes, and URL structure.
2. **Verify canonical domain**: Confirm whether a live production domain is verified in `project-brief.json` or owner input. If missing, do not invent a fake domain for `canonical`, `og:url`, or `sitemap.xml`; mark as `owner_input_required`.
3. **Apply core metadata**: Set clear, non-duplicated `<title>` (typically `<App Name> - <Concise Tagline>`) and meta description (~140 to 160 chars) grounded in `content-deck.md`.
4. **Configure social previews**: Add Open Graph (`og:title`, `og:description`, `og:type`, `og:image` only if a real image exists in `asset-manifest.json`) and Twitter card tags.
5. **Add truthful JSON-LD**: Emit valid `SoftwareApplication` structured data using only verified facts (`name`, `description`, `applicationCategory`, `operatingSystem` if confirmed). Omit `offers`, `downloadUrl`, or `aggregateRating` unless verified.
6. **Check heading hierarchy**: Confirm one `<h1>` per page and logical nesting without skipping levels for visual styling.
7. **Generate crawl files**: Add `robots.txt` and `sitemap.xml` when canonical domain is confirmed.
8. **Validate and log**: Validate JSON-LD syntax and document every check and remaining `owner_input_required` item in `seo-report.md`.

## Validation Criteria

- Every page has a unique `<title>`, meta description, `<html lang="...">`, and single `<h1>`.
- JSON-LD parses as valid JSON with zero fabricated ratings, prices, or download URLs.
- No fake canonical domain or missing `og:image` path is written into HTML.
- `seo-report.md` lists exact files modified and exact checks executed.

## Error Handling and Escalation

- **Unknown production domain**: Leave `canonical`, `og:url`, and `sitemap.xml` pending under `owner_input_required` and log in `blockers.md` rather than guessing `example.com`.
- **Missing OG preview image**: Omit broken `og:image` reference (or fall back only to a verified existing raster asset) and emit a handoff to `asset-management` requesting a `1200x630` preview.
- **Invalid heading structure requiring CSS refactor**: Log issue and create a targeted handoff to `frontend-development`.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-SEO-<NNN>`). Mark `status: review_required` if canonical domain or OG image awaits owner input; otherwise `completed`.
