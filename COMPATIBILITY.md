# wfc-comdlg32: compatibility with comdlg32.ocx

Target: **COMDLG32.OCX 6.1.98 (Visual Basic 6.0 SP6)**. Library version: **0.6.9** and the changes since.

Generated from the type library of the installed `COMDLG32.OCX` (6.00.8169),
retained in WFC as `evidence/reference/comdlg32-1.2-type-library.json`.
The 6.1.98.16 reference has the same `ICommonDialog` signatures and adds
the `CommonDialog2` coclass.

## Surface

| Class | Members | Events | Table | Behaviour |
| --- | ---: | ---: | --- | --- |
| CommonDialog | 69 | 0 | listed | in the WFC evaluator |

1 class(es), 69 members and 0 events are in
the table. *Table* means the member exists with the Microsoft name, kind, type
and dispatch id. *Behaviour* is implemented by the WFC evaluator and covered by
its corpus and GUI tests (`TC-MP0006-*`, `TC-MP0002-corpus-*`); per-member behaviour
status is tracked in WFC until the behaviour moves into this library (see the
[roadmap](ROADMAP.md), 0.7).

## Registration

| Item | WFC | Microsoft |
| --- | --- | --- |
| ProgID and class id | `WFC.MSComDlg.CommonDialog`, `{CF6A2C7A-4FCB-5C54-9568-046A730724E8}` | `MSComDlg.CommonDialog.1`, `{F9043C85-F6F2-101A-A3C9-08002B2F49FB}` |
| Selected by | the default | `WFC_REGISTER_MICROSOFT_IDS=1` (the previous server is saved and restored on unregister) |
| COM creation | `DllGetClassObject` gives a class factory; the object is an `IDispatch` control with the property rules below and the Open, Save and Color dialogs | n/a |

The standalone DLL accepts the `CommonDialog2` CLSID
`{8F0F480A-4366-4737-8265-2AD6FDAC8C31}` through `DllGetClassObject`.
TC-0001 creates an `IDispatch` directly from each of the three supported
CLSIDs and checks the same dispatch and property behavior for each.
Static inspection of the Microsoft installer and OCX predicts a shared
ProgID mapping that ultimately resolves to the original CLSID.
Runtime confirmation remains open under M4.1.
[Registration evidence](M1-EVIDENCE.md#619816-registration-evidence)

TC-0001 verifies that opt-in WFC registration can replace an existing
Microsoft server twice and restore the previous server path and
`ThreadingModel` on unregister. It checks the existing ProgID mapping and
the alternate CLSID server before and after restoration in isolated HKCU.

The standalone COM object uses the property defaults and accepted or
rejected writes recorded in WFC's `control-probe-3/vb6-reference.txt`.
TC-0001 checks `FilterIndex`, `MaxFileSize`, `Orientation`, `FromPage`,
`ToPage`, `Min`, `Max`, `Copies` and `PrinterDefault` by dispatch ID.
The file dialog's normalization occurs when WFC opens the dialog.
The [hosting matrix](M1-EVIDENCE.md#hosting-and-behavior-inventory) links
the captured member inventory to each implementation and its tests.

The [hosted modal fixture][modal-reference] opens and cancels file, color,
and font dialogs through each Microsoft coclass. Both return error 32755
only with CancelError enabled. Standalone TC-0001 verifies the FontSize
default, native ShowColor confirmation and cancellation, and the
unsigned OLE Color type with the same class IDs. COM clients can pass
signed VB system color constants.

[modal-reference]: evidence/reference/6.1.98.16-modal-cancellation.txt

`FontName` takes the name of an installed font in any letter case, or an empty
name. Any other name, also one that Windows substitutes (`Helv`), leaves the
property as it was, without an error (`control-probe-6` in WFC). The evaluator
and the COM object share the rule (`src/fonts.cpp`); TC-0001 checks it.
Without Windows every name is taken.

## Known gaps

- Font, Help, and Print operations remain open in standalone COM.
- Old-style multiselect and malformed filters need separate reference
  fixtures.

## How it is checked

- `TC-0002` compares all 69 member names, kinds, types, dispatch IDs and
  parameter lists, plus the absence of events, against the captured
  6.00.8169 type-library fixture. The target comparison covers the shared
  interface separately. [Reference evidence](M1-EVIDENCE.md#6198-target-comparison)

- A C program (`tests/comdlg32_dll_test.c`) loads the DLL, checks its COM entry
  points and version resource, and registers and unregisters it.
- A table test (`tests/comdlg32_tables_test.cpp`) checks the classes and the
  member kinds.
- WFC compares the table with the type-library evidence
  (`TC-MP0006-comctl-tables-current` for the generated tables) and runs its
  corpus programs against the controls.

## Standalone file dialogs

TC-0001 exercises ShowOpen and ShowSave through all three factory IDs.
It accepts a local path, appends DefaultExt on Save As, and verifies that
cancellation preserves the existing selection. FileTitle is read-only
and updates when the user confirms the dialog. The
[hosted file dialog capture](evidence/reference/6.1.98.16-file-dialogs.txt)
records the equivalent cases on the Microsoft coclasses. The replacement
uses the Unicode Windows dialog APIs. In Explorer mode, selecting one
file with multiselect enabled still returns its full path and base name.
Multiple selections return the directory and the names in selection
order, with embedded NUL separators, no trailing NUL in the BSTR, and an
empty FileTitle. If the selection exceeds MaxFileSize, error 20476 leaves
the prior FileName and FileTitle in place. TC-0001 reads the exact BSTR
length and buffer content. [Reference capture][multiselect-reference]

[multiselect-reference]: evidence/reference/6.1.98.16-file-multiselect.txt
