# wfc-comdlg32: M1 evidence inventory

**Status:** Hosting inventory complete. Target-version comparison open.

## Scope and evidence

`TARGET` identifies COMDLG32.OCX 6.1.98. The installed
`C:\Windows\SysWOW64\COMDLG32.OCX` reports file and product version
6.00.8169. Its SHA-256 matches WFC's archived capture,
`F9ECCA1F6718F7AB711E3F675DCE438930079CA8649F101FB41A93D85977149D`.
The capture identifies MSComDlg 1.2, library ID
`{F9043C88-F6F2-101A-A3C9-08002B2F49FB}`, and coclass ID
`{F9043C85-F6F2-101A-A3C9-08002B2F49FB}`. The Microsoft registration
ProgID is `MSComDlg.CommonDialog.1`.

TC-0002 compares all 69 member signatures and zero events against
[`comdlg32_reference.hpp`](tests/comdlg32_reference.hpp), derived from
WFC's `evidence/reference/comdlg32-1.2-type-library.json`. The comparable
6.1.98 binary and its type library remain open under M1.1.

## Hosting and behavior inventory

An accessor counts as one member row. The three hosts use the same
captured member inventory. The test references identify covered behavior.

| Members | Rows | Scripted WFC | WFC with a Win32 window | Standalone COM | Open comparison |
| --- | ---: | --- | --- | --- | --- |
| `FileName`, `FileTitle`, `DialogTitle`, `Filter`, `DefaultExt`, `InitDir`, `FilterIndex`, `MaxFileSize`, `ShowOpen`, `ShowSave` | 18 | TC-0003 helpers and TC-0004 scripted file results | TC-0005 manual Open and cancel scenario | TC-0001 validates `FilterIndex` and `MaxFileSize`. Other properties use generic storage. Methods acknowledge calls. | Microsoft modal file choices and cancel paths, including Save |
| `Color`, `ShowColor` | 3 | TC-0004 scripted selection and cancellation | TC-0005 manual color scenario | Generic property storage and method acknowledgment | Microsoft color dialog behavior |
| `FontName`, `FontSize`, `FontBold`, `FontItalic`, `FontStrikeThru`, `FontUnderLine`, `ShowFont` | 13 | TC-0003 font flags and answer parsing, TC-0004 scripted results | TC-0005 manual font scenario | Generic property storage and method acknowledgment | Microsoft font selection, font-kind errors and property results |
| `Copies`, `FromPage`, `ToPage`, `Min`, `Max`, `Orientation`, `PrinterDefault`, `hDC`, `ShowPrinter` | 17 | Scripted printer answer in REQ-0005 | WFC `TC-REQ0321-print-to-pdf` exercises printing | TC-0001 validates seven print settings. `hDC` uses generic storage and the method acknowledges calls. | Microsoft printer selection, handle lifetime and cancel paths |
| `HelpFile`, `HelpCommand`, `HelpKey`, `HelpContext`, `ShowHelp` | 9 | Evaluator acknowledges `ShowHelp` | Help launch is open in REQ-0006 | Generic property storage and method acknowledgment | Microsoft help behavior and error paths |
| `Flags`, `CancelError`, `Action`, `_Action`, `AboutBox` | 9 | TC-0003 cancel and flag rules. TC-0004 exercises cancel through WFC dialog classes. | REQ-0006 covers Action and cancellation. AboutBox is listed in the table. | Generic property storage and method acknowledgment | Microsoft Action aliases, errors and AboutBox behavior |

The captured control declares zero events. Standalone COM activation and
registration round trips are verified by TC-0001. Persisted ActiveX state,
foreign-container hosting and functional COM dialog calls remain open.
TC-0004 exercises WFC's dialog classes without ActiveX persistence.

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

Obtain and compare the 6.1.98 target binary and type library. Modal
reference fixtures and foreign-client verification are tracked in the
[completion plan](COMPLETION-PLAN.md).
