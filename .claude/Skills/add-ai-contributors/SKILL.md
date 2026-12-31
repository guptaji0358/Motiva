---
name: add-ai-contributors
description: Use when the user says "add AI contributors", "add <name> as <role>" to a project, or asks to list an AI in a project's ai_contributors on the live Projects API (roveuth.com). Adds the contributor via scripts/tools/add_ai_contributor.py and verifies it on the live API.
---

# Add AI contributors to a project

Projects on the live site show an `ai_contributors` list (name + role). It is stored
by the Projects API at `https://roveuth.com`. Writes need the server's write token.

## Steps

1. Collect the request: project slug (for example `codelens`), name, and role.
   If the user gives only a name, ask for the role. Do not invent a role.
2. Check the token is set in the environment as `PROJECTS_API_TOKEN`.
   **Never write the token into any file, commit, or chat message.**
   If it is not set, ask the user to set it for the session, for example:
   `$env:PROJECTS_API_TOKEN = "<write token>"` (PowerShell).
3. Run the script from the repo root (PowerShell):
   ```powershell
   python scripts/tools/add_ai_contributor.py <slug> --name "<Name>" --role "<Role>"
   ```
   Repeat `--name` / `--role` in matching order to add several at once.
   Use `--dry-run` first if the user wants to preview.
4. Read the result:
   - `Verified: live API now lists ...` → success.
   - `skip (already present)` → the name is already listed; nothing to do.
   - `Write failed: HTTP 401` → the token does not match the server's
     `PROJECTS_API_TOKEN`. Tell the user; do not retry with guessed values.
   - `Write failed: HTTP 500` → the server has no token configured.
   - `Cannot read project ... HTTP 404` → the slug is wrong.
5. Confirm with a live read:
   ```powershell
   curl.exe -s https://roveuth.com/api/projects/<slug>
   ```

## Notes

- The script only adds; it does not remove or edit existing contributors.
- Existing entries are kept in order. New ones are appended at the end.
- Known contributor seeds so far: CodeLens has Claude Code (AI Developer) and
  ChatGPT (AI Prompt Engineer).
