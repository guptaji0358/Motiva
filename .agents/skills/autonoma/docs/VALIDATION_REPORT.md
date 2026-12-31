# Validation Report: `autonoma`

Date: **2026-12-27**
Target Directory: `D:\Skill\autonoma\`
Automated Command: `python D:\Skill\autonoma\scripts\validate_skill.py`
Result: **13/13 checks passed (exit code `0`)**

## Summary

All required validation areas — including the hard-dependency `modules/required-skills-gate.md` (`session-build-according-capablities` / `session-build-according-capabilities` and `sub-agent-creator`) and the pre-execution Execution Strategy Ask Window — were verified against the actual files in `D:\Skill\autonoma\`. Structural and contract checks were executed via `scripts/validate_skill.py`. Runtime behavioral items (multi-turn LLM adherence) are verified via instruction contract audit and scenario walkthroughs.

## Validation Matrix

| # | Requirement | Verification Method | Status | Notes |
| --- | --- | --- | --- | --- |
| 1 | Complete directory structure | Automated (`required_files_exist`) | PASS | All 13 required files present under `D:\Skill\autonoma\`. |
| 2 | Main `SKILL.md` references all modules | Automated (`skill_references_all_files`, frontmatter, line limit, dash check) | PASS | `name='autonoma'`, description length `629` chars, `64` lines (< 500 limit), all 13 paths referenced, zero em/en-dashes. |
| 3 | Required external skills gate (fail-fast `BROKEN`) | Automated (`required_skills_gate_contract`) | PASS | Checks both `session-build-according-capablities` and `session-build-according-capabilities`, plus `sub-agent-creator`. Halts with `BROKEN - Missing Required Skill(s)` if either is missing (no fallback). |
| 4 | Optional `ProgressCheck` honesty rule | Automated (`progresscheck_no_fabricated_url`) | PASS | No fabricated `ProgressCheck` URL; `Unavailable - Fallback Active` documented with 2026-12-27 discovery notes. |
| 5 | Pre-execution "How to execute work?" Ask Window | Automated (`smart_ask_window_fields_and_strategy`) | PASS | Offers `Solo sequential`, `Sub-agents via sub-agent-creator`, `Session-build + Sub-agents`, and `Custom answer`. |
| 6 | Task selection and checklist updates | Automated (`canonical_task_states`) + contract walkthrough | PASS | All 5 canonical states defined (`Pending`, `In Progress`, `Blocked`, `Completed`, `Needs Verification`). |
| 7 | Adding tasks during execution | Contract walkthrough (`modules/interactive-task-manager.md`) | PASS (contract) | Preserves IDs and `[x] Completed` evidence; assigns next unused ID (`T-00X`); recomputes priority order. |
| 8 | Blocked tasks and recovery | Contract walkthrough (`modules/autonomous-engine.md` + `modules/completion-validator.md`) | PASS (contract) | Retry cap (3 per approach), anti-stall guard (2 stalled iterations), honest `[!] Blocked` state with exact unblock action. |
| 9 | Completion verification | Contract walkthrough (`modules/completion-validator.md`) | PASS (contract) | Blocks direct `In Progress` -> `Completed` transitions; enforces `Needs Verification` and concrete evidence before close-out. |
| 10 | No repetitive permission-seeking | Automated (`communication_banned_phrases`) | PASS | Explicitly bans "Should I continue?", "Would you like me to proceed?", and "Shall I investigate further?". |
| 11 | Single skill invocation activates full system | Automated (`single_skill_entrypoint`) | PASS | Confirmed exactly 1 `SKILL.md` exists in the entire directory tree (`['SKILL.md']`). |

## Automated Script Output

```text
Validation summary: 13/13 checks passed
  [PASS] required_files_exist: All 13 files present
  [PASS] single_skill_entrypoint: Found SKILL.md files: ['SKILL.md']
  [PASS] skill_frontmatter_name: name='autonoma'
  [PASS] skill_frontmatter_description: len=629
  [PASS] skill_line_limit: lines=64
  [PASS] skill_no_em_en_dashes: Checked U+2014 and U+2013
  [PASS] skill_references_all_files: All 13 paths referenced
  [PASS] module_required_sections: All 8 modules have all 7 sections
  [PASS] canonical_task_states: All 5 states defined
  [PASS] communication_banned_phrases: All required banned phrases listed
  [PASS] progresscheck_no_fabricated_url: No fabricated ProgressCheck URL; fallback active documented
  [PASS] smart_ask_window_fields_and_strategy: All Ask Window fields and execution strategy options present
  [PASS] required_skills_gate_contract: Both spellings, sub-agent-creator, and BROKEN fail-fast gate verified
```

## Current Environment Note

- Neither `session-build-according-capablities` / `session-build-according-capabilities` nor `sub-agent-creator` is currently present inside `D:\Skill\`. As designed, running `autonoma` right now will run read-only detection and report `BROKEN - Missing Required Skill(s)` until you install those two skills.
