/** @file
  TuiLib - small, reusable text-mode UI toolkit for UEFI.

  Draws through EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL into a cell back buffer and
  flushes only changed cells. Reads input from EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL
  (falls back to EFI_SIMPLE_TEXT_INPUT_PROTOCOL). Works on GOP consoles and on
  serial terminals.

  The toolkit has no dependency on HII or on any Setup code.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef TUI_LIB_H_
#define TUI_LIB_H_

#include <Uefi.h>
#include <Protocol/SimpleTextIn.h>
#include <Protocol/SimpleTextInEx.h>
#include <Protocol/SimpleTextOut.h>

//
// ---------------------------------------------------------------------------
// Geometry, theme
// ---------------------------------------------------------------------------
//
typedef struct {
  INT32    X;
  INT32    Y;
  INT32    W;
  INT32    H;
} TUI_RECT;

typedef enum {
  TuiRoleNormal = 0,     ///< ordinary text
  TuiRoleDim,            ///< disabled / grayed-out item
  TuiRoleFocus,          ///< focused item
  TuiRoleValue,          ///< value column
  TuiRoleValueFocus,     ///< value column of focused item
  TuiRoleTitle,          ///< title bar
  TuiRoleTab,            ///< inactive tab
  TuiRoleTabActive,      ///< active tab
  TuiRolePanel,          ///< side / help panel
  TuiRoleStatus,         ///< key hint bar
  TuiRoleDialog,         ///< dialog body
  TuiRoleDialogFocus,    ///< focused element in dialog
  TuiRoleEdit,           ///< text edit field
  TuiRoleError,          ///< validation error
  TuiRoleSubtitle,       ///< section heading
  TuiRoleBorder,         ///< frame lines
  TuiRoleMax
} TUI_ROLE;

typedef struct {
  UINT8    Attr[TuiRoleMax];    ///< EFI_TEXT_ATTR values
  BOOLEAN  AsciiFrames;         ///< use +-| instead of box drawing characters
} TUI_THEME;

///
/// Strings used by built-in dialogs. The application provides localized
/// values; English defaults are used when a field is NULL.
///
typedef struct {
  CONST CHAR16    *Ok;
  CONST CHAR16    *Cancel;
  CONST CHAR16    *Yes;
  CONST CHAR16    *No;
  CONST CHAR16    *RangeFmt;      ///< e.g. L"Range: %ld - %ld"
  CONST CHAR16    *TooShort;
  CONST CHAR16    *TooLong;
  CONST CHAR16    *OutOfRange;
  CONST CHAR16    *Confirm;       ///< password confirmation prompt
  CONST CHAR16    *Mismatch;
} TUI_STRINGS;

//
// ---------------------------------------------------------------------------
// Screen
// ---------------------------------------------------------------------------
//
typedef struct {
  CHAR16    Ch;
  UINT8     Attr;
} TUI_CELL;

typedef struct _TUI_WIDGET TUI_WIDGET;

typedef struct {
  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL      *Out;
  EFI_SIMPLE_TEXT_INPUT_PROTOCOL       *In;
  EFI_SIMPLE_TEXT_INPUT_EX_PROTOCOL    *InEx;
  INT32                                Cols;
  INT32                                Rows;
  TUI_CELL                             *Back;     ///< what we want on screen
  TUI_CELL                             *Front;    ///< what is on screen
  BOOLEAN                              FullRedraw;
  TUI_RECT                             Clip;
  TUI_THEME                            Theme;
  TUI_STRINGS                          Str;
  TUI_WIDGET                           *Root;     ///< top-level widget
  TUI_WIDGET                           *Modal;    ///< top-most modal (dialog) or NULL
  TUI_WIDGET                           *Focus;
  BOOLEAN                              Quit;
  UINTN                                ExitCode;
  // saved console state
  INT32                                SavedAttr;
  BOOLEAN                              SavedCursor;
  INT32                                SavedMode;
} TUI_SCREEN;

//
// ---------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------
//
typedef enum {
  TuiEvtKey = 0,     ///< raw key (Key valid)
  TuiEvtActivate,    ///< Enter/click on a widget (button pressed, item chosen)
  TuiEvtChange,      ///< widget value changed by the user
  TuiEvtFocus,       ///< widget got focus
  TuiEvtBlur,        ///< widget lost focus
  TuiEvtCancel,      ///< Esc not consumed below
  TuiEvtSelect,      ///< selection inside a list/tab bar changed (Index valid)
  TuiEvtTimer        ///< periodic tick, see TuiRun
} TUI_EVENT_TYPE;

typedef struct {
  TUI_EVENT_TYPE    Type;
  EFI_KEY_DATA      Key;
  TUI_WIDGET        *Source;
  INTN              Index;
} TUI_EVENT;

///
/// Application callback. Return TRUE when the event was handled.
///
typedef BOOLEAN (EFIAPI *TUI_HANDLER)(
  IN TUI_WIDGET  *Widget,
  IN TUI_EVENT   *Event,
  IN VOID        *Context
  );

//
// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------
//
#define TUI_WF_FOCUSABLE  0x0001
#define TUI_WF_DISABLED   0x0002     ///< shown dimmed, cannot change
#define TUI_WF_HIDDEN     0x0004
#define TUI_WF_ERROR      0x0008     ///< shown with error colors
#define TUI_WF_FRAME      0x0010     ///< draw a frame around the widget
#define TUI_WF_MODAL      0x0020

#define TUI_SIZE_FILL  (-1)          ///< take remaining space (weighted by Weight)

typedef struct {
  CONST CHAR8    *Name;
  UINTN          Size;     ///< sizeof the concrete widget structure
  VOID           (*Measure)(TUI_WIDGET *W, INT32 *PrefW, INT32 *PrefH);
  VOID           (*Layout)(TUI_WIDGET *W);
  VOID           (*Paint)(TUI_WIDGET *W, TUI_SCREEN *S);
  BOOLEAN        (*Event)(TUI_WIDGET *W, TUI_SCREEN *S, TUI_EVENT *E);
  VOID           (*Destroy)(TUI_WIDGET *W);
} TUI_WIDGET_CLASS;

struct _TUI_WIDGET {
  CONST TUI_WIDGET_CLASS    *Class;
  TUI_WIDGET                *Parent;
  TUI_WIDGET                *Child;      ///< first child
  TUI_WIDGET                *Next;       ///< next sibling
  TUI_RECT                  Rect;        ///< absolute, set by layout
  UINT32                    Flags;
  INT32                     PrefW;       ///< 0 = measure, TUI_SIZE_FILL, or cells
  INT32                     PrefH;
  INT32                     Weight;      ///< for TUI_SIZE_FILL, default 1
  TUI_HANDLER               Handler;
  VOID                      *Context;
  UINTN                     Tag;         ///< free for the application
  VOID                      *UserData;   ///< free for the application
  CHAR16                    *Text;       ///< label / prompt (owned)
  CHAR16                    *Help;       ///< help text (owned), may be NULL
  CHAR16                    *Title;      ///< frame title (owned), may be NULL
};

typedef enum { TuiDirColumn = 0, TuiDirRow = 1 } TUI_DIRECTION;

//
// Concrete widgets (opaque fields are exposed so custom widgets can embed them)
//
typedef struct {
  TUI_WIDGET       Base;
  TUI_DIRECTION    Dir;
  INT32            Gap;
  INT32            GridCols;   ///< >0 makes a grid with that many columns
} TUI_CONTAINER;

typedef struct {
  TUI_WIDGET    Base;
  UINTN         Count;
  UINTN         Active;
  CHAR16        **Labels;
  INT32         Scroll;
} TUI_TABBAR;

typedef struct {
  TUI_WIDGET    Base;
  INT32         Top;         ///< first visible row index
  TUI_WIDGET    *Sel;        ///< selected (focused) row
  INT32         PromptCols;  ///< width of prompt column, 0 = 50%
} TUI_LIST;

typedef struct {
  TUI_WIDGET    Base;
  INT32         Top;
  TUI_ROLE      Role;
} TUI_TEXTVIEW;

typedef enum {
  TuiFieldLabel = 0,     ///< static prompt / text
  TuiFieldSubtitle,      ///< heading
  TuiFieldButton,        ///< action, link to sub page
  TuiFieldToggle,        ///< boolean
  TuiFieldChoice,        ///< one of N
  TuiFieldNumeric,       ///< integer with range
  TuiFieldText,          ///< string
  TuiFieldPassword,      ///< string, masked
  TuiFieldOrdered,       ///< ordered list of items
  TuiFieldDate,          ///< YYYY/MM/DD
  TuiFieldTime           ///< HH:MM:SS
} TUI_FIELD_KIND;

typedef struct {
  TUI_WIDGET        Base;
  TUI_FIELD_KIND    Kind;
  // Value (meaning depends on Kind)
  BOOLEAN           Bool;
  UINTN             ChoiceCount;
  CHAR16            **Choices;      ///< owned
  UINTN             ChoiceIndex;    ///< Choice: current; Ordered: cursor
  UINTN             *Order;         ///< Ordered: permutation of Choices (owned)
  INT64             Num;
  INT64             Min;
  INT64             Max;
  INT64             Step;
  BOOLEAN           Hex;
  CHAR16            *Str;           ///< Text/Password value (owned)
  UINTN             MinLen;
  UINTN             MaxLen;
  UINT16            Date[3];        ///< Y M D, or H M S for Time
  UINTN             Segment;        ///< active segment for Date/Time
  BOOLEAN           Editing;        ///< Date/Time/Numeric inline editing
  CHAR16            EditBuf[24];
  CHAR16            *ValueText;     ///< optional override for value column (owned)
  BOOLEAN           Arrow;          ///< Button: show "▶" sub page marker
} TUI_FIELD;

typedef struct {
  TUI_WIDGET    Base;
  UINTN         Count;
  CHAR16        **Items;
  UINTN         Sel;
  INT32         Top;
} TUI_MENU;

//
// ---------------------------------------------------------------------------
// API
// ---------------------------------------------------------------------------
//

/** Initialize on gST->ConOut/ConIn. Chooses the largest text mode up to MaxCols x MaxRows (0 = no limit). */
EFI_STATUS EFIAPI TuiScreenInit (OUT TUI_SCREEN *S, IN INT32 MaxCols, IN INT32 MaxRows);
/** Restore console state and free buffers. Widgets are not freed. */
VOID EFIAPI TuiScreenFini (IN TUI_SCREEN *S);
VOID EFIAPI TuiThemeDefault (OUT TUI_THEME *T);
/** Mark the whole screen for a full repaint (e.g. after another app drew on it). */
VOID EFIAPI TuiInvalidate (IN TUI_SCREEN *S);

// --- drawing primitives (into back buffer, clipped) ---
VOID  EFIAPI TuiFill (IN TUI_SCREEN *S, IN TUI_RECT R, IN CHAR16 Ch, IN UINT8 Attr);
INT32 EFIAPI TuiPutStr (IN TUI_SCREEN *S, IN INT32 X, IN INT32 Y, IN INT32 MaxW, IN CONST CHAR16 *Str, IN UINT8 Attr);
VOID  EFIAPI TuiFrame (IN TUI_SCREEN *S, IN TUI_RECT R, IN UINT8 Attr, IN CONST CHAR16 *Title OPTIONAL);
UINT8 EFIAPI TuiAttr (IN TUI_SCREEN *S, IN TUI_ROLE Role);
/** Display width in cells (wide glyphs count 2). */
INT32 EFIAPI TuiStrWidth (IN CONST CHAR16 *Str);
/** Word-wrap Str to Width; returns number of lines; fills Lines[i] start/len when non-NULL. */
UINTN EFIAPI TuiWrap (IN CONST CHAR16 *Str, IN INT32 Width, OUT UINTN *Starts OPTIONAL, OUT UINTN *Lens OPTIONAL, IN UINTN Max);

// --- widget tree ---
TUI_WIDGET *EFIAPI TuiWidgetNew (IN CONST TUI_WIDGET_CLASS *Class);
VOID EFIAPI TuiWidgetFree (IN TUI_WIDGET *W);         ///< frees subtree
VOID EFIAPI TuiAppend (IN TUI_WIDGET *Parent, IN TUI_WIDGET *Child);
VOID EFIAPI TuiRemoveChildren (IN TUI_WIDGET *Parent);   ///< frees children
VOID EFIAPI TuiSetText (IN TUI_WIDGET *W, IN CONST CHAR16 *Text);
VOID EFIAPI TuiSetHelp (IN TUI_WIDGET *W, IN CONST CHAR16 *Help OPTIONAL);
VOID EFIAPI TuiSetTitle (IN TUI_WIDGET *W, IN CONST CHAR16 *Title OPTIONAL);
VOID EFIAPI TuiSetHandler (IN TUI_WIDGET *W, IN TUI_HANDLER Handler, IN VOID *Context);
VOID EFIAPI TuiSetFlag (IN TUI_WIDGET *W, IN UINT32 Flag, IN BOOLEAN On);
VOID EFIAPI TuiLayoutTree (IN TUI_WIDGET *W, IN TUI_RECT R);
VOID EFIAPI TuiPaintTree (IN TUI_WIDGET *W, IN TUI_SCREEN *S);
VOID EFIAPI TuiMeasure (IN TUI_WIDGET *W, OUT INT32 *PrefW, OUT INT32 *PrefH);
BOOLEAN EFIAPI TuiIsFocusable (IN TUI_WIDGET *W);
VOID EFIAPI TuiSetFocus (IN TUI_SCREEN *S, IN TUI_WIDGET *W);
/** Deliver an event to W and bubble it to parents until handled. */
BOOLEAN EFIAPI TuiDispatch (IN TUI_SCREEN *S, IN TUI_WIDGET *W, IN TUI_EVENT *E);
/** Notify W's handler chain of an Activate/Change/Select event. */
BOOLEAN EFIAPI TuiEmit (IN TUI_SCREEN *S, IN TUI_WIDGET *W, IN TUI_EVENT_TYPE Type, IN INTN Index);

// --- widget constructors ---
TUI_WIDGET *EFIAPI TuiContainerNew (IN TUI_DIRECTION Dir, IN INT32 Gap);
TUI_WIDGET *EFIAPI TuiGridNew (IN INT32 Cols, IN INT32 Gap);
TUI_WIDGET *EFIAPI TuiLabelNew (IN CONST CHAR16 *Text, IN TUI_ROLE Role);
TUI_WIDGET *EFIAPI TuiTabBarNew (IN UINTN Count, IN CONST CHAR16 **Labels);
VOID        EFIAPI TuiTabBarSetActive (IN TUI_WIDGET *TabBar, IN UINTN Index);
TUI_WIDGET *EFIAPI TuiListNew (VOID);
VOID        EFIAPI TuiListSelect (IN TUI_SCREEN *S, IN TUI_WIDGET *List, IN TUI_WIDGET *Row OPTIONAL);
TUI_WIDGET *EFIAPI TuiTextViewNew (IN TUI_ROLE Role);
TUI_WIDGET *EFIAPI TuiMenuNew (IN UINTN Count, IN CONST CHAR16 **Items, IN UINTN Sel);

TUI_FIELD *EFIAPI TuiFieldNew (IN TUI_FIELD_KIND Kind, IN CONST CHAR16 *Prompt);
TUI_FIELD *EFIAPI TuiToggleNew (IN CONST CHAR16 *Prompt, IN BOOLEAN Value);
TUI_FIELD *EFIAPI TuiChoiceNew (IN CONST CHAR16 *Prompt, IN UINTN Count, IN CONST CHAR16 **Choices, IN UINTN Index);
TUI_FIELD *EFIAPI TuiNumericNew (IN CONST CHAR16 *Prompt, IN INT64 Value, IN INT64 Min, IN INT64 Max, IN INT64 Step, IN BOOLEAN Hex);
TUI_FIELD *EFIAPI TuiTextNew (IN CONST CHAR16 *Prompt, IN CONST CHAR16 *Value, IN UINTN MinLen, IN UINTN MaxLen, IN BOOLEAN Password);
TUI_FIELD *EFIAPI TuiOrderedNew (IN CONST CHAR16 *Prompt, IN UINTN Count, IN CONST CHAR16 **Items);
TUI_FIELD *EFIAPI TuiButtonNew (IN CONST CHAR16 *Prompt, IN BOOLEAN SubPageArrow);
TUI_FIELD *EFIAPI TuiDateTimeNew (IN CONST CHAR16 *Prompt, IN BOOLEAN IsTime, IN UINT16 A, IN UINT16 B, IN UINT16 C);
VOID       EFIAPI TuiFieldSetStr (IN TUI_FIELD *F, IN CONST CHAR16 *Value);
VOID       EFIAPI TuiFieldSetValueText (IN TUI_FIELD *F, IN CONST CHAR16 *Text OPTIONAL);
VOID       EFIAPI TuiFieldSetChoices (IN TUI_FIELD *F, IN UINTN Count, IN CONST CHAR16 **Choices);
/** Value column text of a field (caller frees). */
CHAR16    *EFIAPI TuiFieldValueText (IN TUI_FIELD *F);

// --- run loop and dialogs ---
/** Run until S->Quit. TimerMs > 0 delivers TuiEvtTimer to the root handler. */
UINTN EFIAPI TuiRun (IN TUI_SCREEN *S, IN UINTN TimerMs);
/** Lay out, paint and flush now. */
VOID EFIAPI TuiRefresh (IN TUI_SCREEN *S);
/** Wait for one key. TimeoutMs = 0 waits forever. Returns EFI_TIMEOUT on timeout. */
EFI_STATUS EFIAPI TuiReadKey (IN TUI_SCREEN *S, OUT EFI_KEY_DATA *Key, IN UINTN TimeoutMs);

typedef enum { TuiMsgOk = 0, TuiMsgYesNo, TuiMsgYesNoCancel } TUI_MSG_KIND;
/** Returns 0 = OK/Yes, 1 = No, 2 = Cancel (Esc). */
UINTN EFIAPI TuiMessageBox (IN TUI_SCREEN *S, IN CONST CHAR16 *Title, IN CONST CHAR16 *Text, IN TUI_MSG_KIND Kind);
/** Pick one item. Returns TRUE and *Index when chosen, FALSE on Esc. */
BOOLEAN EFIAPI TuiChooseDialog (IN TUI_SCREEN *S, IN CONST CHAR16 *Title, IN UINTN Count, IN CONST CHAR16 **Items, IN OUT UINTN *Index);
/** Edit a string. Returns TRUE with new *Value (caller frees) or FALSE on Esc. */
BOOLEAN EFIAPI TuiInputDialog (IN TUI_SCREEN *S, IN CONST CHAR16 *Title, IN CONST CHAR16 *Initial, IN UINTN MinLen, IN UINTN MaxLen, IN BOOLEAN Masked, OUT CHAR16 **Value);
/** Edit a number. Returns TRUE with *Value, FALSE on Esc. */
BOOLEAN EFIAPI TuiNumberDialog (IN TUI_SCREEN *S, IN CONST CHAR16 *Title, IN INT64 Min, IN INT64 Max, IN BOOLEAN Hex, IN OUT INT64 *Value);
/** Reorder items. Returns TRUE with updated Order[] or FALSE on Esc. */
BOOLEAN EFIAPI TuiOrderDialog (IN TUI_SCREEN *S, IN CONST CHAR16 *Title, IN UINTN Count, IN CONST CHAR16 **Items, IN OUT UINTN *Order);

// --- key helpers ---
#define TUI_CTRL(c)  ((CHAR16)((c) & 0x1F))
BOOLEAN EFIAPI TuiKeyIs (IN CONST EFI_KEY_DATA *K, IN UINT16 Scan, IN CHAR16 Ch);

#endif
