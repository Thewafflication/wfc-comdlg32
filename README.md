# wfc-comdlg32


## Current compatibility status

Version 0.6.10. Standalone COM applies the captured VB6 defaults and
validation for `FilterIndex`, `MaxFileSize`, and the print settings
`Orientation`, `FromPage`, `ToPage`, `Min`, `Max`, `Copies`, and
`PrinterDefault`.
`FontName` keeps only the name of an installed font.
Both Common Dialog coclasses default FontSize to a Single of 8 and retain
fractional values as the hosted reference does.
Standalone `ShowOpen`, `ShowSave`, and `ShowColor` open native Windows
dialogs. Both coclasses honor `CancelError` and report the selected
file name, title and filter, or the selected color through Automation.
Explorer-style Open returns the directory and selected names as a
NUL-separated list with an empty FileTitle. It raises error 20476 when
the selection does not fit.
The 69 `ICommonDialog` member rows match COMDLG32.OCX 6.00.8169 and
6.1.98.16. The standalone DLL also accepts the newer reference's
`CommonDialog2` CLSID through `DllGetClassObject` and uses the same dispatch
and property behavior as `CommonDialog`. The WFC evaluator opens native
dialogs, including Print.

See the [completion plan](COMPLETION-PLAN.md) for milestones, increments,
evidence and exit criteria; the [M1 evidence inventory](M1-EVIDENCE.md)
records current requirements, tests and open baseline questions. The plan is
proposed; unchecked work and reference behavior are not yet verified.

Common Dialog for WFC: the native replacement for `comdlg32.ocx` (library MSComDlg).

- `src/comdlg32_tables.cpp` the member table of the control.
- `include/wfc/comdlg32/comdlg32.hpp` the accessor `wfc::ui::comdlg32_classes()`.
- `include/wfc/comdlg32/comdlg32.inc` the behaviour of the control: the
  properties, methods and events, compiled into the WFC evaluator, which
  includes it (`src/interpreter/forms.cpp`). It uses the evaluator's internal
  types, so it builds only inside WFC.
- `include/wfc/ocx/control_class.hpp` the table types, identical in every WFC
  control library (a WFC test checks the copies).
- `VERSION` the library version, stamped into `comdlg32.ocx`.

Target: `wfc_comdlg32` (static library, or `comdlg32.ocx` with `WFC_COMDLG32_SHARED=ON`;
the parent default is `WFC_OCX_SHARED`).

## Screenshots

![The Common Dialog example (`examples/dialogs`).](docs/images/common-dialog.png)

The Common Dialog example (`examples/dialogs`), in the look of the WFC games
(dark navy, raised panel, teal accent; `modTheme.bas` is a trimmed copy of the
games' theme module). Run it with [WFC](https://github.com/Thewafflication/wfc):

```
wfc run examples/dialogs/dialogs.vbp --gui
```

The image is made with `wfc run ... --gui --screenshots <dir>`.

### Linux (Wine)

![The Open, Color and Font dialogs of Windows, running under Wine on Linux](docs/images/linux-dialogs.png)

The dialogs the Common Dialog control opens (`ShowOpen`, `ShowColor`,
`ShowFont`), shown by `examples/wine/dialogs_demo.c` built with Wine's
`winegcc` and photographed in a virtual display by the CI job
(`scripts/linux_screenshot.sh`).

### Linux (Winelib)

![wfc-comdlg32 built and tested on Linux x64 with Winelib](docs/images/linux-winelib-x64.png)

The CI session on Linux x64: the library is built with Wine's `wineg++` and its
test runs. The same session for [x86](docs/images/linux-winelib-x86.png) and
[arm64](docs/images/linux-winelib-arm64.png) (arm64 builds only; Wine hangs
there). These images are rendered from the real CI output by
`scripts/render_terminal.py`.

### WebAssembly

![The wfc-comdlg32 member table in a web page, compiled with Emscripten](docs/images/webassembly.png)

The member table compiled to WebAssembly and listed by a page
(`web/index.html`), captured in Chromium by `scripts/capture_web.py` in CI.

## Roadmap, compatibility and platforms

- [ROADMAP.md](ROADMAP.md): milestones from 0.6.x to Microsoft parity,
  including the platform and toolchain tracks.
- [COMPATIBILITY.md](COMPATIBILITY.md): how far the library matches the
  Microsoft component.
- [docs/WSP-ADOPTION.md](docs/WSP-ADOPTION.md): the WSP baseline the library
  follows (`wsp/` submodule).

| Platform | Status |
| --- | --- |
| Windows x86, x64, ARM64 (MSVC) | built and tested in CI, static and as a DLL |
| Linux x86, x64, ARM through Winelib | x64 and x86 build and test in CI; arm64 builds only (Wine hangs there); `cmake/winelib.cmake` |
| WebAssembly (Emscripten) | experimental CI job (member table) |
| WFC's own C++ compiler and library | planned; neither exists yet |

## Building on its own

```
git clone --recurse-submodules https://github.com/Thewafflication/wfc-comdlg32
cmake -S wfc-comdlg32 -B out/build
cmake --build out/build --config Debug
ctest --test-dir out/build -C Debug
```

Under Winelib: `-DCMAKE_TOOLCHAIN_FILE=cmake/winelib.cmake
-DWFC_WARNINGS_AS_ERRORS=OFF`. For WebAssembly use `emcmake cmake`.

## Version and target

The version is in `VERSION` and the Microsoft component it stands in for in
`TARGET`: **comdlg32** targets COMDLG32.OCX 6.1.98 (Visual Basic 6.0 SP6). The version stays
`0.<target major>.<target minor>` until the library matches the Microsoft one
functionally; then it takes the Microsoft version. Both are stamped into the
DLL's version resource (`FileVersion`, `Comments`).

## Registration with Windows

`regsvr32 comdlg32.ocx` (`/u` to remove) writes `Software\WFC\Libraries\comdlg32`
(version, target, path) and, for every control, a class under WFC's own ProgID and class id (`WFC.<Library>.<Class>`) with the DLL as in-process server. `WFC_REGISTER_SCOPE=user|machine` picks the registry
(default: the machine, the user when that is not writable). With `WFC_REGISTER_MICROSOFT_IDS=1` the controls are also served under the Microsoft ProgIDs and class ids; what was registered there before is saved and restored by `regsvr32 /u`. `DllGetClassObject` returns a class factory whose objects are late-bound (IDispatch)
controls built from the member table. They need no WFC evaluator: the properties follow the rules
measured with Visual Basic 6, and `ShowOpen`, `ShowSave` and `ShowColor` open the Windows dialogs.
`ShowFont`, `ShowPrinter` and `ShowHelp` work in programs run or compiled by WFC only.

Each library is also a WPM package of its own (`wfc-comdlg32`), whose install script
copies the DLL to `lib\wfccomdlg32\<version>\<arch>` of the WFC installation and
registers it, so dynamically linked programs get an update by installing that
package alone.

Part of [WFC](https://github.com/Thewafflication/wfc), where it is mounted at
`lib/wfc-comdlg32`. Licence: GPL-3.0-or-later (see the WFC `LICENSE`).
