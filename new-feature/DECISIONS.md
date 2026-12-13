# Decision log

Format: ID · status · decision · reason · evidence.

## D-001 · accepted · Native icons remain Explorer-owned; no duplicate or fake icons
Reason: product principle (brief §Final Engineering Principle; PRODUCT_VISION). Evidence: brief.

## D-002 · accepted · Single writer for shell positions
`NativeIconPositionController` is the only code that writes positions. Reason: auditability, retries,
verification. Evidence: ARCHITECTURE §3, CONTRACTS.

## D-003 · accepted · Use `IFolderView::SelectAndPositionItems` as the primary mechanism
Reason: documented supported interface; Raymond Chen describes it as the supported route.
Evidence: TECHNICAL_RESEARCH §2.1 (Microsoft Learn + devblogs). Not yet proven in this repo (M01).

## D-004 · accepted · Direct ListView writes are rejected
Reason: unsupported; broke after 1809. Diagnostic reads are allowed. Evidence: TECH §2.3.

## D-005 · accepted · Reuse the existing wallpaper pipeline for the ambient layer
Reason: DComp renderer, attach, and verification are proven in the repo. Evidence:
`.claude/memory/decisions.md` (Desktop attach).

## D-006 · accepted · Do not promote the Virtual Desktop Preview fake icons into the feature
Reason: preview is a simulation; fake icons violate the product rule. Evidence: `modules.md`
(Virtual Desktop Preview), brief.

## D-007 · accepted · Pure engines separated from platform code
Reason: testability and no COM in logic. Evidence: ARCHITECTURE §4.

## D-008 · accepted · Auto-arrange and align-to-grid are never changed without consent
Reason: changing user shell settings is outside the feature's remit. Evidence: WINDOWS §4.

## D-009 · accepted · Default: never auto-apply a saved layout on startup (until G6)
Reason: avoids surprise rearrangement; mirrors the existing "no auto-reattach on cold start" decision
(`.claude/memory/decisions.md`, status-log-05).

## D-010 · proposed · Layout stored in a JSON file, not in `.mtv`
Reason: layout is a whole-document value; playlist schema is migrated separately (schema 9).
Open: confirm with user.

## D-011 · accepted · Bounded workspace is the v1 baseline (answered 2026-12-12)
Reason: documented API covers visible items only (L-01); M01 showed off-screen positions are not retained across an Explorer restart (T07, poc log). Accepted by the user as an implementation decision (Q-05), not a change to PRODUCT_VISION.
Consequences: the coordinate engine keeps workspace bounds configurable so larger workspaces can be added later without a model change; positions are clamped to the bounds (R-11). Independent and connected viewport modes stay as planned (D-012, D-013), limited to what Windows Shell integration supports.
Evidence: research/EXPERIMENT_LOG.md (M01 T05–T07); research/logs/poc-2026-12-12-T07-*.log.

## D-012 · proposed · Independent viewports apply to the ambient layer and Motiva overlays; native
icons share one layout
Reason: one shell desktop view (L-02). Needs user approval (Q-04). Alternative: drop the
independent mode from v1.

## D-013 · proposed · Hybrid is a switch between D-012 and connected behaviour, not a third layout
Reason: keeps one icon layout and one write path.

## D-014 · proposed · Identity = hash of normalized parsing name + type; rename via candidates
Reason: display names are not unique (DATA_MODEL §Identity). Open: O-ID-1, O-ID-2.

## D-015 · proposed · A shell item belongs to at most one smart group in v1
Reason: simpler conflict rules. Open: Q-07.

## D-016 · proposed · Feature is off by default until G6
Reason: reliability first (brief §6).

## D-017 · proposed · Unknown shell items are left where Windows put them unless "place new items" is on
Reason: never reposition content the user did not ask Motiva to manage.

## D-018 · accepted · Experiments that touch the real desktop need explicit user approval
Reason: brief §10 and reliability rules; a broken desktop is a user-visible failure.
