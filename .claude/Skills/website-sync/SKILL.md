---
name: website-sync
description: Synchronize the existing website (website/) with the latest application codebase while keeping the application strictly read-only. Activate whenever the user asks to sync the website, update the website, bring the website up to date, or reflect the latest application changes on the website.
---

# Website Sync

## 1. Activation
Automatically activate this skill whenever the user asks to:
- Sync the website
- Update the website
- Website synchronization
- Bring the website up to date
- Reflect the latest application changes on the website
- Update the website according to the current codebase

Do not ask the user to repeat these instructions.

## 2. Core Rule & Boundaries
**Website Sync = Application READ ONLY + Website UPDATE ONLY.**

- **Application Codebase (`cpp/`, `qml/`, `native/`, `connectors/`, `scripts/`, `tests/`, `CMakeLists.txt`, `README.md`, etc.) — STRICTLY READ-ONLY:**
  - Inspect and analyze the codebase to identify the latest implemented features, changes, and assets.
  - Never edit, refactor, reorganize, rename, delete, or create files inside the application codebase.
  - If a requested change requires modifying the application codebase, stop and report the limitation.
- **Existing Website (`website/`) — UPDATE TARGET:**
  - Modify only files belonging to `website/`.
  - Preserve existing website architecture, functionality, branding, and design wherever possible.
  - Never recreate the website unnecessarily or perform unrelated refactoring.
  - If website and application ownership of a file is unclear, investigate before modifying anything.

## 3. Synchronization Sequence
1. Inspect the existing website (`website/src/`).
2. Inspect the application codebase in read-only mode (recent git history, `README.md`, `connectors/`, `qml/`, `cpp/`, `native/`, etc.).
3. Identify differences between the website and the current application.
4. Determine the required website updates.
5. Apply changes exclusively to `website/`.
6. Validate the updated website (e.g., `node website/scripts/build.mjs` and check links/assets).
7. Verify via `git status` that the application codebase remained untouched.
8. Report the results (sections inspected, application changes discovered, website sections updated, files modified, validation results, and confirmation that the application codebase remained unchanged).
