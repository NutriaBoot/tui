/** @file
  TuiLib field widget: one settings row (prompt + value) of any kind.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "TuiInternal.h"

STATIC CONST UINT16  mDateMin[3] = { 1900, 1, 1 };
STATIC CONST UINT16  mDateMax[3] = { 2099, 12, 31 };
STATIC CONST UINT16  mTimeMax[3] = { 23, 59, 59 };

STATIC
UINT16
DaysInMonth (
  IN UINT16  Y,
  IN UINT16  M
  )
{
  STATIC CONST UINT8  Days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

  if ((M < 1) || (M > 12)) {
    return 31;
  }

  if ((M == 2) && ((((Y % 4) == 0) && ((Y % 100) != 0)) || ((Y % 400) == 0))) {
    return 29;
  }

  return Days[M - 1];
}

STATIC
VOID
SegRange (
  IN  TUI_FIELD  *F,
  IN  UINTN      Seg,
  OUT UINT16     *Lo,
  OUT UINT16     *Hi
  )
{
  if (F->Kind == TuiFieldTime) {
    *Lo = 0;
    *Hi = mTimeMax[Seg];
  } else {
    *Lo = mDateMin[Seg];
    *Hi = (Seg == 2) ? DaysInMonth (F->Date[0], F->Date[1]) : mDateMax[Seg];
  }
}

CHAR16 *
EFIAPI
TuiFieldValueText (
  IN TUI_FIELD  *F
  )
{
  CHAR16  *Buf;
  UINTN   Size;
  UINTN   I;

  if (F->ValueText != NULL) {
    return TuiStrDup (F->ValueText);
  }

  Size = 512 * sizeof (CHAR16);
  Buf  = AllocateZeroPool (Size);
  if (Buf == NULL) {
    return NULL;
  }

  switch (F->Kind) {
    case TuiFieldToggle:
      StrCpyS (Buf, Size / sizeof (CHAR16), F->Bool ? L"[X]" : L"[ ]");
      break;
    case TuiFieldChoice:
      UnicodeSPrint (Buf, Size, L"[%s]", (F->ChoiceIndex < F->ChoiceCount) ? F->Choices[F->ChoiceIndex] : L"");
      break;
    case TuiFieldNumeric:
      if (F->Hex) {
        UnicodeSPrint (Buf, Size, L"[0x%lX]", F->Num);
      } else {
        UnicodeSPrint (Buf, Size, L"[%ld]", F->Num);
      }

      break;
    case TuiFieldText:
      UnicodeSPrint (Buf, Size, L"[%s]", (F->Str != NULL) ? F->Str : L"");
      break;
    case TuiFieldPassword:
      Buf[0] = 0;
      break;
    case TuiFieldOrdered:
      StrCatS (Buf, Size / sizeof (CHAR16), L"[");
      for (I = 0; I < F->ChoiceCount; I++) {
        if (I > 0) {
          StrCatS (Buf, Size / sizeof (CHAR16), L", ");
        }

        if (StrLen (Buf) + StrLen (F->Choices[F->Order[I]]) + 4 >= Size / sizeof (CHAR16)) {
          break;
        }

        StrCatS (Buf, Size / sizeof (CHAR16), F->Choices[F->Order[I]]);
      }

      StrCatS (Buf, Size / sizeof (CHAR16), L"]");
      break;
    case TuiFieldDate:
      UnicodeSPrint (Buf, Size, L"[%04d/%02d/%02d]", F->Date[0], F->Date[1], F->Date[2]);
      break;
    case TuiFieldTime:
      UnicodeSPrint (Buf, Size, L"[%02d:%02d:%02d]", F->Date[0], F->Date[1], F->Date[2]);
      break;
    default:
      Buf[0] = 0;
      break;
  }

  return Buf;
}

STATIC
INT32
PromptCols (
  IN TUI_WIDGET  *W
  )
{
  TUI_WIDGET  *P;
  INT32       Width;

  P     = W->Parent;
  Width = (W->Rect.W > 0) ? W->Rect.W : ((P != NULL) ? TuiInner (P).W - 1 : 40);
  if ((P != NULL) && (P->Class == &gTuiListClass) && (((TUI_LIST *)P)->PromptCols > 0)) {
    return TUI_MIN (((TUI_LIST *)P)->PromptCols, Width);
  }

  return Width / 2;
}

STATIC
BOOLEAN
FullWidthKind (
  IN TUI_FIELD  *F
  )
{
  return (BOOLEAN)(F->Kind == TuiFieldLabel || F->Kind == TuiFieldSubtitle ||
                   (F->Kind == TuiFieldButton && F->ValueText == NULL));
}

STATIC
VOID
FieldMeasure (
  IN TUI_WIDGET  *W,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  TUI_FIELD  *F;
  INT32      Cols;
  UINTN      N;

  F   = (TUI_FIELD *)W;
  *Pw = TUI_SIZE_FILL;
  Cols = FullWidthKind (F) ? ((W->Parent != NULL) ? TuiInner (W->Parent).W - 1 : 78) : PromptCols (W) - 1;
  if (F->Kind == TuiFieldButton) {
    Cols -= 2;
  }

  N   = (W->Text != NULL) ? TuiWrap (W->Text, TUI_MAX (Cols, 1), NULL, NULL, 0) : 1;
  *Ph = (INT32)TUI_MIN (TUI_MAX (N, 1), 4);
}

STATIC
VOID
PaintWrapped (
  IN TUI_SCREEN    *S,
  IN TUI_RECT      R,
  IN CONST CHAR16  *Text,
  IN UINT8         Attr
  )
{
  UINTN   Starts[8];
  UINTN   Lens[8];
  UINTN   N;
  UINTN   I;
  CHAR16  *Copy;

  if ((Text == NULL) || (R.W <= 0)) {
    return;
  }

  Copy = TuiStrDup (Text);
  if (Copy == NULL) {
    return;
  }

  N = TuiWrap (Copy, R.W, Starts, Lens, 8);
  for (I = 0; I < N && I < 8 && (INT32)I < R.H; I++) {
    Copy[Starts[I] + Lens[I]] = 0;
    TuiPutStr (S, R.X, R.Y + (INT32)I, R.W, &Copy[Starts[I]], Attr);
  }

  FreePool (Copy);
}

STATIC
VOID
FieldPaint (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_FIELD  *F;
  BOOLEAN    Focused;
  BOOLEAN    Dim;
  UINT8      Pa;
  UINT8      Va;
  TUI_RECT   R;
  INT32      Pc;
  INT32      X;
  CHAR16     *Value;
  CHAR16     Seg[8];
  UINTN      I;

  F       = (TUI_FIELD *)W;
  Focused = (BOOLEAN)(S->Focus == W);
  Dim     = (BOOLEAN)((W->Flags & TUI_WF_DISABLED) != 0);
  if (W->Rect.H <= 0) {
    return;
  }

  if (F->Kind == TuiFieldSubtitle) {
    Pa = TuiAttr (S, TuiRoleSubtitle);
  } else if ((W->Flags & TUI_WF_ERROR) != 0) {
    Pa = TuiAttr (S, TuiRoleError);
  } else if (Focused) {
    Pa = TuiAttr (S, TuiRoleFocus);
  } else {
    Pa = TuiAttr (S, Dim ? TuiRoleDim : TuiRoleNormal);
  }

  Va = Focused ? TuiAttr (S, TuiRoleValueFocus) : TuiAttr (S, Dim ? TuiRoleDim : TuiRoleValue);

  R = W->Rect;
  if (FullWidthKind (F)) {
    TuiFill (S, R, L' ', Focused ? Pa : TuiAttr (S, TuiRoleNormal));
    X = R.X;
    if (F->Kind == TuiFieldButton) {
      Seg[0] = F->Arrow ? TUI_ARROW_RIGHT : L' ';
      Seg[1] = 0;
      TuiPutStr (S, X, R.Y, 1, Seg, Pa);
      X += 2;
    }

    R.W -= (X - R.X);
    R.X  = X;
    PaintWrapped (S, R, W->Text, Pa);
    return;
  }

  Pc = PromptCols (W);
  {
    TUI_RECT  P;
    P   = R;
    P.W = Pc;
    TuiFill (S, P, L' ', Pa);
    P.W = Pc - 1;
    PaintWrapped (S, P, W->Text, Pa);
  }

  {
    TUI_RECT  V;
    V   = R;
    V.X = R.X + Pc;
    V.W = R.W - Pc;
    TuiFill (S, V, L' ', TuiAttr (S, Dim ? TuiRoleDim : TuiRoleValue));
    if ((F->Kind == TuiFieldDate) || (F->Kind == TuiFieldTime)) {
      // Draw segments so the active one can be highlighted.
      X = V.X;
      X += TuiPutStr (S, X, V.Y, V.W, L"[", Va);
      for (I = 0; I < 3; I++) {
        if (F->Kind == TuiFieldDate) {
          UnicodeSPrint (Seg, sizeof (Seg), (I == 0) ? L"%04d" : L"%02d", F->Date[I]);
        } else {
          UnicodeSPrint (Seg, sizeof (Seg), L"%02d", F->Date[I]);
        }

        X += TuiPutStr (S, X, V.Y, V.X + V.W - X, Seg, (Focused && I == F->Segment) ? TuiAttr (S, TuiRoleEdit) : Va);
        if (I < 2) {
          X += TuiPutStr (S, X, V.Y, V.X + V.W - X, (F->Kind == TuiFieldDate) ? L"/" : L":", Va);
        }
      }

      TuiPutStr (S, X, V.Y, V.X + V.W - X, L"]", Va);
    } else {
      Value = TuiFieldValueText (F);
      if (Value != NULL) {
        PaintWrapped (S, V, Value, Va);
        FreePool (Value);
      }
    }
  }
}

STATIC
VOID
Changed (
  IN TUI_SCREEN  *S,
  IN TUI_FIELD   *F
  )
{
  TuiEmit (S, &F->Base, TuiEvtChange, 0);
}

STATIC
BOOLEAN
DefaultActivate (
  IN TUI_SCREEN  *S,
  IN TUI_FIELD   *F
  )
{
  UINTN   Index;
  INT64   Num;
  CHAR16  *Str;
  UINTN   *Order;

  switch (F->Kind) {
    case TuiFieldToggle:
      F->Bool = (BOOLEAN) !F->Bool;
      Changed (S, F);
      return TRUE;
    case TuiFieldChoice:
      Index = F->ChoiceIndex;
      if (TuiChooseDialog (S, F->Base.Text, F->ChoiceCount, (CONST CHAR16 **)F->Choices, &Index) && (Index != F->ChoiceIndex)) {
        F->ChoiceIndex = Index;
        Changed (S, F);
      }

      return TRUE;
    case TuiFieldNumeric:
      Num = F->Num;
      if (TuiNumberDialog (S, F->Base.Text, F->Min, F->Max, F->Hex, &Num) && (Num != F->Num)) {
        F->Num = Num;
        Changed (S, F);
      }

      return TRUE;
    case TuiFieldText:
    case TuiFieldPassword:
      if (TuiInputDialog (S, F->Base.Text, (F->Kind == TuiFieldText) ? F->Str : L"", F->MinLen, F->MaxLen, (BOOLEAN)(F->Kind == TuiFieldPassword), &Str)) {
        if (F->Str != NULL) {
          ZeroMem (F->Str, StrSize (F->Str));
          FreePool (F->Str);
        }

        F->Str = Str;
        Changed (S, F);
      }

      return TRUE;
    case TuiFieldOrdered:
      Order = AllocateCopyPool (F->ChoiceCount * sizeof (UINTN), F->Order);
      if (Order == NULL) {
        return TRUE;
      }

      if (TuiOrderDialog (S, F->Base.Text, F->ChoiceCount, (CONST CHAR16 **)F->Choices, Order)) {
        if (CompareMem (Order, F->Order, F->ChoiceCount * sizeof (UINTN)) != 0) {
          CopyMem (F->Order, Order, F->ChoiceCount * sizeof (UINTN));
          Changed (S, F);
        }
      }

      FreePool (Order);
      return TRUE;
    case TuiFieldDate:
    case TuiFieldTime:
      F->Segment = (F->Segment + 1) % 3;
      return TRUE;
    default:
      return FALSE;
  }
}

STATIC
BOOLEAN
FieldEvent (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S,
  IN TUI_EVENT   *E
  )
{
  TUI_FIELD  *F;
  CHAR16     Ch;
  BOOLEAN    Plus;
  BOOLEAN    Minus;
  UINT16     Lo;
  UINT16     Hi;
  UINT32     V;

  F = (TUI_FIELD *)W;
  if (E->Type != TuiEvtKey) {
    return FALSE;
  }

  Ch    = (E->Key.Key.ScanCode == SCAN_NULL) ? E->Key.Key.UnicodeChar : 0;
  Plus  = (BOOLEAN)(Ch == L'+' || Ch == L'=');
  Minus = (BOOLEAN)(Ch == L'-' || Ch == L'_');

  if (Ch == CHAR_CARRIAGE_RETURN) {
    if (TuiEmit (S, W, TuiEvtActivate, 0)) {
      return TRUE;
    }

    if ((W->Flags & TUI_WF_DISABLED) != 0) {
      return TRUE;
    }

    return DefaultActivate (S, F);
  }

  if ((W->Flags & TUI_WF_DISABLED) != 0) {
    return (BOOLEAN)(Plus || Minus || Ch == L' ');
  }

  switch (F->Kind) {
    case TuiFieldToggle:
      if (Plus || Minus || (Ch == L' ')) {
        F->Bool = (BOOLEAN) !F->Bool;
        Changed (S, F);
        return TRUE;
      }

      break;
    case TuiFieldChoice:
      if ((Plus || Minus || (Ch == L' ')) && (F->ChoiceCount > 0)) {
        if (Minus) {
          F->ChoiceIndex = (F->ChoiceIndex == 0) ? F->ChoiceCount - 1 : F->ChoiceIndex - 1;
        } else {
          F->ChoiceIndex = (F->ChoiceIndex + 1) % F->ChoiceCount;
        }

        Changed (S, F);
        return TRUE;
      }

      break;
    case TuiFieldNumeric:
      if (Plus || Minus) {
        if (Plus) {
          F->Num = (F->Num > F->Max - F->Step) ? F->Max : F->Num + F->Step;
        } else {
          F->Num = (F->Num < F->Min + F->Step) ? F->Min : F->Num - F->Step;
        }

        Changed (S, F);
        return TRUE;
      }

      break;
    case TuiFieldDate:
    case TuiFieldTime:
      SegRange (F, F->Segment, &Lo, &Hi);
      if (Plus || Minus) {
        if (Plus) {
          F->Date[F->Segment] = (F->Date[F->Segment] >= Hi) ? Lo : F->Date[F->Segment] + 1;
        } else {
          F->Date[F->Segment] = (F->Date[F->Segment] <= Lo) ? Hi : F->Date[F->Segment] - 1;
        }
      } else if ((Ch >= L'0') && (Ch <= L'9')) {
        V = (UINT32)F->Date[F->Segment] * 10 + (Ch - L'0');
        if (V > Hi) {
          V = (UINT32)(Ch - L'0');
        }

        F->Date[F->Segment] = (UINT16)V;
      } else if (Ch == CHAR_TAB) {
        F->Segment = (F->Segment + 1) % 3;
        return TRUE;
      } else {
        break;
      }

      if (F->Kind == TuiFieldDate) {
        // keep the day valid after month/year changes
        Hi = DaysInMonth (F->Date[0], F->Date[1]);
        if (F->Date[2] > Hi) {
          F->Date[2] = Hi;
        }
      }

      Changed (S, F);
      return TRUE;
    default:
      break;
  }

  return FALSE;
}

STATIC
VOID
FieldDestroy (
  IN TUI_WIDGET  *W
  )
{
  TUI_FIELD  *F;

  F = (TUI_FIELD *)W;
  TuiStrArrayFree (F->ChoiceCount, F->Choices);
  if (F->Order != NULL) {
    FreePool (F->Order);
  }

  if (F->Str != NULL) {
    ZeroMem (F->Str, StrSize (F->Str));
    FreePool (F->Str);
  }

  if (F->ValueText != NULL) {
    FreePool (F->ValueText);
  }
}

CONST TUI_WIDGET_CLASS  gTuiFieldClass = {
  "Field", sizeof (TUI_FIELD), FieldMeasure, NULL, FieldPaint, FieldEvent, FieldDestroy
};

TUI_FIELD *
EFIAPI
TuiFieldNew (
  IN TUI_FIELD_KIND  Kind,
  IN CONST CHAR16    *Prompt
  )
{
  TUI_FIELD  *F;

  F = (TUI_FIELD *)TuiWidgetNew (&gTuiFieldClass);
  if (F == NULL) {
    return NULL;
  }

  F->Kind = Kind;
  F->Step = 1;
  TuiSetText (&F->Base, Prompt);
  if ((Kind != TuiFieldLabel) && (Kind != TuiFieldSubtitle)) {
    F->Base.Flags |= TUI_WF_FOCUSABLE;
  }

  return F;
}

TUI_FIELD *
EFIAPI
TuiToggleNew (
  IN CONST CHAR16  *Prompt,
  IN BOOLEAN       Value
  )
{
  TUI_FIELD  *F;

  F = TuiFieldNew (TuiFieldToggle, Prompt);
  if (F != NULL) {
    F->Bool = Value;
  }

  return F;
}

VOID
EFIAPI
TuiFieldSetChoices (
  IN TUI_FIELD     *F,
  IN UINTN         Count,
  IN CONST CHAR16  **Choices
  )
{
  UINTN  I;

  TuiStrArrayFree (F->ChoiceCount, F->Choices);
  if (F->Order != NULL) {
    FreePool (F->Order);
    F->Order = NULL;
  }

  F->ChoiceCount = Count;
  F->Choices     = TuiStrArrayDup (Count, Choices);
  if (F->Kind == TuiFieldOrdered) {
    F->Order = AllocateZeroPool ((Count + 1) * sizeof (UINTN));
    if (F->Order != NULL) {
      for (I = 0; I < Count; I++) {
        F->Order[I] = I;
      }
    }
  }

  if (F->ChoiceIndex >= Count) {
    F->ChoiceIndex = 0;
  }
}

TUI_FIELD *
EFIAPI
TuiChoiceNew (
  IN CONST CHAR16  *Prompt,
  IN UINTN         Count,
  IN CONST CHAR16  **Choices,
  IN UINTN         Index
  )
{
  TUI_FIELD  *F;

  F = TuiFieldNew (TuiFieldChoice, Prompt);
  if (F != NULL) {
    TuiFieldSetChoices (F, Count, Choices);
    F->ChoiceIndex = (Index < Count) ? Index : 0;
  }

  return F;
}

TUI_FIELD *
EFIAPI
TuiNumericNew (
  IN CONST CHAR16  *Prompt,
  IN INT64         Value,
  IN INT64         Min,
  IN INT64         Max,
  IN INT64         Step,
  IN BOOLEAN       Hex
  )
{
  TUI_FIELD  *F;

  F = TuiFieldNew (TuiFieldNumeric, Prompt);
  if (F != NULL) {
    F->Num  = Value;
    F->Min  = Min;
    F->Max  = Max;
    F->Step = (Step > 0) ? Step : 1;
    F->Hex  = Hex;
  }

  return F;
}

VOID
EFIAPI
TuiFieldSetStr (
  IN TUI_FIELD     *F,
  IN CONST CHAR16  *Value
  )
{
  if (F->Str != NULL) {
    ZeroMem (F->Str, StrSize (F->Str));
    FreePool (F->Str);
  }

  F->Str = TuiStrDup ((Value != NULL) ? Value : L"");
}

VOID
EFIAPI
TuiFieldSetValueText (
  IN TUI_FIELD     *F,
  IN CONST CHAR16  *Text OPTIONAL
  )
{
  if (F->ValueText != NULL) {
    FreePool (F->ValueText);
  }

  F->ValueText = TuiStrDup (Text);
}

TUI_FIELD *
EFIAPI
TuiTextNew (
  IN CONST CHAR16  *Prompt,
  IN CONST CHAR16  *Value,
  IN UINTN         MinLen,
  IN UINTN         MaxLen,
  IN BOOLEAN       Password
  )
{
  TUI_FIELD  *F;

  F = TuiFieldNew (Password ? TuiFieldPassword : TuiFieldText, Prompt);
  if (F != NULL) {
    TuiFieldSetStr (F, Value);
    F->MinLen = MinLen;
    F->MaxLen = (MaxLen > 0) ? MaxLen : 64;
  }

  return F;
}

TUI_FIELD *
EFIAPI
TuiOrderedNew (
  IN CONST CHAR16  *Prompt,
  IN UINTN         Count,
  IN CONST CHAR16  **Items
  )
{
  TUI_FIELD  *F;

  F = TuiFieldNew (TuiFieldOrdered, Prompt);
  if (F != NULL) {
    TuiFieldSetChoices (F, Count, Items);
  }

  return F;
}

TUI_FIELD *
EFIAPI
TuiButtonNew (
  IN CONST CHAR16  *Prompt,
  IN BOOLEAN       SubPageArrow
  )
{
  TUI_FIELD  *F;

  F = TuiFieldNew (TuiFieldButton, Prompt);
  if (F != NULL) {
    F->Arrow = SubPageArrow;
  }

  return F;
}

TUI_FIELD *
EFIAPI
TuiDateTimeNew (
  IN CONST CHAR16  *Prompt,
  IN BOOLEAN       IsTime,
  IN UINT16        A,
  IN UINT16        B,
  IN UINT16        C
  )
{
  TUI_FIELD  *F;

  F = TuiFieldNew (IsTime ? TuiFieldTime : TuiFieldDate, Prompt);
  if (F != NULL) {
    F->Date[0] = A;
    F->Date[1] = B;
    F->Date[2] = C;
  }

  return F;
}
