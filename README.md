# NutriaBoot TUI (TuiPkg)

Small, reusable text-mode UI toolkit for UEFI, built on
`EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL` and `EFI_SIMPLE_TEXT_INPUT(_EX)_PROTOCOL`.
Works on GOP consoles and on serial terminals. No dependency on HII or on any
Setup code; usable from any UEFI application or driver.

## Features

- Cell back buffer with differential flush (only changed cells are written)
- Widget tree with pluggable widget classes (`TUI_WIDGET_CLASS`), focus and
  bubbling event dispatch
- Layout: row, column, grid; fixed / measured / weighted fill sizes; frames
- Widgets: label, tab bar, scrolling list, text view, menu, and a settings
  field with kinds toggle, choice, numeric, text, password, ordered list,
  date, time, button, subtitle; disabled / hidden / error states
- Modal dialogs: message box, choice list, text / password input, number
  input with range check, reorder dialog
- Central theme (colors per role, ASCII frame fallback) and localizable
  dialog strings
- Keyboard only; wide (CJK) characters supported in layout

## Sample

`TuiPkg/Application/TuiSample` is an Aptio-like setup screen that exercises
every widget. Build standalone (with the edk2-setup checkout beside this
one, see its README):

```sh
../edk2-setup/scripts/build.sh TuiPkg/TuiPkg.dsc X64 DEBUG
# -> ../workspace/Build/TuiPkg/DEBUG_GCC/X64/TuiSample.efi
```

`tests/m2_tui_sample.py` drives it in QEMU through the emulated PS/2
keyboard and checks the resulting values (uses the harness from
`edk2-setup/scripts`).

## License

BSD-2-Clause-Patent.
