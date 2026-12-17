# wfc-comdlg32: compatibility completion plan

**Status:** Proposed; baseline 2026-12-03. **Version:** 0.6.10.

**Reference target:** COMDLG32.OCX 6.1.98.

## Baseline and scope

The type table contains 69 members. WFC implements dialog behavior and
ShowPrinter opens a Print dialog. The standalone COM factory provides table-
driven objects; per-member compatibility and real foreign-client behavior
remain unmeasured. The factory description has been reconciled with the
implementation and DLL test.

This plan defines proposed work, not a claim that compatibility has been
measured. Scope changes and variances require the relevant owner decision.
The library version and release schedule are not changed by this plan.

## Milestones and increments

Complete increments in order within a milestone; milestones may overlap when
their dependencies and files permit. Each increment produces a reviewable
change with requirements, tests and evidence updated together.

### M1: Surface and baseline

- [x] **M1.1** Confirm component and type-library versions and enumerate all
  members, types and dispatch IDs.
- [x] **M1.2** Reconcile class-factory statements with registration code and
  tests.
- [x] **M1.3** Publish behavior and hosting matrix with existing evidence and
  unknowns.

**Exit recorded 2026-12-05.** The [M1 evidence inventory](M1-EVIDENCE.md)
maps all 69 rows across scripted WFC, Win32 WFC and standalone COM. Both
reference files expose the same `ICommonDialog` signatures. The 6.1.98.16
target adds `CommonDialog2`, whose activation and behavior carry forward
to M4.

**Exit:** All increments have linked evidence or an explicitly approved
variance; the milestone status and remaining work are recorded.

### M2: Reference dialog probes

- [ ] **M2.1** Capture file, color and font defaults, flags, cancellation and
  errors on the reference component. The [hosted fixture][modal-reference]
  confirms cancellation and font size on both coclasses.
- [ ] **M2.2** Probe print and help behavior, handles and failure paths in a
  reproducible environment.
- [ ] **M2.3** Add comparative tests and classify all observed differences.

**Exit:** All increments have linked evidence or an explicitly approved
variance; the milestone status and remaining work are recorded.

### M3: Behavior completion

- [ ] **M3.1** Fix evaluator differences, including print behavior, in
  traceable increments.
- [ ] **M3.2** Separate reusable dialog behavior from evaluator-specific
  interfaces.
- [ ] **M3.3** Implement functional COM methods for the approved hosting scope
  with regression fixtures. TC-0001 verifies standalone ShowOpen,
  ShowSave and ShowColor confirmation and cancellation through all
  three class IDs. It also checks the Explorer multiselect BSTR, returned
  flags, and behavior when the selection exceeds MaxFileSize.

**Exit:** All increments have linked evidence or an explicitly approved
variance; the milestone status and remaining work are recorded.

### M4: Client interoperability

- [ ] **M4.1** Verify Microsoft and WFC identifiers, activation and registry
  restoration.
  - [x] Verify direct standalone DLL class-factory creation for the
    `CommonDialog2` CLSID with the existing `CommonDialog` dispatch surface
    (`TC-0001`).
  - [x] Inspect the Microsoft MSI and OCX registration records and verify
    WFC's existing server restoration with TC-0001.
    [Registration evidence](M1-EVIDENCE.md#619816-registration-evidence)
  - [ ] Confirm the inferred Microsoft `CommonDialog2` registration
    mapping and unregistration effects with a registry trace.
- [ ] **M4.2** Test a Microsoft-typelib client and foreign hosting within the
  approved scope.
- [ ] **M4.3** Run end-to-end WFC dialog programs and document unsupported
  cases.

**Exit:** All increments have linked evidence or an explicitly approved
variance; the milestone status and remaining work are recorded.

### M5: Release readiness

- [ ] **M5.1** Close or disposition every in-scope behavior row.
- [ ] **M5.2** Verify platform and package results and link requirements to
  tests.
- [ ] **M5.3** Update compatibility and release evidence before claiming
  parity.

**Exit:** All increments have linked evidence or an explicitly approved
variance; the milestone status and remaining work are recorded.

## Verification and completion gate

- Every in-scope requirement has a status and linked test or reference
  evidence; unknowns and unsupported behavior are not counted as passing.
- Record reference component, environment, expected and actual behavior,
  and a disposition for each difference. Update compatibility documentation
  in the same increment as behavior or evidence changes.
- Run the library commit gate and x64 verification locally; use CI for x86
  and ARM64. Validate standalone and WFC integration when each is claimed.
- Record approved exclusions, platform results, package verification and
  release readiness before declaring the agreed scope complete.

[modal-reference]: evidence/reference/6.1.98.16-modal-cancellation.txt

## Dependencies and decisions

Reference systems, test fixtures, provider availability and any foreign
client or host support must be identified before their corresponding
increments can close. Existing approved WFC deferrals remain in force.
Library changes that require WFC integration are coordinated separately;
this plan does not authorize changes to the parent WFC repository.
