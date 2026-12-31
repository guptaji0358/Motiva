# Shared Communication Protocol

Skills in this collection do not rely on undocumented conversational memory. All cross-skill collaboration happens through two explicit mechanisms:

1. **Shared project files** inside `.showcase-workspace/`.
2. **Structured task handoffs** stored in `.showcase-workspace/handoffs/`.

## 1. Canonical Shared Workspace Layout

```text
.showcase-workspace/
├── project-brief.json       # Written by: project-analysis
├── research-notes.md        # Written by: application-research
├── content-deck.md          # Written by: content-development
├── asset-manifest.json      # Written by: asset-management
├── design-system.md         # Written by: ui-ux-design
├── architecture-spec.md     # Written by: website-architecture
├── build-log.md             # Written by: frontend-development
├── seo-report.md            # Written by: seo-optimization
├── qa-report.md             # Written by: quality-assurance
├── blockers.md              # Append-only log updated by any skill encountering a blocker
└── handoffs/
    └── HANDOFF-<id>.json    # Structured task handoff records
```

## 2. File Ownership Rules (Single-Writer Principle)

- Every primary file in `.showcase-workspace/` has exactly **one owning skill** that may create or overwrite it.
- Any other skill may **read** the file freely.
- If a downstream skill discovers an error or omission in another skill's file, it MUST **not** silently overwrite that file. Instead, it logs an entry in `.showcase-workspace/blockers.md` and creates a targeted handoff back to the owning skill.
- Exception: `blockers.md` is append-only and may be appended to by any skill.

## 3. Evidence Tagging Standard

Every factual claim about the target application across all shared files must carry an explicit status tag:

- `verified` - Directly observed in source code, repository config, README, live URL, or user-provided artifact. Include a source reference (file path, line range, or URL).
- `inferred` - Reasonably derived from verified facts (for example, inferring desktop target OS from Qt/Windows packaging files). Must state the basis and requires review before publishing as a claim.
- `owner_input_required` - Missing essential information that cannot be verified from available evidence (such as official download links, release license terms, pricing, or unprovided screenshots). Must remain a visible placeholder or explicit blocker.

Skills must never promote `inferred` or `owner_input_required` items to `verified` without new primary evidence.

## 4. Approval Gate Markers

Key decision files (`project-brief.json`, `content-deck.md`, `design-system.md`, `architecture-spec.md`) include a header status field:

- `draft` - Work in progress or awaiting verification.
- `review_required` - Complete draft with unresolved `owner_input_required` items or major decisions needing confirmation.
- `approved` - Confirmed ready for downstream consumption.

Downstream skills should inspect the status marker before consuming an input file. If a required upstream file is `draft` or `review_required`, the skill may proceed only on `verified` items and must flag dependent sections as blocked.

## 5. Conflict Resolution Order

When two sources disagree, apply this strict precedence:

1. Explicit user/owner confirmation in the current task.
2. Live verified repository source code, build configs, and release artifacts.
3. Up-to-date README or official website copy.
4. Benchmark research notes or secondary references.

Record any resolved conflict in the owning file's `decisions` or `changelog` section so downstream skills see the rationale.

## 6. Independent Execution Rule

A skill may be invoked directly without running earlier skills, provided the caller supplies the minimum required input file or equivalent structured input matching the skill's input contract. When an optional upstream file is missing, the skill must record that omission in its output rather than halting unnecessarily.
