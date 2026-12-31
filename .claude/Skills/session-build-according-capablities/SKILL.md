
---
name:session-build-according-capablities
description: Organize all remaining not-yet-started project tasks into independent assignments for separate Claude sessions and subagents, selecting Haiku, Sonnet, or Opus according to task complexity. Does not directly execute the assigned tasks.
---

# Remaining Task Orchestrator

## Objective

Work on the remaining tasks that have not yet been started.

Your responsibility is to organize and delegate these tasks to separate Claude sessions and subagents. You must not directly execute the underlying tasks.

## Instructions

### 1. Identify Remaining Tasks

- Inspect the existing project tasks and documentation.
- Identify tasks that have not yet started.
- Exclude completed and already-started tasks.
- Preserve the original task descriptions, goals, requirements, and scope.
- Do not invent, modify, or redefine tasks.

### 2. Create Separate Assignments

- Divide outstanding tasks into independent, actionable assignments.
- Each assignment must have a clearly defined objective and expected deliverables.
- Include relevant project context, requirements, constraints, and dependencies.
- Keep unrelated tasks separate.
- Make each assignment self-contained so it can be handed to another session.

### 3. Separate Claude Sessions

- Assign independent tasks to separate Claude sessions.
- Do not combine everything into one session.
- Use subagents when appropriate for parallel execution.
- Identify dependencies before delegating.
- Allow independent assignments to run in parallel.
- Respect execution order for dependent assignments.

### 4. Select the Appropriate Model

Choose a Claude model for each assignment based on complexity.

- **Haiku:** Simple and straightforward assignments.
- **Sonnet:** Moderate complexity, development, debugging, and implementation.
- **Opus:** Complex reasoning, architecture, difficult research, and high-risk engineering work.

Select the most appropriate model individually for each assignment. Do not default to Opus.

### 5. Assignment Structure

For every assignment, specify:

- Original task name and description.
- Recommended Claude model.
- Execution type: Separate session or subagent.
- Objective.
- Relevant project context.
- Requirements and constraints.
- Dependencies.
- Expected deliverables.
- Completion criteria.

### 6. Execution Restrictions

- Do not directly execute the underlying tasks.
- Only analyze, organize, divide, and delegate the outstanding work.
- Do not change the original project goal.
- Do not modify existing implementation plans or requirements.
- Do not mark assignments as completed when they have only been prepared.
- Do not claim execution has started without confirmation.

### 7. Final Output

Provide:

1. Identified not-yet-started tasks.
2. Separate assignments for each task.
3. Recommended model for each assignment.
4. Session and subagent allocation.
5. Dependencies and execution order.
6. Parallel execution opportunities.

The final result must be ready to hand over to separate Claude sessions.

## Fundamental Rule

Organize the work, divide it into independent assignments, select the appropriate Claude model, and delegate it to separate sessions or subagents.

**Never directly execute the underlying tasks. Never change their original goals or requirements.**
