---
name: project-analysis
description: Inspect an existing software repository, README files, configuration manifests, build scripts, assets, and branding to produce an evidence-backed project brief for an application showcase website. Use when starting a showcase website from a repo, auditing what an app actually does, cataloging verified features and tech stack, or identifying missing owner information before design or development.
---

# Project Analysis

Inspect an existing software application repository and extract only verified, evidence-backed facts into `.showcase-workspace/project-brief.json`.

## Responsibility and Execution Boundaries

- **Owns**: `.showcase-workspace/project-brief.json`.
- **Does**: Read repository structure, source entry points, README/docs, manifests, packaging configs, visual assets, and existing brand files. Tag every claim as `verified`, `inferred`, or `owner_input_required`.
- **Does not**: Invent features, write marketing copy, design UI layouts, select the website framework, modify application source code, or create fake download links.

## When to Use

- Analyzing an existing repository to prepare an application showcase website.
- Refreshing factual project data after an app release or major refactor.
- Auditing whether a repository contains enough evidence for public showcase claims.

## Inputs

- **Required**: Path or access to the target application repository (or owner-supplied README/files/notes).
- **Optional**: Existing website URL, brand guidelines, release metadata, or a handoff record in `.showcase-workspace/handoffs/`.

## Outputs

- `.showcase-workspace/project-brief.json` containing:
  - `meta`: `status` (`draft`, `review_required`, or `approved`), `analyzed_at`, `source_root`.
  - `identity`: `name`, `tagline_evidence`, `brand`, `category`, `status` (e.g., released, beta, upcoming), `repository_url`.
  - `overview`: Concise factual summary grounded in repository sources.
  - `features`: Array of `{ id, title, factual_description, evidence_status, source_ref }`.
  - `tech_stack`: Array of `{ layer, name, version, evidence_status, source_ref }`.
  - `platforms_and_distribution`: Supported OS/runtime, installer/package info, external links, or `owner_input_required`.
  - `assets_found`: Inventory of candidate icons, logos, screenshots, and media paths with file types.
  - `branding_found`: Observed colors, fonts, logos, or existing website links.
  - `privacy_and_offline_facts`: Only facts confirmed in code/docs (e.g., local-only storage, telemetry absence).
  - `unknowns`: Explicit list of missing essential items requiring owner confirmation.
  - `changelog`: Record of resolved conflicts.
- Optional follow-up handoff records for `application-research`, `asset-management`, `content-development`, and `ui-ux-design`.

## Dependencies

- **Upstream**: None required (entry-point skill).
- **Downstream consumers**: `content-development`, `asset-management`, `ui-ux-design`, `website-architecture`, `quality-assurance`.

## Workflow

1. **Validate inputs**: Confirm the target repository path is readable. If missing, set handoff status to `blocked` and request the exact repository path or files.
2. **Map repository layout**: List top-level directories, entry points, README files, license files, changelog, and build/packaging manifests (such as `package.json`, `pyproject.toml`, `Cargo.toml`, `CMakeLists.txt`, `*.spec`).
3. **Inspect primary documentation and code**: Read READMEs and key UI/entry source files to verify actual user-facing capabilities. Never rely on filenames alone to claim a feature exists.
4. **Extract technology stack**: Record languages, frameworks, runtime targets, and packaging tools with exact manifest source references.
5. **Audit distribution and links**: Check for verified GitHub links, release installers, store URLs, or documentation links. If official download or installation details are absent, record them under `unknowns` as `owner_input_required`.
6. **Inventory visual and brand assets**: Locate logos, app icons (`.ico`, `.icns`, `.svg`, `.png`), screenshots, demo GIFs/videos, and any CSS/QML/theme color definitions.
7. **Classify evidence**: Tag every entry as `verified` (with `source_ref`), `inferred` (with reasoning), or `owner_input_required`.
8. **Write `project-brief.json`**: Set `meta.status` to `review_required` if any essential public info is missing in `unknowns`, otherwise `approved` when confirmed complete.
9. **Emit handoffs**: If running in a multi-skill workflow, write pending handoff JSON files following `shared/TASK_HANDOFF_SPEC.md`.

## Validation Criteria

- `.showcase-workspace/project-brief.json` parses as valid JSON.
- Every item in `features` and `tech_stack` includes `evidence_status` and `source_ref`.
- Zero invented download URLs, pricing, user metrics, or unverified features exist in the file.
- Every missing essential fact (e.g., official download link, license, app status) appears explicitly in `unknowns`.
- Existing application source code remains completely untouched.

## Error Handling and Escalation

- **Empty or unreadable repository**: Log blocker in `.showcase-workspace/blockers.md`, mark handoff `blocked`, and list the missing path or permission needed.
- **Conflicting docs vs. code**: Follow `shared/COMMUNICATION_PROTOCOL.md` precedence (owner statement > live code/configs > README > secondary refs) and note the discrepancy in `changelog`.
- **Huge monorepo**: Scope inspection to the target application directory and its shared dependencies; record out-of-scope packages explicitly.
- **Secrets encountered**: Never copy API keys, tokens, `.env` values, or credentials into `project-brief.json`.

## Task Handoff

Use `shared/TASK_HANDOFF_SPEC.md` (`TASK-PA-<NNN>`). Only mark the handoff `completed` or `review_required` after `project-brief.json` passes the validation criteria above.
