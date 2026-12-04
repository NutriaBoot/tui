/** @file
  TuiLib modal dialogs: message box, choice list, text/number input, reorder.

  Dialogs run their own key loop on top of the painted widget tree, so they
  can be used from any event handler.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "TuiInternal.h"

TUI_RECT
TuiDialogFrame (
  IN TUI_SCREEN    *S,
  IN INT32         W,
  IN INT32         H,
  IN CONST CHAR16  *Title
  )
{
  TUI_RECT  R;
  UINT8     A;

  TuiPaintBase (S);
  W   = TUI_MIN (W + 2, S->Cols - 2);
  H   = TUI_MIN (H + 2, S->Rows - 2);
  R.X = (S->Cols - W) / 2;
  R.Y = (S->Rows - H) / 2;
  R.W = W;
  R.H = H;
  A   = TuiAttr (S, TuiRoleDialog);
  TuiFill (S, R, L' ', A);
  TuiFrame (S, R, A, Title);
  R.X += 1;
  R.Y += 1;
  R.W -= 2;
  R.H -= 2;
  return R;
}

VOID
TuiDrawEdit (
  IN TUI_SCREEN    *S,
  IN INT32         X,
  IN INT32         Y,
  IN INT32         W,
  IN CONST CHAR16  *Buf,
  IN UINTN         Cursor,
  IN BOOLEAN       Masked
  )
{
  TUI_RECT  R;
  UINTN     Len;
  UINTN     First;
  UINTN     I;
  CHAR16    Ch[2];
  UINT8     A;
  UINT8     Ca;

  R.X = X;
  R.Y = Y;
  R.W = W;
  R.H = 1;
  A   = TuiAttr (S, TuiRoleEdit);
  Ca  = TuiAttr (S, TuiRoleFocus);
  TuiFill (S, R, L' ', A);
  Len   = StrLen (Buf);
  First = (Cursor >= (UINTN)W) ? Cursor - W + 1 : 0;
  Ch[1] = 0;
  for (I = First; I <= Len && (INT32)(I - First) < W; I++) {
    Ch[0] = (I < Len) ? (Masked ? L'*' : Buf[I]) : L' ';
    TuiPutStr (S, X + (INT32)(I - First), Y, 1, Ch, (I == Cursor) ? Ca : A);
  }
}

BOOLEAN
TuiEditKey (
  IN CONST EFI_KEY_DATA  *K,
  IN OUT CHAR16          *Buf,
  IN UINTN               BufMax,
  IN OUT UINTN           *Cursor,
  IN CONST CHAR16        *Allowed OPTIONAL
  )
{
  UINTN   Len;
  CHAR16  Ch;

  Len = StrLen (Buf);
  Ch  = K->Key.UnicodeChar;
  switch (K->Key.ScanCode) {
    case SCAN_LEFT:
      if (*Cursor > 0) {
        (*Cursor)--;
      }

      return TRUE;
    case SCAN_RIGHT:
      if (*Cursor < Len) {
        (*Cursor)++;
      }

      return TRUE;
    case SCAN_HOME:
      *Cursor = 0;
      return TRUE;
    case SCAN_END:
      *Cursor = Len;
      return TRUE;
    case SCAN_DELETE:
      if (*Cursor < Len) {
        CopyMem (&Buf[*Cursor], &Buf[*Cursor + 1], (Len - *Cursor) * sizeof (CHAR16));
      }

      return TRUE;
    case SCAN_NULL:
      break;
    default:
      return FALSE;
  }

  if (Ch == CHAR_BACKSPACE) {
    if (*Cursor > 0) {
      CopyMem (&Buf[*Cursor - 1], &Buf[*Cursor], (Len - *Cursor + 1) * sizeof (CHAR16));
      (*Cursor)--;
    }

    return TRUE;
  }

  if ((Ch < 0x20) || (Ch == 0x7F)) {
    return FALSE;
  }

  if (Allowed != NULL) {
    CONST CHAR16  *P;
    for (P = Allowed; *P != 0 && *P != Ch; P++) {
    }

    if (*P == 0) {
      return TRUE;     // swallow, not allowed
    }
  }

  if (Len + 1 >= BufMax) {
    return TRUE;
  }

  CopyMem (&Buf[*Cursor + 1], &Buf[*Cursor], (Len - *Cursor + 1) * sizeof (CHAR16));
  Buf[*Cursor] = Ch;
  (*Cursor)++;
  return TRUE;
}

STATIC
BOOLEAN
IsEnter (
  IN CONST EFI_KEY_DATA  *K
  )
{
  return TuiKeyIs (K, SCAN_NULL, CHAR_CARRIAGE_RETURN);
}

STATIC
BOOLEAN
IsEsc (
  IN CONST EFI_KEY_DATA  *K
  )
{
  return TuiKeyIs (K, SCAN_ESC, 0);
}

UINTN
EFIAPI
TuiMessageBox (
  IN TUI_SCREEN    *S,
  IN CONST CHAR16  *Title,
  IN CONST CHAR16  *Text,
  IN TUI_MSG_KIND  Kind
  )
{
  CONST CHAR16  *Btn[3];
  UINTN         NBtn;
  UINTN         Sel;
  INT32         W;
  INT32         H;
  INT32         Bw;
  UINTN         Lines;
  UINTN         Starts[32];
  UINTN         Lens[32];
  UINTN         I;
  TUI_RECT      R;
  INT32         X;
  EFI_KEY_DATA  K;
  CHAR16        *Copy;
  CHAR16        Ch;

  NBtn = 0;
  if (Kind == TuiMsgOk) {
    Btn[NBtn++] = S->Str.Ok;
  } else {
    Btn[NBtn++] = S->Str.Yes;
    Btn[NBtn++] = S->Str.No;
    if (Kind == TuiMsgYesNoCancel) {
      Btn[NBtn++] = S->Str.Cancel;
    }
  }

  Bw = 0;
  for (I = 0; I < NBtn; I++) {
    Bw += TuiStrWidth (Btn[I]) + 4 + 2;
  }

  W     = TUI_MAX (TUI_MIN (TUI_MAX (TuiStrWidth (Text), TuiStrWidth (Title) + 4), S->Cols - 8), Bw);
  W     = TUI_MAX (W, 30);
  Copy  = TuiStrDup (Text != NULL ? Text : L"");
  Lines = TuiWrap (Copy, W, Starts, Lens, 32);
  Lines = TUI_MIN (Lines, 32);
  H     = (INT32)Lines + 2;
  Sel   = 0;
  for ( ; ;) {
    R = TuiDialogFrame (S, W + 2, H, Title);
    for (I = 0; I < Lines && (INT32)I < R.H - 2; I++) {
      Ch                         = Copy[Starts[I] + Lens[I]];
      Copy[Starts[I] + Lens[I]] = 0;
      TuiPutStr (S, R.X + 1, R.Y + (INT32)I, R.W - 2, &Copy[Starts[I]], TuiAttr (S, TuiRoleDialog));
      Copy[Starts[I] + Lens[I]] = Ch;
    }

    X = R.X + (R.W - Bw) / 2;
    for (I = 0; I < NBtn; I++) {
      UINT8  A = TuiAttr (S, (I == Sel) ? TuiRoleDialogFocus : TuiRoleDialog);
      X += TuiPutStr (S, X, R.Y + R.H - 1, 2, L"[ ", A);
      X += TuiPutStr (S, X, R.Y + R.H - 1, 40, Btn[I], A);
      X += TuiPutStr (S, X, R.Y + R.H - 1, 2, L" ]", A);
      X += 2;
    }

    TuiFlush (S);
    if (EFI_ERROR (TuiReadKey (S, &K, 0))) {
      Sel = 2;
      break;
    }

    if (IsEnter (&K)) {
      break;
    }

    if (IsEsc (&K)) {
      Sel = (Kind == TuiMsgOk) ? 0 : (Kind == TuiMsgYesNo ? 1 : 2);
      break;
    }

    if ((K.Key.ScanCode == SCAN_LEFT) || (K.Key.ScanCode == SCAN_UP)) {
      Sel = (Sel == 0) ? NBtn - 1 : Sel - 1;
    } else if ((K.Key.ScanCode == SCAN_RIGHT) || (K.Key.ScanCode == SCAN_DOWN) || (K.Key.UnicodeChar == CHAR_TAB)) {
      Sel = (Sel + 1) % NBtn;
    } else if ((Kind != TuiMsgOk) && ((K.Key.UnicodeChar == L'y') || (K.Key.UnicodeChar == L'Y'))) {
      Sel = 0;
      break;
    } else if ((Kind != TuiMsgOk) && ((K.Key.UnicodeChar == L'n') || (K.Key.UnicodeChar == L'N'))) {
      Sel = 1;
      break;
    }
  }

  FreePool (Copy);
  return Sel;
}

BOOLEAN
EFIAPI
TuiChooseDialog (
  IN     TUI_SCREEN    *S,
  IN     CONST CHAR16  *Title,
  IN     UINTN         Count,
  IN     CONST CHAR16  **Items,
  IN OUT UINTN         *Index
  )
{
  INT32         W;
  INT32         H;
  UINTN         I;
  UINTN         Sel;
  INT32         Top;
  TUI_RECT      R;
  TUI_RECT      Row;
  EFI_KEY_DATA  K;
  BOOLEAN       Ok;

  if (Count == 0) {
    return FALSE;
  }

  W = TuiStrWidth (Title) + 4;
  for (I = 0; I < Count; I++) {
    W = TUI_MAX (W, TuiStrWidth (Items[I]) + 4);
  }

  W   = TUI_MIN (W, S->Cols - 6);
  H   = (INT32)TUI_MIN (Count, (UINTN)(S->Rows - 6));
  Sel = (*Index < Count) ? *Index : 0;
  Top = 0;
  Ok  = FALSE;
  for ( ; ;) {
    R = TuiDialogFrame (S, W, H, Title);
    if ((INT32)Sel < Top) {
      Top = (INT32)Sel;
    }

    if ((INT32)Sel >= Top + R.H) {
      Top = (INT32)Sel - R.H + 1;
    }

    for (I = (UINTN)Top; I < Count && (INT32)(I - Top) < R.H; I++) {
      UINT8  A = TuiAttr (S, (I == Sel) ? TuiRoleDialogFocus : TuiRoleDialog);
      Row.X = R.X;
      Row.Y = R.Y + (INT32)(I - Top);
      Row.W = R.W;
      Row.H = 1;
      TuiFill (S, Row, L' ', A);
      TuiPutStr (S, R.X + 1, Row.Y, R.W - 2, Items[I], A);
    }

    TuiFlush (S);
    if (EFI_ERROR (TuiReadKey (S, &K, 0)) || IsEsc (&K)) {
      break;
    }

    if (IsEnter (&K)) {
      *Index = Sel;
      Ok     = TRUE;
      break;
    }

    switch (K.Key.ScanCode) {
      case SCAN_UP:
        Sel = (Sel == 0) ? Count - 1 : Sel - 1;
        break;
      case SCAN_DOWN:
        Sel = (Sel + 1) % Count;
        break;
      case SCAN_PAGE_UP:
        Sel = (Sel > (UINTN)R.H) ? Sel - R.H : 0;
        break;
      case SCAN_PAGE_DOWN:
        Sel = TUI_MIN (Sel + R.H, Count - 1);
        break;
      case SCAN_HOME:
        Sel = 0;
        break;
      case SCAN_END:
        Sel = Count - 1;
        break;
      default:
        break;
    }
  }

  return Ok;
}

BOOLEAN
EFIAPI
TuiInputDialog (
  IN  TUI_SCREEN    *S,
  IN  CONST CHAR16  *Title,
  IN  CONST CHAR16  *Initial,
  IN  UINTN         MinLen,
  IN  UINTN         MaxLen,
  IN  BOOLEAN       Masked,
  OUT CHAR16        **Value
  )
{
  CHAR16        *Buf;
  UINTN         Cursor;
  INT32         W;
  TUI_RECT      R;
  EFI_KEY_DATA  K;
  BOOLEAN       Ok;
  CONST CHAR16  *Err;
  UINTN         Len;

  *Value = NULL;
  if (MaxLen == 0) {
    MaxLen = 64;
  }

  Buf = AllocateZeroPool ((MaxLen + 2) * sizeof (CHAR16));
  if (Buf == NULL) {
    return FALSE;
  }

  if (Initial != NULL) {
    StrnCpyS (Buf, MaxLen + 2, Initial, MaxLen);
  }

  Cursor = StrLen (Buf);
  W      = TUI_MIN (TUI_MAX ((INT32)MaxLen + 2, TUI_MAX (TuiStrWidth (Title) + 4, 30)), S->Cols - 8);
  Ok     = FALSE;
  Err    = NULL;
  for ( ; ;) {
    R = TuiDialogFrame (S, W, 2, Title);
    TuiDrawEdit (S, R.X + 1, R.Y, R.W - 2, Buf, Cursor, Masked);
    if (Err != NULL) {
      TuiPutStr (S, R.X + 1, R.Y + 1, R.W - 2, Err, TuiAttr (S, TuiRoleError));
    }

    TuiFlush (S);
    if (EFI_ERROR (TuiReadKey (S, &K, 0)) || IsEsc (&K)) {
      break;
    }

    Err = NULL;
    if (IsEnter (&K)) {
      Len = StrLen (Buf);
      if (Len < MinLen) {
        Err = S->Str.TooShort;
        continue;
      }

      Ok = TRUE;
      break;
    }

    TuiEditKey (&K, Buf, MaxLen + 1, &Cursor, NULL);
  }

  if (Ok) {
    *Value = Buf;
  } else {
    ZeroMem (Buf, (MaxLen + 2) * sizeof (CHAR16));
    FreePool (Buf);
  }

  return Ok;
}

STATIC
BOOLEAN
ParseNum (
  IN  CONST CHAR16  *Buf,
  IN  BOOLEAN       Hex,
  OUT INT64         *Out
  )
{
  INT64    V;
  BOOLEAN  Neg;
  UINTN    D;

  V   = 0;
  Neg = FALSE;
  if (*Buf == L'-') {
    Neg = TRUE;
    Buf++;
  }

  if (Hex && (Buf[0] == L'0') && ((Buf[1] == L'x') || (Buf[1] == L'X'))) {
    Buf += 2;
  }

  if (*Buf == 0) {
    return FALSE;
  }

  for ( ; *Buf != 0; Buf++) {
    if ((*Buf >= L'0') && (*Buf <= L'9')) {
      D = *Buf - L'0';
    } else if (Hex && (*Buf >= L'a') && (*Buf <= L'f')) {
      D = *Buf - L'a' + 10;
    } else if (Hex && (*Buf >= L'A') && (*Buf <= L'F')) {
      D = *Buf - L'A' + 10;
    } else {
      return FALSE;
    }

    if (V > DivS64x64Remainder (0x7FFFFFFFFFFFFFFFLL - (INT64)D, Hex ? 16 : 10, NULL)) {
      return FALSE;
    }

    V = MultS64x64 (V, Hex ? 16 : 10) + (INT64)D;
  }

  *Out = Neg ? -V : V;
  return TRUE;
}

BOOLEAN
EFIAPI
TuiNumberDialog (
  IN     TUI_SCREEN    *S,
  IN     CONST CHAR16  *Title,
  IN     INT64         Min,
  IN     INT64         Max,
  IN     BOOLEAN       Hex,
  IN OUT INT64         *Value
  )
{
  CHAR16        Buf[24];
  CHAR16        Hint[64];
  UINTN         Cursor;
  INT32         W;
  TUI_RECT      R;
  EFI_KEY_DATA  K;
  BOOLEAN       Ok;
  CONST CHAR16  *Err;
  INT64         V;

  if (Hex) {
    UnicodeSPrint (Buf, sizeof (Buf), L"%lX", *Value);
    UnicodeSPrint (Hint, sizeof (Hint), L"0x%lX - 0x%lX", Min, Max);
  } else {
    UnicodeSPrint (Buf, sizeof (Buf), L"%ld", *Value);
    UnicodeSPrint (Hint, sizeof (Hint), S->Str.RangeFmt, Min, Max);
  }

  Cursor = StrLen (Buf);
  W      = TUI_MAX (TUI_MAX (TuiStrWidth (Hint), TuiStrWidth (Title)) + 4, 26);
  Ok     = FALSE;
  Err    = NULL;
  for ( ; ;) {
    R = TuiDialogFrame (S, W, 3, Title);
    TuiDrawEdit (S, R.X + 1, R.Y, R.W - 2, Buf, Cursor, FALSE);
    TuiPutStr (S, R.X + 1, R.Y + 1, R.W - 2, Hint, TuiAttr (S, TuiRoleDialog));
    if (Err != NULL) {
      TuiPutStr (S, R.X + 1, R.Y + 2, R.W - 2, Err, TuiAttr (S, TuiRoleError));
    }

    TuiFlush (S);
    if (EFI_ERROR (TuiReadKey (S, &K, 0)) || IsEsc (&K)) {
      break;
    }

    Err = NULL;
    if (IsEnter (&K)) {
      if (!ParseNum (Buf, Hex, &V) || (V < Min) || (V > Max)) {
        Err = S->Str.OutOfRange;
        continue;
      }

      *Value = V;
      Ok     = TRUE;
      break;
    }

    TuiEditKey (&K, Buf, ARRAY_SIZE (Buf) - 1, &Cursor, Hex ? L"0123456789abcdefABCDEFxX-" : L"0123456789-");
  }

  return Ok;
}

BOOLEAN
EFIAPI
TuiOrderDialog (
  IN     TUI_SCREEN    *S,
  IN     CONST CHAR16  *Title,
  IN     UINTN         Count,
  IN     CONST CHAR16  **Items,
  IN OUT UINTN         *Order
  )
{
  INT32         W;
  INT32         H;
  UINTN         I;
  UINTN         Sel;
  UINTN         Tmp;
  INT32         Top;
  TUI_RECT      R;
  TUI_RECT      Row;
  EFI_KEY_DATA  K;
  BOOLEAN       Ok;
  CHAR16        Ch;

  if (Count == 0) {
    return FALSE;
  }

  W = TuiStrWidth (Title) + 4;
  for (I = 0; I < Count; I++) {
    W = TUI_MAX (W, TuiStrWidth (Items[I]) + 4);
  }

  W   = TUI_MIN (TUI_MAX (W, 30), S->Cols - 6);
  H   = (INT32)TUI_MIN (Count, (UINTN)(S->Rows - 8)) + 1;
  Sel = 0;
  Top = 0;
  Ok  = FALSE;
  for ( ; ;) {
    R = TuiDialogFrame (S, W, H, Title);
    if ((INT32)Sel < Top) {
      Top = (INT32)Sel;
    }

    if ((INT32)Sel >= Top + R.H - 1) {
      Top = (INT32)Sel - (R.H - 1) + 1;
    }

    for (I = (UINTN)Top; I < Count && (INT32)(I - Top) < R.H - 1; I++) {
      UINT8  A = TuiAttr (S, (I == Sel) ? TuiRoleDialogFocus : TuiRoleDialog);
      Row.X = R.X;
      Row.Y = R.Y + (INT32)(I - Top);
      Row.W = R.W;
      Row.H = 1;
      TuiFill (S, Row, L' ', A);
      TuiPutStr (S, R.X + 1, Row.Y, R.W - 2, Items[Order[I]], A);
    }

    TuiPutStr (S, R.X + 1, R.Y + R.H - 1, R.W - 2, L"+/- : move   Enter : OK", TuiAttr (S, TuiRoleDialog));
    TuiFlush (S);
    if (EFI_ERROR (TuiReadKey (S, &K, 0)) || IsEsc (&K)) {
      break;
    }

    if (IsEnter (&K)) {
      Ok = TRUE;
      break;
    }

    Ch = (K.Key.ScanCode == SCAN_NULL) ? K.Key.UnicodeChar : 0;
    if (((Ch == L'+') || (Ch == L'=')) && (Sel > 0)) {
      Tmp            = Order[Sel - 1];
      Order[Sel - 1] = Order[Sel];
      Order[Sel]     = Tmp;
      Sel--;
    } else if (((Ch == L'-') || (Ch == L'_')) && (Sel + 1 < Count)) {
      Tmp            = Order[Sel + 1];
      Order[Sel + 1] = Order[Sel];
      Order[Sel]     = Tmp;
      Sel++;
    } else if (K.Key.ScanCode == SCAN_UP) {
      Sel = (Sel == 0) ? Count - 1 : Sel - 1;
    } else if (K.Key.ScanCode == SCAN_DOWN) {
      Sel = (Sel + 1) % Count;
    } else if (K.Key.ScanCode == SCAN_HOME) {
      Sel = 0;
    } else if (K.Key.ScanCode == SCAN_END) {
      Sel = Count - 1;
    }
  }

  return Ok;
}
