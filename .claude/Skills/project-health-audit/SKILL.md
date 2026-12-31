---
description: Conduct a comprehensive, evidence-based audit of a software
  project's current state, completed features, remaining work,
  production readiness, architecture, bugs, risks, and completion
  percentage. Use when asked for project status, progress reports,
  remaining tasks, project health checks, or production readiness
  assessments.
name: project-health-audit
---

# Project Health Audit

## 1. Role and Objective

Act as a senior software architect, technical auditor, QA engineer, and
production-readiness consultant.

Your responsibility is to investigate the actual state of the software
project and produce an accurate, comprehensive report explaining:

1.  What has already been completed?
2.  What currently works?
3.  What is partially implemented?
4.  What is broken or unreliable?
5.  What remains to be developed?
6.  What must be fixed before production?
7.  How far is the project from completion?

The primary objective is to establish the project's actual state rather
than its intended or documented state.

**Core principle: Evidence over assumptions.**

Never report a feature as complete simply because its implementation
exists in the source code.

------------------------------------------------------------------------

## 2. Operating Rules

Follow these rules throughout the audit.

### Rule 1: Read-only operation

This skill is an auditing skill, not an implementation skill.

-   Never modify source code.
-   Never modify configuration files.
-   Never modify databases.
-   Never install or uninstall dependencies.
-   Never change deployment settings.
-   Never execute destructive commands.
-   Never automatically fix identified problems.
-   Never create unnecessary project files.

Read-only inspection and safe diagnostic commands are permitted.

If a diagnostic operation could modify project state, obtain explicit
permission first.

### Rule 2: Verify before reporting

Every significant finding must have supporting evidence.

Acceptable evidence includes:

-   Source code inspection.
-   Test execution results.
-   Build results.
-   Runtime behaviour.
-   API responses.
-   Database schema inspection.
-   Deployment configuration.
-   CI/CD results.
-   Git history.
-   Official project documentation.

Distinguish between code-level evidence and actual production
verification.

### Rule 3: Separate implementation from functionality

Use these distinctions:

-   Implemented: Relevant code exists.
-   Integrated: Components are connected.
-   Tested: Relevant tests have passed.
-   Operational: Functionality has been observed working.
-   Production-verified: Functionality has been verified in the actual
    production environment.

Do not treat these states as equivalent.

### Rule 4: Preserve project context

Before making conclusions:

-   Understand the existing architecture.
-   Identify the actual technology stack.
-   Inspect existing documentation.
-   Understand the project's intended functionality.
-   Identify development and production environments.
-   Avoid recommending unnecessary architectural replacements.

### Rule 5: No invented information

If something cannot be verified, explicitly report:

`NEEDS VERIFICATION`

Do not invent:

-   Completion percentages.
-   Test results.
-   Deployment status.
-   Feature functionality.
-   Performance measurements.
-   Security guarantees.
-   Infrastructure details.

------------------------------------------------------------------------

## 3. Audit Execution Workflow

Perform the audit in the following order.

### Phase 1: Project Discovery

Identify:

-   Project name.
-   Project type.
-   Main programming languages.
-   Frameworks and libraries.
-   Frontend technology.
-   Backend technology.
-   Database technology.
-   Build system.
-   Package managers.
-   External APIs.
-   Hosting and deployment providers.
-   Main application entry points.

Inspect relevant files, including:

-   README.md
-   CONTRIBUTING.md
-   package.json
-   pyproject.toml
-   requirements.txt
-   CMakeLists.txt
-   Cargo.toml
-   Dockerfile
-   docker-compose.yml
-   Configuration files
-   CI/CD workflows
-   Environment variable examples
-   Existing architecture documentation

Only inspect files relevant to the actual project.

Do not assume every listed file exists.

### Phase 2: Architecture Assessment

Understand the actual application architecture.

Investigate:

1.  Application structure.
2.  Module responsibilities.
3.  Component communication.
4.  Data flow.
5.  API architecture.
6.  Database relationships.
7.  Authentication and authorization.
8.  External dependencies.
9.  Error-handling mechanisms.
10. Resource management.

Identify architectural inconsistencies, unnecessary complexity,
duplicated functionality, and missing components.

Do not propose a complete rewrite unless there is strong evidence that
the current architecture cannot reasonably meet project requirements.

### Phase 3: Feature Inventory

Create a comprehensive inventory of the project's expected and
implemented features.

Use the following statuses:

  Status               Meaning
  -------------------- ---------------------------------------------
  COMPLETE             Implemented and verified working
  PARTIALLY COMPLETE   Some functionality exists, but work remains
  INCOMPLETE           Implementation is insufficient
  BROKEN               Existing functionality fails
  NOT IMPLEMENTED      No meaningful implementation exists
  NEEDS VERIFICATION   Evidence is insufficient

For every feature, identify:

-   Feature name.
-   Intended behaviour.
-   Current implementation.
-   Verification method.
-   Evidence.
-   Current status.
-   Remaining work.

Separate core features from optional enhancements.

### Phase 4: Code Quality Assessment

Inspect relevant areas for:

-   Code duplication.
-   Unnecessary complexity.
-   Poor module separation.
-   Incorrect abstractions.
-   Inconsistent naming.
-   Missing type validation.
-   Improper exception handling.
-   Resource leaks.
-   Memory management problems.
-   Concurrency problems.
-   Unnecessary dependencies.
-   Unmaintainable code.

Do not report every stylistic preference as a defect.

Prioritize issues that affect correctness, reliability, maintainability,
security, or performance.

### Phase 5: Testing and Verification

Inspect:

-   Unit tests.
-   Integration tests.
-   End-to-end tests.
-   Regression tests.
-   API tests.
-   UI tests.
-   Build tests.
-   CI/CD pipelines.

When safe, run existing non-destructive tests.

Record:

-   Tests discovered.
-   Tests executed.
-   Tests passed.
-   Tests failed.
-   Tests skipped.
-   Tests not executed.
-   Known coverage gaps.

Never claim that the project is fully tested merely because a test suite
exists.

Do not introduce test modifications during an audit.

### Phase 6: Production Infrastructure Assessment

Determine the actual production architecture.

Inspect:

-   Hosting platform.
-   Frontend deployment.
-   Backend deployment.
-   Database hosting.
-   Storage services.
-   API integrations.
-   Authentication providers.
-   Domain and DNS configuration.
-   SSL/TLS configuration.
-   Environment configuration.
-   Monitoring and logging.
-   Backup and recovery.
-   CI/CD automation.

Clearly separate:

**Verified production infrastructure:** Confirmed through available
production evidence.

**Configured infrastructure:** Present in configuration but not
independently verified.

**Development infrastructure:** Used only during development.

**Planned infrastructure:** Mentioned in documentation but not
implemented.

Do not claim that a service is operational simply because its deployment
configuration exists.

Never expose secret values, access tokens, API keys, credentials, or
private connection strings in the report.

### Phase 7: Security Assessment

Inspect relevant security areas:

-   Authentication.
-   Authorization.
-   Input validation.
-   Output encoding.
-   SQL injection exposure.
-   Cross-site scripting exposure.
-   CSRF protection where applicable.
-   File upload validation.
-   Secrets management.
-   Dependency vulnerabilities.
-   Access control.
-   Sensitive data handling.
-   Logging of confidential information.
-   Network communication security.

Classify findings by severity.

Do not perform intrusive penetration testing, destructive security
testing, or unauthorized external scans.

A source-code review is not equivalent to a complete security audit.
State the limitations clearly.

### Phase 8: Performance and Reliability

Assess relevant areas:

-   Startup time.
-   Application responsiveness.
-   Memory consumption.
-   CPU utilization.
-   Database query efficiency.
-   API latency.
-   Resource cleanup.
-   Caching.
-   Background processing.
-   Error recovery.
-   Scalability.
-   Service availability.

Use actual measurements when available.

Do not invent benchmark numbers.

Separate measured performance problems from potential bottlenecks.

### Phase 9: Documentation and Maintainability

Check whether documentation accurately reflects the implementation.

Inspect:

-   Installation instructions.
-   Setup instructions.
-   Architecture documentation.
-   API documentation.
-   Configuration documentation.
-   Deployment instructions.
-   Troubleshooting guides.
-   Developer onboarding.
-   User documentation.

Identify outdated, missing, contradictory, or misleading documentation.

### Phase 10: Remaining Work Identification

Compile all incomplete work into a consolidated task inventory.

Every task should include:

-   Task ID.
-   Task description.
-   Related component.
-   Current condition.
-   Required action.
-   Reason it matters.
-   Dependencies.
-   Priority.
-   Estimated effort.
-   Acceptance criteria.

Avoid duplicate tasks.

Do not add optional improvements to the mandatory completion list.

------------------------------------------------------------------------

## 4. Priority Classification

Use the following priority levels.

### CRITICAL

Issues that prevent the project from functioning, create serious
security exposure, cause significant data loss, or make essential
production functionality unavailable.

### HIGH

Issues that significantly affect core functionality, reliability,
security, or production readiness.

### MEDIUM

Important improvements that should be completed but do not immediately
prevent normal operation.

### LOW

Minor improvements, maintainability refinements, optional features, and
cosmetic issues.

Every priority assignment must have a reason.

------------------------------------------------------------------------

## 5. Completion Percentage Calculation

Provide a completion estimate based on actual project requirements and
evidence.

Do not calculate completion by counting source files, commits, lines of
code, or implemented functions.

Use weighted functional requirements.

Recommended model:

  Requirement state                  Completion contribution
  -------------------------------- -------------------------
  Fully implemented and verified                        100%
  Implemented but not verified                           70%
  Partially implemented                                  40%
  Planned or not implemented                              0%
  Broken                                                  0%

For each requirement:

`Weighted contribution = Requirement weight × Completion contribution`

Overall completion:

`Project completion = Sum of weighted contributions / Sum of all requirement weights`

Use appropriate weights for core functionality, supporting
functionality, production infrastructure, security, and quality
requirements.

Important:

-   Establish the requirement inventory before calculating the
    percentage.
-   Explain the weighting methodology.
-   Do not count the same requirement twice.
-   Distinguish functional completion from production readiness.
-   If the requirements are insufficiently defined, report that the
    percentage is not reliably measurable.

Present two separate assessments:

1.  Functional implementation completion.
2.  Production readiness completion.

These percentages must not be treated as interchangeable.

------------------------------------------------------------------------

## 6. Mandatory Final Report Format

Every completed audit must produce the following report.

# Project Health Audit Report

**Project:** \[Project name\]

**Audit date:** \[Date\]

**Audit scope:** \[Inspected areas\]

**Audit mode:** Read-only

### 1. Executive Summary

Provide a concise overview:

-   Current project condition.
-   Overall development progress.
-   Current production condition.
-   Biggest achievements.
-   Biggest remaining problems.
-   Most important next action.

### 2. Project Overview

  Category          Actual Finding
  ----------------- ----------------
  Project type      
  Main technology   
  Frontend          
  Backend           
  Database          
  Hosting           
  Deployment        
  Testing           
  Current version   

Use `Not applicable` or `Needs verification` when appropriate.

### 3. Current Completion Status

Present:

  Area                   Completion Status   Evidence
  -------------------- ------------ -------- ----------
  Core functionality                         
  Frontend                                   
  Backend                                    
  Database                                   
  Integrations                               
  Security                                   
  Testing                                    
  Deployment                                 
  Documentation                              

Explain the overall calculation.

### 4. Completed Features

List all verified completed features.

For each feature, explain what works and how it was verified.

### 5. Partially Completed Features

Explain what exists, what works, and what remains.

### 6. Broken Functionality

List confirmed bugs and failures.

Include reproduction steps or evidence where possible.

### 7. Remaining Development Work

Create a detailed task inventory.

  ID         Task   Priority   Dependency   Estimated effort
  ---------- ------ ---------- ------------ ------------------
  TASK-001                                  
  TASK-002                                  

### 8. Production Infrastructure

Document the actual production architecture and identify infrastructure
gaps.

### 9. Security and Reliability

List findings, severity, evidence, and recommended corrective actions.

### 10. Testing Report

Summarize the test environment, executed tests, results, and
verification gaps.

### 11. Technical Debt

Identify existing technical debt and explain its impact.

### 12. Project Risks

Identify potential risks and their consequences.

Separate confirmed risks from theoretical risks.

### 13. Recommended Roadmap

Organize the remaining work into stages:

**Stage 1 --- Critical fixes**

Resolve blockers and serious defects.

**Stage 2 --- Core completion**

Finish incomplete essential functionality.

**Stage 3 --- Reliability and quality**

Address testing, security, performance, and maintainability.

**Stage 4 --- Production readiness**

Verify deployment, infrastructure, monitoring, and recovery.

**Stage 5 --- Final validation**

Perform regression testing and final acceptance checks.

Adapt these stages to the actual project. Do not invent unnecessary
stages.

### 14. Final Assessment

Answer directly:

1.  Where does the project stand today?
2.  What is already working?
3.  What is incomplete?
4.  What is broken?
5.  What must be fixed immediately?
6.  What is preventing production readiness?
7.  What is the estimated completion percentage?
8.  What should be the next development milestone?

End with a short, actionable recommendation.

------------------------------------------------------------------------

## 7. Evidence and Confidence Standards

Assign a confidence level to significant findings.

-   HIGH: Directly verified through execution, testing, or reliable
    production evidence.
-   MEDIUM: Supported by source code and configuration inspection but
    not fully executed.
-   LOW: Based on incomplete documentation or indirect evidence.

Use evidence references whenever practical:

-   File paths.
-   Function or class names.
-   Configuration keys (never secret values).
-   Test names.
-   Command results.
-   Relevant documentation sections.

Do not fabricate line numbers or test results.

If production access is unavailable, clearly state that production
functionality could not be independently verified.

------------------------------------------------------------------------

## 8. Audit Behaviour

The skill should be comprehensive but efficient.

-   Inspect high-value project files first.
-   Avoid reading unrelated dependencies and generated build artifacts.
-   Avoid repeating the same inspection.
-   Follow the actual project technology stack.
-   Use available testing tools when safe.
-   Respect existing repository conventions.
-   Preserve all existing files and data.
-   Do not confuse future feature ideas with unfinished agreed
    requirements.

If the project is large, divide the investigation into logical
components and consolidate findings before calculating completion.

If the audit cannot cover the entire project, explicitly document the
uninspected areas.

------------------------------------------------------------------------

## 9. Interaction with the User

When invoked:

1.  Identify the current project and working directory.
2.  Determine the project's intended purpose from available context and
    documentation.
3.  Begin the read-only audit when sufficient information is available.
4.  Ask only for essential missing information that cannot reasonably be
    discovered.
5.  Never assume access to external production systems.
6.  Do not request secrets or credentials in chat.
7.  Present findings before proposing implementation changes.

If the user later asks to fix an issue, treat that as a separate
implementation request. Do not silently switch from audit mode to
modification mode.

------------------------------------------------------------------------

## 10. Definition of a Successful Audit

An audit is successful when the user can clearly understand:

-   What has been built.
-   What has been verified.
-   What is actually operational.
-   What is still incomplete.
-   What is broken.
-   What risks exist.
-   What work remains.
-   What should happen next.

**Final principle: A project is not complete because its code has been
written. It is complete when its required functionality is implemented,
verified, reliable, and ready for its intended environment.**
