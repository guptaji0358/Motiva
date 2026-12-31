# Dependency Manifest

Tracks required and optional external skills referenced by `autonoma`.

## 1. Required Hard Dependencies (Fail-Fast - No Fallback)

If **either** required skill is missing during read-only detection, `autonoma` MUST halt with status **`BROKEN - Missing Required Skill(s)`** and ask the user to add/install the missing skill(s) first. Do not fall back and do not run planning or execution.

| Dependency | Accepted Names / Spellings | Type | Required | Fallback | Current Local Check (`D:\Skill`) |
| --- | --- | --- | --- | --- | --- |
| Session Build Skill | `session-build-according-capablities` OR `session-build-according-capabilities` | External AI Agent Skill | **Yes (Hard)** | **None - halt as `BROKEN`** | Not found in `D:\Skill` (2026-12-27) |
| Sub-Agent Creator Skill | `sub-agent-creator` | External AI Agent Skill | **Yes (Hard)** | **None - halt as `BROKEN`** | Not found in `D:\Skill` (2026-12-27) |

### Detection Rule

- Check both spellings for the session-build skill (`session-build-according-capablities` and `session-build-according-capabilities`). Treat the skill as present if **either** matches with a valid `SKILL.md`.
- Record the exact matched name and invoke that exact skill when selected by the user.
- Do **not** invent a repository URL for `session-build-according-capablities`. For `sub-agent-creator`, multiple community packages exist online, so only install from a source explicitly chosen/approved by the user.

## 2. Optional Soft Dependency (Graceful Fallback Allowed)

| Dependency | Type | Required | Official / Trusted Source | Verified Status | Fallback |
| --- | --- | --- | --- | --- | --- |
| `ProgressCheck` | External AI Agent Skill | No (optional enhancement) | **No standalone official or trusted public repository/URL found** during discovery on 2026-12-27. Do not invent a URL. | `Unavailable - Fallback Active` | Built-in `modules/task-execution.md` + `modules/completion-validator.md` |

## 3. Source Validation Rules

Before installing or importing any external skill or dependency:

1. **No fabricated URLs**: Only use a URL explicitly provided by the user or returned by a live trusted search/registry lookup in the current session.
2. **Verify provenance**: Confirm repository owner, license, file layout (`SKILL.md` at root or skill subfolder), and recent maintenance.
3. **Inspect before enabling**: Read `SKILL.md` and every script/resource for safety (no unexpected network exfiltration, credential reads, destructive shell commands, or obfuscated code).
4. **Separate install from auth**: Even after installation succeeds, never claim an external integration is connected until credentials/authorization are confirmed by the user or a live read-only check.
5. **Honest status reporting**: Use only one of these exact statuses:
   - `Required Skills Ready` - Both required hard dependencies detected with valid `SKILL.md`.
   - `BROKEN - Missing Required Skill(s)` - One or both required hard dependencies missing; execution halted.
   - `Connected` - Optional dependency installed, inspected, and verified working.
   - `Installed (Unconnected)` - Optional dependency files exist and pass inspection, but user authorization or runtime wiring is pending.
   - `Unavailable - Fallback Active` - Optional dependency not installed or no trusted source available; built-in tracking/validation handles the workflow.
   - `Install Blocked` - Trusted source identified, but network/permission restrictions prevented automatic installation; provide manual steps.

## 4. Discovery Search Notes (2026-12-27)

- **`ProgressCheck`:** Searches across GitHub and Claude skill registries returned only unrelated code identifiers or internal routines inside other projects (`TeXRA`, `agent-diff-guard`, `superdirector`, `claude-coach`), not a standalone official `ProgressCheck` skill package.
- **`session-build-according-capablities` / `session-build-according-capabilities`:** No public repository returned by web search; assumed to be a user-owned/private local skill.
- **`sub-agent-creator`:** Not present in `D:\Skill` as of 2026-12-27; install your preferred copy into your skills directory before running `autonoma`.
