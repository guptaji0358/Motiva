# Module: ProgressCheck Skill Integration

## Purpose

Manages discovery, inspection, trusted installation, verification, honest status tracking, and runtime integration of the optional `ProgressCheck` skill dependency. Ensures the agent never invents repository URLs or pretends an uninstalled/unconnected dependency is active.

## Activation Conditions

- Run once during initialization when `autonoma` activates.
- Re-run when the user supplies a `ProgressCheck` path/URL, completes an authorization step, or asks to check/install dependencies.

## Operating Instructions

1. **Detect Existing Installation**: Check standard skill locations and active skill catalogs for `progress-check`, `progresscheck`, or `ProgressCheck`:
   - Current workspace: `.claude/skills/`, `.agents/skills/`, `skills/`
   - User home directory: `~/.claude/skills/`, `~/.agents/skills/`
   - Active environment skill list / MCP tool registry
   - Any path explicitly provided by the user
2. **Inspect If Found**:
   - Read the target `SKILL.md` (and any referenced scripts/configs).
   - Extract exact capabilities: accepted inputs, checkpoint format, verification signals, and any required auth/connections.
   - Audit for safety: check for unexpected outbound network calls, credential scraping, destructive commands, or obfuscated scripts. Flag risks to the user before enabling.
3. **Locate Trusted Source If Missing**:
   - Do **not** invent, guess, or hardcode a repository URL.
   - Consult `config/dependencies.md` for the last verified discovery state.
   - If the environment has live search/registry access, search for an official or trusted standalone `ProgressCheck` skill package (`SKILL.md`).
   - Validate repository provenance, owner, license, and exact `SKILL.md` structure before downloading.
   - If no official/trusted standalone source exists (as confirmed in the 2026-12-27 discovery check), record status `Unavailable - Fallback Active`, inform the user briefly in one line, and continue with the built-in checklist and validator.
4. **Download/Install If Verified Source Exists**:
   - Install into the appropriate skills directory (or instruct the user if network/permission restrictions block automated download; mark `Install Blocked`).
   - Never overwrite an existing skill without user confirmation.
5. **Verify Installation**:
   - Confirm `SKILL.md` exists, parses valid YAML frontmatter (`name`, `description`), and all referenced files are present.
   - If verification fails, revert or mark `Install Blocked` with the exact failure reason.
6. **Handle User Authorization / Connection**:
   - If `ProgressCheck` requires account login, API keys, MCP connection, or OAuth, never ask for passwords/tokens in chat.
   - Mark status `Installed (Unconnected)` and ask the user to perform the connection/authorization themselves, specifying the exact UI or CLI step required.
7. **Integrate Into Execution Loop**:
   - When status is `Connected`: invoke `ProgressCheck` at milestone boundaries (after planning, after each subtask enters `Needs Verification`, and at final close-out). Combine its findings with `modules/completion-validator.md`.
   - When status is `Installed (Unconnected)` or `Unavailable - Fallback Active`: use the built-in `modules/task-execution.md` and `modules/completion-validator.md` loop transparently. Never claim `ProgressCheck` ran when it did not.

## Inputs and Outputs

- **Inputs**: `config/dependencies.md`, local skill directories, optional user-supplied path/URL, live search results (if missing).
- **Outputs**: Verified dependency status (`Connected`, `Installed (Unconnected)`, `Unavailable - Fallback Active`, or `Install Blocked`), extracted capability summary (if installed), safety audit note, and integration hook decision.

## Dependencies

- `config/dependencies.md` (status registry and trusted-source rules)
- `config/execution-rules.md` (autonomy thresholds for installs/auth)
- `modules/communication.md` (honest, concise status reporting)
- `modules/completion-validator.md` (fallback verification when `ProgressCheck` is unavailable)

## Integration Rules

- Run detection once per session unless the user changes dependency state.
- Status reported to the user must strictly match the verified status from this module.
- Never block core task execution solely because optional `ProgressCheck` is absent; fall back seamlessly.

## Error Handling

- **No public source found**: Record `Unavailable - Fallback Active`. State clearly that no official standalone URL was found and built-in validation is active.
- **Network/permission restriction during install**: Record `Install Blocked`. Provide the verified source URL (only if actually discovered) and concise manual install steps.
- **Safety audit warning**: Do not auto-enable. Present specific findings and wait for explicit user decision.
- **Installed but failing health check**: Downgrade status to `Installed (Unconnected)` or `Install Blocked` with exact error output and fall back to built-in tracking.
