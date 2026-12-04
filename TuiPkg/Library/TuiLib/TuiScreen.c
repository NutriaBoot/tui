/** @file
  TuiLib screen: back buffer, primitives, differential flush, key input.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "TuiInternal.h"
#include <Library/UefiRuntimeServicesTableLib.h>

STATIC CONST TUI_STRINGS  mDefaultStrings = {
  L"OK", L"Cancel", L"Yes", L"No",
  L"Range: %ld - %ld",
  L"Too short", L"Too long", L"Out of range",
  L"Confirm", L"Values do not match"
};

VOID
EFIAPI
TuiThemeDefault (
  OUT TUI_THEME  *T
  )
{
  // Aptio-like: light gray body, blue title/tabs, white-on-blue focus.
  T->Attr[TuiRoleNormal]      = EFI_TEXT_ATTR (EFI_BLUE, EFI_LIGHTGRAY);
  T->Attr[TuiRoleDim]         = EFI_TEXT_ATTR (EFI_DARKGRAY, EFI_LIGHTGRAY);
  T->Attr[TuiRoleFocus]       = EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE);
  T->Attr[TuiRoleValue]       = EFI_TEXT_ATTR (EFI_BLACK, EFI_LIGHTGRAY);
  T->Attr[TuiRoleValueFocus]  = EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE);
  T->Attr[TuiRoleTitle]       = EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE);
  T->Attr[TuiRoleTab]         = EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE);
  T->Attr[TuiRoleTabActive]   = EFI_TEXT_ATTR (EFI_BLUE, EFI_LIGHTGRAY);
  T->Attr[TuiRolePanel]       = EFI_TEXT_ATTR (EFI_BLUE, EFI_LIGHTGRAY);
  T->Attr[TuiRoleStatus]      = EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE);
  T->Attr[TuiRoleDialog]      = EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE);
  T->Attr[TuiRoleDialogFocus] = EFI_TEXT_ATTR (EFI_BLUE, EFI_LIGHTGRAY);
  T->Attr[TuiRoleEdit]        = EFI_TEXT_ATTR (EFI_BLACK, EFI_LIGHTGRAY);
  T->Attr[TuiRoleError]       = EFI_TEXT_ATTR (EFI_WHITE, EFI_RED);
  T->Attr[TuiRoleSubtitle]    = EFI_TEXT_ATTR (EFI_BLUE, EFI_LIGHTGRAY);
  T->Attr[TuiRoleBorder]      = EFI_TEXT_ATTR (EFI_BLUE, EFI_LIGHTGRAY);
  T->AsciiFrames              = FALSE;
}

UINT8
EFIAPI
TuiAttr (
  IN TUI_SCREEN  *S,
  IN TUI_ROLE    Role
  )
{
  return S->Theme.Attr[Role < TuiRoleMax ? Role : TuiRoleNormal];
}

EFI_STATUS
EFIAPI
TuiScreenInit (
  OUT TUI_SCREEN  *S,
  IN  INT32       MaxCols,
  IN  INT32       MaxRows
  )
{
  EFI_STATUS  Status;
  INT32       Mode;
  INT32       Best;
  UINTN       BestArea;
  UINTN       C;
  UINTN       R;
  UINTN       N;

  ZeroMem (S, sizeof (*S));
  S->Out = gST->ConOut;
  S->In  = gST->ConIn;
  if ((S->Out == NULL) || (S->In == NULL)) {
    return EFI_UNSUPPORTED;
  }

  gBS->HandleProtocol (gST->ConsoleInHandle, &gEfiSimpleTextInputExProtocolGuid, (VOID **)&S->InEx);

  S->SavedAttr   = S->Out->Mode->Attribute;
  S->SavedCursor = S->Out->Mode->CursorVisible;
  S->SavedMode   = S->Out->Mode->Mode;

  Best     = -1;
  BestArea = 0;
  for (Mode = 0; Mode < S->Out->Mode->MaxMode; Mode++) {
    if (EFI_ERROR (S->Out->QueryMode (S->Out, (UINTN)Mode, &C, &R))) {
      continue;
    }

    if (((MaxCols > 0) && (C > (UINTN)MaxCols)) || ((MaxRows > 0) && (R > (UINTN)MaxRows))) {
      continue;
    }

    if (C * R > BestArea) {
      BestArea = C * R;
      Best     = Mode;
    }
  }

  if ((Best >= 0) && (Best != S->Out->Mode->Mode)) {
    S->Out->SetMode (S->Out, (UINTN)Best);
  }

  Status = S->Out->QueryMode (S->Out, (UINTN)S->Out->Mode->Mode, &C, &R);
  if (EFI_ERROR (Status)) {
    C = 80;
    R = 25;
  }

  S->Cols = (INT32)C;
  S->Rows = (INT32)R;
  N       = C * R;
  S->Back  = AllocateZeroPool (N * sizeof (TUI_CELL));
  S->Front = AllocateZeroPool (N * sizeof (TUI_CELL));
  if ((S->Back == NULL) || (S->Front == NULL)) {
    TuiScreenFini (S);
    return EFI_OUT_OF_RESOURCES;
  }

  TuiThemeDefault (&S->Theme);
  CopyMem (&S->Str, &mDefaultStrings, sizeof (S->Str));
  S->Clip.X = 0;
  S->Clip.Y = 0;
  S->Clip.W = S->Cols;
  S->Clip.H = S->Rows;
  S->Out->EnableCursor (S->Out, FALSE);
  S->FullRedraw = TRUE;
  return EFI_SUCCESS;
}

VOID
EFIAPI
TuiScreenFini (
  IN TUI_SCREEN  *S
  )
{
  if (S->Out != NULL) {
    S->Out->SetAttribute (S->Out, (UINTN)S->SavedAttr);
    S->Out->ClearScreen (S->Out);
    S->Out->EnableCursor (S->Out, S->SavedCursor);
  }

  if (S->Back != NULL) {
    FreePool (S->Back);
    S->Back = NULL;
  }

  if (S->Front != NULL) {
    FreePool (S->Front);
    S->Front = NULL;
  }
}

VOID
EFIAPI
TuiInvalidate (
  IN TUI_SCREEN  *S
  )
{
  S->FullRedraw = TRUE;
}

INT32
TuiCharWidth (
  IN CHAR16  Ch
  )
{
  // East Asian wide ranges (approximation sufficient for UI text).
  if (((Ch >= 0x1100) && (Ch <= 0x115F)) || ((Ch >= 0x2E80) && (Ch <= 0xA4CF)) ||
      ((Ch >= 0xAC00) && (Ch <= 0xD7A3)) || ((Ch >= 0xF900) && (Ch <= 0xFAFF)) ||
      ((Ch >= 0xFE30) && (Ch <= 0xFE4F)) || ((Ch >= 0xFF00) && (Ch <= 0xFF60)) ||
      ((Ch >= 0xFFE0) && (Ch <= 0xFFE6)))
  {
    return 2;
  }

  return 1;
}

INT32
EFIAPI
TuiStrWidth (
  IN CONST CHAR16  *Str
  )
{
  INT32  W;

  W = 0;
  if (Str != NULL) {
    for ( ; *Str != 0; Str++) {
      W += TuiCharWidth (*Str);
    }
  }

  return W;
}

STATIC
BOOLEAN
InClip (
  IN TUI_SCREEN  *S,
  IN INT32       X,
  IN INT32       Y
  )
{
  return (BOOLEAN)(X >= S->Clip.X && Y >= S->Clip.Y && X < S->Clip.X + S->Clip.W &&
                   Y < S->Clip.Y + S->Clip.H && X >= 0 && Y >= 0 && X < S->Cols && Y < S->Rows);
}

STATIC
VOID
PutCell (
  IN TUI_SCREEN  *S,
  IN INT32       X,
  IN INT32       Y,
  IN CHAR16      Ch,
  IN UINT8       Attr
  )
{
  TUI_CELL  *C;

  if (!InClip (S, X, Y)) {
    return;
  }

  C = &S->Back[Y * S->Cols + X];
  // Keep wide glyph pairs consistent: overwriting half of a pair blanks the other half.
  if ((Ch != 0) && (C->Ch == 0) && (X > 0) && (S->Back[Y * S->Cols + X - 1].Ch != 0) &&
      (TuiCharWidth (S->Back[Y * S->Cols + X - 1].Ch) == 2))
  {
    S->Back[Y * S->Cols + X - 1].Ch = L' ';
  }

  if ((Ch != 0) && (C->Ch != 0) && (TuiCharWidth (C->Ch) == 2) && (TuiCharWidth (Ch) == 1) &&
      (X + 1 < S->Cols) && (S->Back[Y * S->Cols + X + 1].Ch == 0))
  {
    S->Back[Y * S->Cols + X + 1].Ch = L' ';
  }

  C->Ch   = Ch;
  C->Attr = Attr;
}

VOID
EFIAPI
TuiFill (
  IN TUI_SCREEN  *S,
  IN TUI_RECT    R,
  IN CHAR16      Ch,
  IN UINT8       Attr
  )
{
  INT32  X;
  INT32  Y;

  for (Y = R.Y; Y < R.Y + R.H; Y++) {
    for (X = R.X; X < R.X + R.W; X++) {
      PutCell (S, X, Y, Ch, Attr);
    }
  }
}

INT32
EFIAPI
TuiPutStr (
  IN TUI_SCREEN    *S,
  IN INT32         X,
  IN INT32         Y,
  IN INT32         MaxW,
  IN CONST CHAR16  *Str,
  IN UINT8         Attr
  )
{
  INT32  Used;
  INT32  Cw;

  Used = 0;
  if (Str == NULL) {
    return 0;
  }

  for ( ; *Str != 0; Str++) {
    if ((*Str == L'\n') || (*Str == L'\r')) {
      break;
    }

    Cw = TuiCharWidth (*Str);
    if (Used + Cw > MaxW) {
      break;
    }

    PutCell (S, X + Used, Y, *Str, Attr);
    if (Cw == 2) {
      PutCell (S, X + Used + 1, Y, 0, Attr);   // continuation cell
    }

    Used += Cw;
  }

  return Used;
}

VOID
EFIAPI
TuiFrame (
  IN TUI_SCREEN    *S,
  IN TUI_RECT      R,
  IN UINT8         Attr,
  IN CONST CHAR16  *Title OPTIONAL
  )
{
  INT32    X;
  INT32    Y;
  BOOLEAN  A;
  INT32    Tw;

  if ((R.W < 2) || (R.H < 2)) {
    return;
  }

  A = S->Theme.AsciiFrames;
  for (X = R.X + 1; X < R.X + R.W - 1; X++) {
    PutCell (S, X, R.Y, A ? L'-' : TUI_H, Attr);
    PutCell (S, X, R.Y + R.H - 1, A ? L'-' : TUI_H, Attr);
  }

  for (Y = R.Y + 1; Y < R.Y + R.H - 1; Y++) {
    PutCell (S, R.X, Y, A ? L'|' : TUI_V, Attr);
    PutCell (S, R.X + R.W - 1, Y, A ? L'|' : TUI_V, Attr);
  }

  PutCell (S, R.X, R.Y, A ? L'+' : TUI_TL, Attr);
  PutCell (S, R.X + R.W - 1, R.Y, A ? L'+' : TUI_TR, Attr);
  PutCell (S, R.X, R.Y + R.H - 1, A ? L'+' : TUI_BL, Attr);
  PutCell (S, R.X + R.W - 1, R.Y + R.H - 1, A ? L'+' : TUI_BR, Attr);
  if ((Title != NULL) && (*Title != 0) && (R.W > 6)) {
    Tw = TUI_MIN (TuiStrWidth (Title), R.W - 6);
    X  = R.X + (R.W - Tw - 2) / 2;
    PutCell (S, X, R.Y, L' ', Attr);
    TuiPutStr (S, X + 1, R.Y, Tw, Title, Attr);
    PutCell (S, X + 1 + Tw, R.Y, L' ', Attr);
  }
}

UINTN
EFIAPI
TuiWrap (
  IN  CONST CHAR16  *Str,
  IN  INT32         Width,
  OUT UINTN         *Starts OPTIONAL,
  OUT UINTN         *Lens OPTIONAL,
  IN  UINTN         Max
  )
{
  UINTN  Lines;
  UINTN  Pos;
  UINTN  LineStart;
  UINTN  LastSpace;
  INT32  Col;
  INT32  Cw;
  UINTN  Len;

  if ((Str == NULL) || (Width <= 0)) {
    return 0;
  }

  Len       = StrLen (Str);
  Lines     = 0;
  LineStart = 0;
  Pos       = 0;
  while (LineStart < Len || (Lines == 0 && Len == 0)) {
    if (Len == 0) {
      break;
    }

    Col       = 0;
    LastSpace = (UINTN)-1;
    Pos       = LineStart;
    while (Pos < Len && Str[Pos] != L'\n') {
      Cw = TuiCharWidth (Str[Pos]);
      if (Col + Cw > Width) {
        break;
      }

      if (Str[Pos] == L' ') {
        LastSpace = Pos;
      }

      Col += Cw;
      Pos++;
    }

    if ((Pos < Len) && (Str[Pos] != L'\n') && (LastSpace != (UINTN)-1) && (LastSpace > LineStart)) {
      Pos = LastSpace;     // break at the last space
    }

    if (Pos == LineStart && Pos < Len && Str[Pos] != L'\n') {
      Pos++;               // always make progress
    }

    if (Lines < Max) {
      if (Starts != NULL) {
        Starts[Lines] = LineStart;
      }

      if (Lens != NULL) {
        Lens[Lines] = Pos - LineStart;
      }
    }

    Lines++;
    LineStart = Pos;
    if ((LineStart < Len) && ((Str[LineStart] == L' ') || (Str[LineStart] == L'\n'))) {
      LineStart++;
    }
  }

  return Lines;
}

VOID
TuiFlush (
  IN TUI_SCREEN  *S
  )
{
  INT32     X;
  INT32     Y;
  INT32     Start;
  INT32     Last;
  UINT8     Attr;
  INT32     CurAttr;
  CHAR16    *Run;
  UINTN     N;
  TUI_CELL  *B;
  TUI_CELL  *F;

  Run = AllocatePool ((S->Cols + 1) * sizeof (CHAR16));
  if (Run == NULL) {
    return;
  }

  CurAttr = -1;
  if (S->FullRedraw) {
    S->Out->SetAttribute (S->Out, S->Back[0].Attr);
    S->Out->ClearScreen (S->Out);
    CurAttr = S->Back[0].Attr;
    SetMem (S->Front, S->Cols * S->Rows * sizeof (TUI_CELL), 0xFF);
    S->FullRedraw = FALSE;
  }

  for (Y = 0; Y < S->Rows; Y++) {
    // Never write the bottom-right cell: some consoles scroll on it.
    Last = (Y == S->Rows - 1) ? S->Cols - 1 : S->Cols;
    X    = 0;
    while (X < Last) {
      B = &S->Back[Y * S->Cols + X];
      F = &S->Front[Y * S->Cols + X];
      if ((B->Ch == F->Ch) && (B->Attr == F->Attr)) {
        X++;
        continue;
      }

      // A changed continuation cell is always rewritten together with its
      // head (see PutCell), so it needs no output of its own.
      if ((B->Ch == 0) && (X > 0)) {
        *F = *B;
        X++;
        continue;
      }

      // Run of changed cells with the same attribute.
      Start = X;
      Attr  = B->Attr;
      N     = 0;
      while (X < Last) {
        B = &S->Back[Y * S->Cols + X];
        F = &S->Front[Y * S->Cols + X];
        if (B->Attr != Attr) {
          break;
        }

        if ((X > Start) && (B->Ch == F->Ch) && (B->Attr == F->Attr)) {
          if ((X + 1 >= Last) ||
              ((S->Back[Y * S->Cols + X + 1].Ch == S->Front[Y * S->Cols + X + 1].Ch) &&
               (S->Back[Y * S->Cols + X + 1].Attr == S->Front[Y * S->Cols + X + 1].Attr)))
          {
            break;    // two unchanged cells: end the run
          }
        }

        if (B->Ch != 0) {
          Run[N++] = (B->Ch < 0x20) ? L' ' : B->Ch;
        }

        *F = *B;
        X++;
      }

      Run[N] = 0;
      if (N > 0) {
        if (CurAttr != Attr) {
          S->Out->SetAttribute (S->Out, Attr);
          CurAttr = Attr;
        }

        S->Out->SetCursorPosition (S->Out, (UINTN)Start, (UINTN)Y);
        S->Out->OutputString (S->Out, Run);
      }
    }
  }

  FreePool (Run);
}

BOOLEAN
EFIAPI
TuiKeyIs (
  IN CONST EFI_KEY_DATA  *K,
  IN UINT16              Scan,
  IN CHAR16              Ch
  )
{
  if (Scan != SCAN_NULL) {
    return (BOOLEAN)(K->Key.ScanCode == Scan);
  }

  return (BOOLEAN)(K->Key.ScanCode == SCAN_NULL && K->Key.UnicodeChar == Ch);
}

EFI_STATUS
EFIAPI
TuiReadKey (
  IN  TUI_SCREEN    *S,
  OUT EFI_KEY_DATA  *Key,
  IN  UINTN         TimeoutMs
  )
{
  EFI_STATUS  Status;
  EFI_EVENT   Events[2];
  UINTN       Count;
  UINTN       Index;
  EFI_EVENT   Timer;

  Timer = NULL;
  for ( ; ;) {
    ZeroMem (Key, sizeof (*Key));
    if (S->InEx != NULL) {
      Status = S->InEx->ReadKeyStrokeEx (S->InEx, Key);
    } else {
      Status = S->In->ReadKeyStroke (S->In, &Key->Key);
    }

    if (!EFI_ERROR (Status)) {
      if ((Key->Key.ScanCode == SCAN_NULL) && (Key->Key.UnicodeChar == CHAR_NULL)) {
        continue;    // shift-state-only report
      }

      break;
    }

    Events[0] = (S->InEx != NULL) ? S->InEx->WaitForKeyEx : S->In->WaitForKey;
    Count     = 1;
    if (TimeoutMs > 0) {
      if (Timer == NULL) {
        Status = gBS->CreateEvent (EVT_TIMER, 0, NULL, NULL, &Timer);
        if (EFI_ERROR (Status)) {
          return Status;
        }

        gBS->SetTimer (Timer, TimerRelative, MultU64x32 (TimeoutMs, 10000));
      }

      Events[1] = Timer;
      Count     = 2;
    }

    Status = gBS->WaitForEvent (Count, Events, &Index);
    if (EFI_ERROR (Status)) {
      break;
    }

    if (Index == 1) {
      Status = EFI_TIMEOUT;
      break;
    }
  }

  if (Timer != NULL) {
    gBS->CloseEvent (Timer);
  }

  // Serial terminals deliver Ctrl+letter as a control character; normalize CR.
  if ((Status == EFI_SUCCESS) && (Key->Key.UnicodeChar == CHAR_LINEFEED)) {
    Key->Key.UnicodeChar = CHAR_CARRIAGE_RETURN;
  }

  return Status;
}

BOOLEAN
TuiIsCtrlKey (
  IN CONST EFI_KEY_DATA  *K,
  IN CHAR16              Letter
  )
{
  return (BOOLEAN)(K->Key.UnicodeChar == TUI_CTRL (Letter));
}
