# REQ-0001 — The library DLL exports, versions and registers

**Content type:** Project requirement

**Status:** Implemented

**Source:** Distribution of the WFC libraries (WFC planning MP-0010); the
shared DLL contract of the WFC control libraries. Replaces part of the former
REQ-0304 (see `docs/id-map.md`).

## Scope

`comdlg32.ocx`, built with `WFC_COMDLG32_SHARED=ON`, on Windows. The static
library has no registration.

## Requirement

1. `comdlg32.ocx` shall export `DllGetClassObject`, `DllCanUnloadNow`,
   `DllRegisterServer` and `DllUnregisterServer`.
2. The version resource of the DLL shall carry the version of `VERSION` and
   the target of `TARGET`.
3. `DllRegisterServer` shall register the class `WFC.MSComDlg.CommonDialog`
   (class id `{CF6A2C7A-4FCB-5C54-9568-046A730724E8}`) in the registry of the
   current user when `WFC_REGISTER_SCOPE=user`; with
   `WFC_REGISTER_MICROSOFT_IDS=1` it shall also register the Microsoft ProgID
   `MSComDlg.CommonDialog.1` and class id
   `{F9043C85-F6F2-101A-A3C9-08002B2F49FB}`, and `DllUnregisterServer` shall
   remove everything it wrote and restore what was there before.
4. The class factory of `WFC.MSComDlg.CommonDialog` shall create an `IDispatch`
   control that keeps a value assigned to the property `CancelError`, accepts
   the method `ShowColor`, refuses aggregation (`CLASS_E_NOAGGREGATION`), does
   not know an invented member name, and lets `DllCanUnloadNow` return `S_OK`
   after its release.

5. The standalone `FilterIndex` and `MaxFileSize` properties shall return
   16-bit integers, default to 0 and 260, and reject negative and nonpositive
   values respectively with error 380. `Orientation` shall return the enum
   as a 32-bit integer, default to 1, and accept only 1 or 2. A rejected
   write shall leave the prior value intact.
6. Standalone `FromPage`, `ToPage`, `Min` and `Max` shall return 16-bit
   integers, start at zero and reject negative writes with error 380.
   `Copies` shall start at one and reject values below one with error 380.
   `PrinterDefault` shall return a Boolean that starts True.
7. `DllGetClassObject` shall accept the `CommonDialog2` CLSID
   `{8F0F480A-4366-4737-8265-2AD6FDAC8C31}` and provide the same `IDispatch`
   surface and property behavior as the `CommonDialog` factory. This
   contract applies to direct DLL calls. Registration is specified in
   item 3.

## Rationale

A program that loads the library at run time, or registers it with
`regsvr32`, depends on these entry points and on a clean registration.

## Verification

**Method:** Test

**References:** `TC-0001`

## Relationships

- **Derived from:** WFC library distribution (MP-0010).
- **Depends on:** None.
- **Conflicts with:** None.

## Tailoring

None.

## Implementation Record

The scalar property defaults and validation use the archived
`control-probe-3/vb6-reference.txt` results from WFC. TC-0001 checks them
through the standalone object's captured dispatch IDs.


`src/wfccomdlg32.def`, `include/wfc/ocx/registration.hpp` and
`include/wfc/ocx/class_factory.hpp`.

The class id {F9043C85-F6F2-101A-A3C9-08002B2F49FB} and the ProgID
MSComDlg.CommonDialog.1 match the type library read from the installed
`COMDLG32.OCX` 6.00.8169 (`evidence/reference/comdlg32-1.2-type-library.json`
in WFC). Verified by `TC-0001`.

The `CommonDialog2` CLSID and shared dispatch surface come from the
COMDLG32.OCX 6.1.98.16 type library.
[Reference evidence](../M1-EVIDENCE.md#6198-target-comparison)

TC-0001 checks restoration of a prior server path and named
`ThreadingModel` value after repeated registration in isolated HKCU.

Status set by the MP-0010 requirement triage of WFC
(`planning/MP-0010-requirement-triage.md` in `Thewafflication/wfc`,
2026-12-02).
