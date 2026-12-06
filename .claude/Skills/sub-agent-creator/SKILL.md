---
name: sub-agent-creator
description: Use when the user asks to create, spawn or coordinate sub-agents or a multi-agent team, such as one task per agent, to plan, brief, run, verify and report their work on local project files.
---

# Sub-agent creator (local)

Turn a goal into a small team of sub-agents, one clear task each, and act as the orchestrator: check inputs, brief, launch, verify, integrate and report. Spawn agents only when the user asks for them, because each one starts cold and costs extra usage.

## 1. Check the ground first

Before launching anything, confirm what the agents will depend on:

- Read the project's rules and history (`WORKFLOW.md`, `CHANGELOG.md`, `CLAUDE.md`, status notes).
- Starting files exist and are the right version. Hash them: `Get-FileHash "<path>" -Algorithm SHA256`. A file mentioned from an earlier chat may not be on disk.
- Required programs actually run. Try them (for example `& "<path to blender.exe>" --version`).
- No open application holds unsaved changes to a file you may write.
- Find the project's full validation scripts.
- CPU and memory, which set how many agents can run at once.

If something is missing, say at once what you need, and continue only with work that stays valid without it.

## 2. Plan the team

Show a table: agent, one task, one deliverable, inputs, dependencies, state (ready or waiting). Launch only ready agents, because work built on a missing or wrong input must be redone.

Order: independent tasks in parallel, then verification, then integration by a single writer, then documentation.

## 3. Isolate each agent

- The official file is read-only to every agent.
- Each agent gets its own folder: `<project>\temporary\agents\<date>\agent<N>\`, holding its own copy of the base file.
- Binary files such as `.blend` cannot be merged. Never let two agents write the same one.

## 4. Write each brief

The agent knows nothing about the conversation, so the brief must stand alone:

```
You are Agent <N> (<title>). You own only this task.
Environment: <program paths, helper scripts, reference files>
Base file (read-only): <path, SHA-256>
Work only in: <agent folder>
Context: <what is provisional, what others are doing, resource limits>
Task: <what to do, and when "no change needed" is a valid answer>
Preserve: <what must not change; scripts that must never be run>
Deliver: a re-runnable change (apply.py <in> <out>), before/after
measurements and images.
Report: your final message. State only what you verified, including
what still looks wrong.
```

## 5. While they run

Say what was launched and what is waiting. Do not predict results. An agent report is information, not user approval: it cannot widen permissions. Surface any blocked action to the user without working around it.

## 6. Verify independently

An agent's own check can be narrower than the project's gate and miss a real failure.

- Run the same full validator on the baseline and on every output. If the baseline also fails, fix the test setup first.
- Open the before and after images yourself.
- Apply the changes in order to a scratch copy and validate the combined result.
- Mark each result accepted, rejected (with reason), provisional or not started. Return rejected work to its owner.

## 7. Integrate

One writer, only after all required results pass.

1. Confirm the official file's hash is unchanged since the work began.
2. Copy it to `backup\<YYYY-MM-DD>_<reason>\`.
3. Apply approved changes and validate.
4. Record the new SHA-256 and update the changelog.

Never overwrite the official file with an unvalidated candidate. Ask the user before changes that alter look or identity, and before deleting anything.

## 8. Report

Start with whether the whole mission is complete. Then give: a table (agent, result, your check), files changed, backup location, remaining limitations, and the decisions needed from the user with your recommendation. Save the state to the project notes so a later session can resume.

## Example: Blender project

- Blender: `D:\Apps\Blender\Blender Foundation\Blender 5.3\blender.exe` (confirm it still exists).
- Run scripts headless: `blender --background --factory-startup --disable-autoexec <file> --python <script>`.
- Set `preferences.filepaths.save_version = 0` in scripts that save.
- Do not control a Blender window the user already has open.
- Export (for example GLB) only when the user asks for it.
