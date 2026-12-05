# NutriaBoot TUI

<img src="docs/images/logo.svg" width="96" alt="NutriaBoot logo">

TuiPkg is a text-mode user interface library for UEFI applications and
drivers. It draws through `EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL` and reads keys
through `EFI_SIMPLE_TEXT_INPUT_PROTOCOL` (or the `Ex` variant), so it works
on graphics consoles and on serial terminals. It does not depend on HII or on
the NutriaBoot setup code. [NutriaBoot Setup](https://github.com/NutriaBoot/setup)
uses it for its PC build.

## Screenshots

The TuiPkg sample application.

![Sample application](docs/images/sample.png)

A choice dialog.

![Choice dialog](docs/images/dialog.png)

## Overview

The screen is a tree of widgets with focus handling and event dispatch.
Widget classes are pluggable (`TUI_WIDGET_CLASS`). Layout is by row, column
or grid with fixed, measured or weighted sizes.

Widgets: label, tab bar, scrolling list, text view, menu, and setting fields
(toggle, choice, number, text, password, ordered list, date, time, button,
subtitle). Dialogs: message, choice, text and password input, number input
with range check, reordering. Colors and dialog strings are set in one place
(`TUI_SCREEN`), so applications can theme and translate them. Wide (CJK)
characters are laid out as two cells.

Output goes to a cell buffer; only changed cells are written to the console.

The public interface is `TuiPkg/Include/Library/TuiLib.h`.

## Building

TuiPkg builds with the scripts of NutriaBoot Setup. With the `edk2-setup`
checkout next to this one (see its README):

    ../edk2-setup/scripts/build.sh TuiPkg/TuiPkg.dsc X64 DEBUG

This builds the sample application `TuiPkg/Application/TuiSample`, a setup
screen that uses every widget, to
`../workspace/Build/TuiPkg/DEBUG_GCC/X64/TuiSample.efi`.

## Testing

`tests/m2_tui_sample.py` runs the sample in QEMU from the UEFI Shell and
operates it with the emulated PS/2 keyboard. It uses the QEMU harness in
`edk2-setup/scripts`:

    python3 tests/m2_tui_sample.py <ovmf firmware directory> <TuiSample.efi>

## License

BSD-2-Clause-Patent. See [License.txt](License.txt).
