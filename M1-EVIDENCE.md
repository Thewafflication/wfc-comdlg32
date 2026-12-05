# wfc-comdlg32: M1 evidence inventory

**Status:** In progress; source and documentation review, 2026-12-03.

## Scope and evidence

The target is COMDLG32.OCX 6.1.98; the documented type-library capture is
6.00.8169. Their relationship and provenance need confirmation. The table
lists one class and 69 members. The WFC evaluator and standalone COM factory
are separate paths: the latter creates table-driven IDispatch objects but does
not yet implement functional dialogs. The DLL test covers creation and
registration, not behavior parity with Microsoft controls. TC-0002 compares
all 69 member signatures and zero events against a fixture derived from the
recorded 6.00.8169 capture; it does not verify a 6.1.98 reference binary.

## Archived property evidence

WFC's `evidence/reference/control-probe-3/vb6-reference.txt` records
`FilterIndex` as 0 initially and after writing 0, with -1 rejected.
It records `MaxFileSize` as 260 initially and rejects 0 and -1.
`Orientation` starts at 1, accepts 1 or 2, and rejects other tested
values. Each rejected case reports VB error 380. TC-0001 uses the
captured dispatch IDs to check those defaults and write behavior in COM.

The same capture records zero defaults and rejects negative values for
`FromPage`, `ToPage`, `Min` and `Max`. `Copies` starts at one and rejects
zero and negative values. `PrinterDefault` starts True and accepts
Boolean writes. TC-0001 verifies these property rules without a dialog
or printer. Actual modal behavior remains separate.

## Requirement inventory

This list identifies existing records, not a claim of reference parity.
Test IDs are those named in each record; consult its verification section
for scope and the test index for actual execution paths.

| Requirement | Subject | Test IDs named in record |
| --- | --- | --- |
| [REQ-0001](requirements/req-0001-library-dll.md) | The library DLL exports, versions and registers | TC-0001 |
| [REQ-0002](requirements/req-0002-member-table.md) | The member table of the CommonDialog class | TC-0002 |
| [REQ-0003](requirements/req-0003-file-title-and-filter-index.md) | FileTitle and FilterIndex rules | TC-0003, TC-0004 |
| [REQ-0004](requirements/req-0004-cancel-and-font-errors.md) | Cancel and the error numbers of the dialogs | TC-0003, TC-0004 |
| [REQ-0005](requirements/req-0005-scripted-answers.md) | Scripted answers stand for the choice of the user | TC-0003, TC-0004 |
| [REQ-0006](requirements/req-0006-win32-system-dialogs.md) | The system dialogs on a Win32 host | TC-0005 |

## Remaining M1 work

Complete the member-level and behavior-level matrix, identify reference
fixtures and environment details, and resolve scope decisions in the
[completion plan](COMPLETION-PLAN.md). A test ID in this inventory identifies
an existing test; it does not imply that all associated behavior is verified.
