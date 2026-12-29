#!/usr/bin/env python3
"""Automated structural and contract validator for the autonoma skill."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent

REQUIRED_FILES = [
    "SKILL.md",
    "config/execution-rules.md",
    "config/dependencies.md",
    "modules/required-skills-gate.md",
    "modules/autonomous-engine.md",
    "modules/progresscheck-integration.md",
    "modules/task-execution.md",
    "modules/interactive-task-manager.md",
    "modules/smart-ask-window.md",
    "modules/communication.md",
    "modules/completion-validator.md",
    "docs/USAGE.md",
    "docs/VALIDATION_REPORT.md",
]

MODULE_FILES = [f for f in REQUIRED_FILES if f.startswith("modules/")]

REQUIRED_MODULE_SECTIONS = [
    "## Purpose",
    "## Activation Conditions",
    "## Operating Instructions",
    "## Inputs and Outputs",
    "## Dependencies",
    "## Integration Rules",
    "## Error Handling",
]

CANONICAL_STATES = [
    "Pending",
    "In Progress",
    "Blocked",
    "Completed",
    "Needs Verification",
]

BANNED_PHRASES_DOCUMENTED = [
    "Should I continue?",
    "Would you like me to proceed?",
    "Shall I investigate further?",
]


def check(results, name, passed, detail=""):
    results.append((name, passed, detail))


def parse_frontmatter(text):
    m = re.match(r"^---\r?\n(.*?)\r?\n---\r?\n", text, re.S)
    if not m:
        return {}
    data = {}
    for line in m.group(1).splitlines():
        if ":" in line:
            k, v = line.split(":", 1)
            data[k.strip()] = v.strip()
    return data


def main():
    results = []

    # 1. Directory & required files check
    missing = [f for f in REQUIRED_FILES if not (ROOT / f).is_file()]
    check(
        results,
        "required_files_exist",
        len(missing) == 0,
        f"Missing: {missing}" if missing else f"All {len(REQUIRED_FILES)} files present",
    )

    # 2. Single SKILL.md entry point rule
    skill_mds = [str(p.relative_to(ROOT)).replace("\\", "/") for p in ROOT.rglob("SKILL.md")]
    check(
        results,
        "single_skill_entrypoint",
        skill_mds == ["SKILL.md"],
        f"Found SKILL.md files: {skill_mds}",
    )

    # 3. SKILL.md frontmatter & quality checks
    skill_path = ROOT / "SKILL.md"
    skill_text = skill_path.read_text(encoding="utf-8") if skill_path.is_file() else ""
    fm = parse_frontmatter(skill_text)
    name = fm.get("name", "")
    desc = fm.get("description", "")
    name_ok = bool(re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", name)) and len(name) <= 64
    desc_ok = 20 <= len(desc) <= 1024
    lines_ok = len(skill_text.splitlines()) < 500
    dashes_ok = ("\u2014" not in skill_text) and ("\u2013" not in skill_text)
    check(results, "skill_frontmatter_name", name_ok, f"name='{name}'")
    check(results, "skill_frontmatter_description", desc_ok, f"len={len(desc)}")
    check(results, "skill_line_limit", lines_ok, f"lines={len(skill_text.splitlines())}")
    check(results, "skill_no_em_en_dashes", dashes_ok, "Checked U+2014 and U+2013")

    # 4. SKILL.md references all config, module, docs, and script files
    refs_to_check = [f for f in REQUIRED_FILES if f != "SKILL.md"] + ["scripts/validate_skill.py"]
    unreferenced = [f for f in refs_to_check if f not in skill_text]
    check(
        results,
        "skill_references_all_files",
        len(unreferenced) == 0,
        f"Unreferenced: {unreferenced}" if unreferenced else f"All {len(refs_to_check)} paths referenced",
    )

    # 5. Every module contains all 7 required sections
    section_errors = []
    for rel in MODULE_FILES:
        p = ROOT / rel
        if not p.is_file():
            continue
        txt = p.read_text(encoding="utf-8")
        absent = [s for s in REQUIRED_MODULE_SECTIONS if s not in txt]
        if absent:
            section_errors.append(f"{rel}: missing {absent}")
    check(
        results,
        "module_required_sections",
        len(section_errors) == 0,
        "; ".join(section_errors) if section_errors else f"All {len(MODULE_FILES)} modules have all 7 sections",
    )

    # 6. Shared rules define all 5 canonical task states
    rules_path = ROOT / "config/execution-rules.md"
    rules_text = rules_path.read_text(encoding="utf-8") if rules_path.is_file() else ""
    missing_states = [s for s in CANONICAL_STATES if s not in rules_text]
    check(
        results,
        "canonical_task_states",
        len(missing_states) == 0,
        f"Missing states: {missing_states}" if missing_states else "All 5 states defined",
    )

    # 7. Communication module lists banned permission-seeking phrases
    comm_path = ROOT / "modules/communication.md"
    comm_text = comm_path.read_text(encoding="utf-8") if comm_path.is_file() else ""
    missing_banned = [p for p in BANNED_PHRASES_DOCUMENTED if p not in comm_text]
    check(
        results,
        "communication_banned_phrases",
        len(missing_banned) == 0,
        f"Missing: {missing_banned}" if missing_banned else "All required banned phrases listed",
    )

    # 8. ProgressCheck honesty rule (no fake GitHub URL invented)
    dep_path = ROOT / "config/dependencies.md"
    pc_path = ROOT / "modules/progresscheck-integration.md"
    dep_text = dep_path.read_text(encoding="utf-8") if dep_path.is_file() else ""
    pc_text = pc_path.read_text(encoding="utf-8") if pc_path.is_file() else ""
    no_fake_url = not bool(re.search(r"https?://github\.com/[^\s)]*progresscheck", dep_text + pc_text, re.I))
    honest_fallback = ("Fallback Active" in dep_text) and ("Fallback Active" in pc_text)
    check(
        results,
        "progresscheck_no_fabricated_url",
        no_fake_url and honest_fallback,
        "No fabricated ProgressCheck URL; fallback active documented",
    )

    # 9. Smart Ask Window required fields & Execution Strategy options
    ask_path = ROOT / "modules/smart-ask-window.md"
    ask_text = ask_path.read_text(encoding="utf-8") if ask_path.is_file() else ""
    ask_fields = [
        "Missing information:",
        "Why it is required:",
        "Question:",
        "Suggested answers:",
        "Custom answer:",
        "Solo sequential",
        "Sub-agents via `sub-agent-creator`",
        "Session-build + Sub-agents",
    ]
    missing_ask = [f for f in ask_fields if f not in ask_text]
    check(
        results,
        "smart_ask_window_fields_and_strategy",
        len(missing_ask) == 0,
        f"Missing fields: {missing_ask}" if missing_ask else "All Ask Window fields and execution strategy options present",
    )

    # 10. Required Skills Gate (fail-fast BROKEN, checks both spellings + sub-agent-creator)
    gate_path = ROOT / "modules/required-skills-gate.md"
    gate_text = gate_path.read_text(encoding="utf-8") if gate_path.is_file() else ""
    gate_tokens = [
        "session-build-according-capablities",
        "session-build-according-capabilities",
        "sub-agent-creator",
        "BROKEN - Missing Required Skill(s)",
        "Required Skills Ready",
    ]
    missing_gate = [t for t in gate_tokens if t not in gate_text]
    check(
        results,
        "required_skills_gate_contract",
        len(missing_gate) == 0,
        f"Missing tokens: {missing_gate}" if missing_gate else "Both spellings, sub-agent-creator, and BROKEN fail-fast gate verified",
    )

    passed_count = sum(1 for _, ok, _ in results if ok)
    total = len(results)
    print(f"Validation summary: {passed_count}/{total} checks passed")
    for name, ok, detail in results:
        status = "PASS" if ok else "FAIL"
        print(f"  [{status}] {name}: {detail}")

    return 0 if passed_count == total else 1


if __name__ == "__main__":
    sys.exit(main())
