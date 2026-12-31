# Skills linker

This file maps common requests to the project-local skills in `.claude/Skills/`.
When a user request matches a row below, load that skill and follow it — the user does not need to name the skill.

## How to use

1. Match the request against the "Use when" column.
2. Load the skill from the linked `SKILL.md` (use the skill's folder name as its id).
3. If multiple skills match, load the most specific one; load others only if needed.
4. If no local skill matches, proceed normally.

## Skill map

| Use when the user asks to... | Skill | Load |
|---|---|---|
| Add an AI contributor to a project's `ai_contributors` (live Projects API / roveuth.com) | `add-ai-contributors` | [SKILL.md](Skills/add-ai-contributors/SKILL.md) |
| Audit/redesign website buttons (icons, tooltips, accessible labels) across pages/components/themes | `button-icon-transformation` | [SKILL.md](Skills/button-icon-transformation/SKILL.md) |
| Use Code-Lens MCP during real development work to find bugs/limits/improvements (and discuss improvements before implementing) | `codelens-real-world-development` | [SKILL.md](Skills/codelens-real-world-development/SKILL.md) |
| Commit pending changes as groups (one commit per group, via LIAS git-commit-push; no push unless asked) | `git-commit-groups` | [SKILL.md](Skills/git-commit-groups/SKILL.md) |
| Audit Git branches, rank health, find dead/redundant branches, recover unmerged work, clean up only with approval | `github-branch-audit-cleanup` | [SKILL.md](Skills/github-branch-audit-cleanup/SKILL.md) |
| Audit/propagate Qt app icons and design/register Windows file-type icons & associations | `icon-design-and-registry` | [SKILL.md](Skills/icon-design-and-registry/SKILL.md) |
| Get source-file size/line stats, or store/look up user-confirmed facts (rooms, schedules, preferences, decisions) | `lias` | [SKILL.md](Skills/lias/SKILL.md) |
| Build/configure/integrate/test/maintain LIAS (local automations, RAG/knowledge, hooks/agents, autonomous automation) | `lias-local-intelligence-automation` | [SKILL.md](Skills/lias-local-intelligence-automation/SKILL.md) |
| Do a final read-only Git review before commit/PR, or detect stale agent/memory notes (runs LIAS `git-review`) | `motiva-git-review` | [SKILL.md](Skills/motiva-git-review/SKILL.md) |
| Produce a comprehensive, evidence-based project health/status/readiness audit | `project-health-audit` | [SKILL.md](Skills/project-health-audit/SKILL.md) |
| Initialize, audit, or incrementally maintain project memory for a codebase | `project-memory` | [SKILL.md](Skills/project-memory/SKILL.md) |
| Review project progress and report only what is completed vs. unfinished | `project-progress-review` | [SKILL.md](Skills/project-progress-review/SKILL.md) |
| Rate/retest/review the Code-Lens MCP as a real user (read-only; saves review privately) | `rate-codelens` | [SKILL.md](Skills/rate-codelens/SKILL.md) |
| Organize remaining not-yet-started tasks into independent session/subagent assignments (Haiku/Sonnet/Opus) without executing them | `session-build-according-capablities` | [SKILL.md](Skills/session-build-according-capablities/SKILL.md) |
| Create/spawn/coordinate sub-agents or a multi-agent team (plan, brief, run, verify, report) | `sub-agent-creator` | [SKILL.md](Skills/sub-agent-creator/SKILL.md) |
| Sync/update the website (`website/`) to reflect latest app changes (app is read-only) | `website-sync` | [SKILL.md](Skills/website-sync/SKILL.md) |

## Maintenance

- Add a row when a new local skill is added under `.claude/Skills/`.
- Keep "Use when" aligned with the skill's `description` in its `SKILL.md`.
- This file is a routing aid; the skill's own `SKILL.md` is authoritative.
