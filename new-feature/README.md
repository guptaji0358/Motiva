# Motiva Living Workspace — engineering memory

This folder is the source of truth for the Living Workspace feature. A future Claude session, a
developer, or an autonomous agent must be able to continue from these files alone, without the
original chat.

**Status at creation (2026-12-12): architecture planning complete. Implementation NOT started.**
Status update (2026-12-23): this line is historical. Implementation exists on unmerged branches
(M01 done; M02–M05 partly; M06 T05 done; M06 T07 open). See [PROGRESS.md](PROGRESS.md).

## Continuation protocol (read in this order)

1. `README.md` (this file).
2. `PROGRESS.md` — what is done, what is blocked, the next unblocked task.
3. `DECISIONS.md` — settled choices. Do not reopen one without new evidence.
4. `RISKS_AND_LIMITATIONS.md` — what is impossible or unverified. Read before designing anything
   that assumes Windows will do something.
5. The current milestone file in `milestones/` (the first one in `PROGRESS.md` that is not `done`).
6. The topic docs that the milestone lists under "Relevant docs".
7. The repository itself: `scripts/src/WindowsDesktopWallpaper.cpp`, `WallpaperManager.cpp`, and
   whatever the milestone names. Source code beats these documents.
8. Repository memory: `.claude/memory/index.md` (project rule: read it before inspecting source).

## Safe resume procedure

1. `git status` and `git log --oneline -5`. Note the branch. The planning commit (if any) is listed
   in `PROGRESS.md`. Do not assume the tree matches the docs.
2. Check whether the milestone's prerequisites in `PROGRESS.md` are `done`. If not, stop and pick the
   earliest unblocked task.
3. Before writing code: write the task's intent into `PROGRESS.md` as `in progress` with the date.
4. Implement one task at a time. Keep changes inside the files the milestone lists.
5. Run the tests the milestone lists. Paste actual results into `PROGRESS.md` and the milestone
   file. Never write a result you did not observe. If a test needs a real desktop, Explorer restart,
   or a second monitor and you cannot run it, mark it `NOT RUN` with the reason.
6. Update `CHANGELOG.md`, `PROGRESS.md`, and any topic doc whose facts changed. Mark each fact
   `verified`, `assumed`, or `open`.
7. Respect the hard rules below. If a task would violate one, stop and record an open question.

## Hard rules (summary; full text in REQUIREMENTS.md)

- Native Windows desktop icons stay native. No duplicate, fake, or replacement icons, ever.
- Explorer owns identity, open, rename, delete, selection, native drag, and icon rendering.
- Do not use undocumented ListView (`LVM_*`) writes as the core mechanism. Reads for diagnostics only,
  and only behind a flag.
- Do not reuse or modify Binary Rain code, styling, or dependencies.
- Do not modify the existing Virtual Desktop Preview's behaviour. Its fake icons (`VdDesktopChrome`) are
  a preview-only mock and must not become a basis for this feature.
- Do not delete or move user files. Motiva stores only layout metadata.
- Commit or push only when the user explicitly asks.
- Never record a test as passed unless it was run and its output was captured.

## Document map

| File | Purpose |
|---|---|
| [PRODUCT_VISION.md](PRODUCT_VISION.md) | What the feature is and is not |
| [REQUIREMENTS.md](REQUIREMENTS.md) | Functional and non-functional requirements with IDs |
| [TECHNICAL_RESEARCH.md](TECHNICAL_RESEARCH.md) | Feasibility of each product requirement |
| [WINDOWS_SHELL_INTEGRATION.md](WINDOWS_SHELL_INTEGRATION.md) | Shell APIs, Explorer lifecycle, identity |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Improved subsystem architecture, ownership, threading |
| [COMPONENT_CONTRACTS.md](COMPONENT_CONTRACTS.md) | Interfaces between components |
| [DATA_MODEL.md](DATA_MODEL.md) | Identities (accepted D-014); layout storage is SQLite (D-010), schema not yet designed |
| [MULTI_MONITOR_DESIGN.md](MULTI_MONITOR_DESIGN.md) | Viewport modes and what is actually possible |
| [ORGANIZATION_ENGINE.md](ORGANIZATION_ENGINE.md) | Regions, groups, snapping, conflicts |
| [PERSISTENCE_AND_RECOVERY.md](PERSISTENCE_AND_RECOVERY.md) | Atomic writes, backups, reconciliation, rollback |
| [RISKS_AND_LIMITATIONS.md](RISKS_AND_LIMITATIONS.md) | Risk register and open questions |
| [TEST_STRATEGY.md](TEST_STRATEGY.md) | Test levels, environments, evidence rules |
| [IMPLEMENTATION_ROADMAP.md](IMPLEMENTATION_ROADMAP.md) | Milestone order, dependencies, gates |
| [DECISIONS.md](DECISIONS.md) | Decision log (D-001 …) |
| [PROGRESS.md](PROGRESS.md) | Live status and next task |
| [CHANGELOG.md](CHANGELOG.md) | Dated log of documentation and code changes |
| [milestones/](milestones/) | M01–M06 task lists |
| [research/](research/) | API findings, compatibility matrix, experiment log |

## Terminology

- **Shell desktop**: the real Windows desktop, hosted by Explorer (`Progman`, `WorkerW`,
  `SHELLDLL_DefView`, a `SysListView32` "FolderView").
- **Shell item**: a file, folder, shortcut, or other object shown by Explorer on the desktop.
- **Workspace**: Motiva's logical coordinate space and its regions, groups, and layout metadata.
- **Viewport**: the part of the workspace a monitor currently shows.
- **Ambient layer**: Motiva's wallpaper-level rendering behind the icons.
