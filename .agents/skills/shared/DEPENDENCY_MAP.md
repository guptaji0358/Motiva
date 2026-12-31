# Dependency Map & Parallel Execution Guide

This collection has no mandatory master orchestrator. Dependencies describe **data contracts** between skills, not rigid sequential lock-in.

## Dependency Graph

```mermaid
graph TD
    PA["project-analysis"]
    AR["application-research"]
    AM["asset-management"]
    CD["content-development"]
    UX["ui-ux-design"]
    WA["website-architecture"]
    FE["frontend-development"]
    SEO["seo-optimization"]
    QA["quality-assurance"]

    PA --> AM
    PA --> CD
    PA --> UX
    PA --> WA
    AR -.-> CD
    AR -.-> UX
    UX --> WA
    CD --> FE
    AM --> FE
    UX --> FE
    WA --> FE
    FE --> SEO
    CD -.-> SEO
    FE --> QA
    SEO --> QA
    PA -.-> QA
    AM -.-> QA
    UX -.-> QA
```

Solid arrows (`-->`) denote **hard required inputs** in the standard end-to-end flow. Dashed arrows (`-.->`) denote **optional enrichment inputs** that improve quality when available.

## Dependency Matrix

| Skill | Required Upstream | Optional Upstream | Primary Output | Typical Downstream |
| :--- | :--- | :--- | :--- | :--- |
| `project-analysis` | Target repository / owner files | None | `project-brief.json` | `content-development`, `asset-management`, `ui-ux-design`, `website-architecture`, `quality-assurance` |
| `application-research` | None (or app name/category) | `project-brief.json` | `research-notes.md` | `content-development`, `ui-ux-design` |
| `asset-management` | `project-brief.json` (or asset folder) | None | `asset-manifest.json` | `frontend-development`, `seo-optimization`, `quality-assurance` |
| `content-development` | `project-brief.json` | `research-notes.md` | `content-deck.md` | `frontend-development`, `seo-optimization` |
| `ui-ux-design` | `project-brief.json` (or brand guidelines) | `research-notes.md`, `asset-manifest.json` | `design-system.md` | `website-architecture`, `frontend-development`, `quality-assurance` |
| `website-architecture` | `project-brief.json`, `design-system.md` | `content-deck.md`, `asset-manifest.json` | `architecture-spec.md` | `frontend-development` |
| `frontend-development` | `architecture-spec.md`, `design-system.md`, `content-deck.md`, `asset-manifest.json` | None | Built website + `build-log.md` | `seo-optimization`, `quality-assurance` |
| `seo-optimization` | Built website (from `frontend-development`) | `content-deck.md`, `asset-manifest.json` | `seo-report.md` + updated head/meta files | `quality-assurance` |
| `quality-assurance` | Built website | `project-brief.json`, `asset-manifest.json`, `design-system.md`, `seo-report.md` | `qa-report.md` | Release / owner sign-off (or handoff fixes back to owning skill) |

## Parallelizable Tracks

When executing a full showcase build, these groups can run concurrently:

1. **Discovery Track**: `project-analysis` and `application-research` (if app category/name is known).
2. **Definition Track** (after `project-analysis`): `content-development`, `asset-management`, and `ui-ux-design`.
3. **Architecture Step**: `website-architecture` (short checkpoint combining verified stack + design requirements).
4. **Implementation Step**: `frontend-development`.
5. **Hardening & Verification Track**: `seo-optimization` followed by `quality-assurance` (or run SEO checks during QA if auditing an existing site).

## Standalone Entry Points

Every skill remains independently usable outside the full flow:

- Run `project-analysis` alone to audit an unfamiliar repository before deciding whether to build a site.
- Run `application-research` alone to benchmark competitors and showcase layouts.
- Run `asset-management` alone to clean up, compress, and inventory existing screenshots.
- Run `content-development` alone to refresh copy on an existing website.
- Run `ui-ux-design` alone to generate design tokens for an existing app brand.
- Run `website-architecture` alone to evaluate stack options before coding starts.
- Run `frontend-development` alone on an existing approved spec to add or update a page.
- Run `seo-optimization` alone on an already-deployed static or dynamic showcase site.
- Run `quality-assurance` alone to audit any finished showcase site against evidence and accessibility standards.
