/** @file
  TuiLib internal declarations.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef TUI_INTERNAL_H_
#define TUI_INTERNAL_H_

#include <Library/TuiLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/PrintLib.h>
#include <Library/DebugLib.h>

#define TUI_MIN(a, b)  (((a) < (b)) ? (a) : (b))
#define TUI_MAX(a, b)  (((a) > (b)) ? (a) : (b))

// Box drawing (Unicode, also understood by TerminalDxe)
#define TUI_H   ((CHAR16)0x2500)
#define TUI_V   ((CHAR16)0x2502)
#define TUI_TL  ((CHAR16)0x250C)
#define TUI_TR  ((CHAR16)0x2510)
#define TUI_BL  ((CHAR16)0x2514)
#define TUI_BR  ((CHAR16)0x2518)
#define TUI_ARROW_RIGHT  ((CHAR16)0x25BA)
#define TUI_ARROW_UP     ((CHAR16)0x25B2)
#define TUI_ARROW_DOWN   ((CHAR16)0x25BC)

extern CONST TUI_WIDGET_CLASS  gTuiContainerClass;
extern CONST TUI_WIDGET_CLASS  gTuiLabelClass;
extern CONST TUI_WIDGET_CLASS  gTuiTabBarClass;
extern CONST TUI_WIDGET_CLASS  gTuiListClass;
extern CONST TUI_WIDGET_CLASS  gTuiTextViewClass;
extern CONST TUI_WIDGET_CLASS  gTuiMenuClass;
extern CONST TUI_WIDGET_CLASS  gTuiFieldClass;

typedef struct {
  TUI_WIDGET    Base;
  TUI_ROLE      Role;
} TUI_LABEL;

/** Content rectangle (inside the frame when TUI_WF_FRAME). */
TUI_RECT TuiInner (IN TUI_WIDGET *W);
BOOLEAN  TuiIsCtrlKey (IN CONST EFI_KEY_DATA *K, IN CHAR16 Letter);
CHAR16  *TuiStrDup (IN CONST CHAR16 *S);
CHAR16 **TuiStrArrayDup (IN UINTN Count, IN CONST CHAR16 **Src);
VOID     TuiStrArrayFree (IN UINTN Count, IN CHAR16 **Arr);
INT32    TuiCharWidth (IN CHAR16 Ch);
/** Paint the tree behind the dialog then a dialog frame; returns the inner rect. */
TUI_RECT TuiDialogFrame (IN TUI_SCREEN *S, IN INT32 W, IN INT32 H, IN CONST CHAR16 *Title);
VOID     TuiFlush (IN TUI_SCREEN *S);
VOID     TuiPaintBase (IN TUI_SCREEN *S);
VOID     TuiDrawEdit (IN TUI_SCREEN *S, IN INT32 X, IN INT32 Y, IN INT32 W, IN CONST CHAR16 *Buf, IN UINTN Cursor, IN BOOLEAN Masked);
BOOLEAN  TuiEditKey (IN CONST EFI_KEY_DATA *K, IN OUT CHAR16 *Buf, IN UINTN BufMax, IN OUT UINTN *Cursor, IN CONST CHAR16 *Allowed OPTIONAL);

#endif
