/** @file
  TuiLib widgets: container (row/column/grid), label, tab bar, list, text view, menu.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "TuiInternal.h"

//
// ---------------------------------------------------------------- Container
//
STATIC
VOID
ContainerMeasure (
  IN TUI_WIDGET  *W,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  TUI_CONTAINER  *C;
  TUI_WIDGET     *Ch;
  INT32          Cw;
  INT32          Chh;
  INT32          N;
  INT32          RowH;
  INT32          ColW;

  C   = (TUI_CONTAINER *)W;
  *Pw = 0;
  *Ph = 0;
  N   = 0;
  RowH = 0;
  ColW = 0;
  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    if ((Ch->Flags & TUI_WF_HIDDEN) != 0) {
      continue;
    }

    TuiMeasure (Ch, &Cw, &Chh);
    Cw  = TUI_MAX (Cw, 0);
    Chh = TUI_MAX (Chh, 0);
    if (C->GridCols > 0) {
      ColW = TUI_MAX (ColW, Cw);
      RowH = TUI_MAX (RowH, Chh);
      if (((N + 1) % C->GridCols) == 0) {
        *Ph += RowH + (N >= C->GridCols ? C->Gap : 0);
        RowH = 0;
      }
    } else if (C->Dir == TuiDirColumn) {
      *Pw  = TUI_MAX (*Pw, Cw);
      *Ph += Chh + (N > 0 ? C->Gap : 0);
    } else {
      *Ph  = TUI_MAX (*Ph, Chh);
      *Pw += Cw + (N > 0 ? C->Gap : 0);
    }

    N++;
  }

  if (C->GridCols > 0) {
    *Ph += RowH;
    *Pw  = ColW * C->GridCols + C->Gap * (C->GridCols - 1);
  }
}

STATIC
VOID
ContainerLayout (
  IN TUI_WIDGET  *W
  )
{
  TUI_CONTAINER  *C;
  TUI_RECT       In;
  TUI_RECT       R;
  TUI_WIDGET     *Ch;
  INT32          Fixed;
  INT32          Weights;
  INT32          Cw;
  INT32          Chh;
  INT32          Avail;
  INT32          Pos;
  INT32          Size;
  INT32          N;
  INT32          ColW;
  INT32          RowH;
  INT32          Count;
  INT32          FillLeft;

  C  = (TUI_CONTAINER *)W;
  In = TuiInner (W);

  if (C->GridCols > 0) {
    ColW = (In.W - C->Gap * (C->GridCols - 1)) / C->GridCols;
    Pos  = In.Y;
    N    = 0;
    RowH = 0;
    for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
      if ((Ch->Flags & TUI_WF_HIDDEN) != 0) {
        continue;
      }

      TuiMeasure (Ch, &Cw, &Chh);
      if ((N % C->GridCols) == 0) {
        if (N > 0) {
          Pos += RowH + C->Gap;
        }

        RowH = 0;
      }

      RowH = TUI_MAX (RowH, Chh);
      R.X  = In.X + (N % C->GridCols) * (ColW + C->Gap);
      R.Y  = Pos;
      R.W  = ColW;
      R.H  = Chh;
      TuiLayoutTree (Ch, R);
      N++;
    }

    return;
  }

  // First pass: fixed sizes and total fill weight.
  Fixed   = 0;
  Weights = 0;
  Count   = 0;
  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    if ((Ch->Flags & TUI_WF_HIDDEN) != 0) {
      continue;
    }

    Count++;
    TuiMeasure (Ch, &Cw, &Chh);
    Size = (C->Dir == TuiDirColumn) ? Chh : Cw;
    if (Size == TUI_SIZE_FILL) {
      Weights += TUI_MAX (Ch->Weight, 1);
    } else {
      Fixed += Size;
    }
  }

  Avail    = ((C->Dir == TuiDirColumn) ? In.H : In.W) - Fixed - C->Gap * TUI_MAX (Count - 1, 0);
  Avail    = TUI_MAX (Avail, 0);
  FillLeft = Avail;
  Pos      = (C->Dir == TuiDirColumn) ? In.Y : In.X;
  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    if ((Ch->Flags & TUI_WF_HIDDEN) != 0) {
      continue;
    }

    TuiMeasure (Ch, &Cw, &Chh);
    Size = (C->Dir == TuiDirColumn) ? Chh : Cw;
    if (Size == TUI_SIZE_FILL) {
      Weights -= TUI_MAX (Ch->Weight, 1);
      Size     = (Weights == 0) ? FillLeft : (Avail * TUI_MAX (Ch->Weight, 1)) / TUI_MAX (Weights + TUI_MAX (Ch->Weight, 1), 1);
      if (Weights != 0) {
        // proportional share of the original fill space
        Size = Avail * TUI_MAX (Ch->Weight, 1) / (TUI_MAX (Ch->Weight, 1) + Weights);
        Size = TUI_MIN (Size, FillLeft);
      }

      FillLeft -= Size;
    }

    if (C->Dir == TuiDirColumn) {
      R.X = In.X;
      R.W = In.W;
      R.Y = Pos;
      R.H = TUI_MAX (0, TUI_MIN (Size, In.Y + In.H - Pos));
    } else {
      R.Y = In.Y;
      R.H = In.H;
      R.X = Pos;
      R.W = TUI_MAX (0, TUI_MIN (Size, In.X + In.W - Pos));
    }

    TuiLayoutTree (Ch, R);
    Pos += Size + C->Gap;
  }
}

STATIC
VOID
ContainerPaint (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_WIDGET  *Ch;

  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    TuiPaintTree (Ch, S);
  }
}

CONST TUI_WIDGET_CLASS  gTuiContainerClass = {
  "Container", sizeof (TUI_CONTAINER), ContainerMeasure, ContainerLayout, ContainerPaint, NULL, NULL
};

TUI_WIDGET *
EFIAPI
TuiContainerNew (
  IN TUI_DIRECTION  Dir,
  IN INT32          Gap
  )
{
  TUI_CONTAINER  *C;

  C = (TUI_CONTAINER *)TuiWidgetNew (&gTuiContainerClass);
  if (C != NULL) {
    C->Dir = Dir;
    C->Gap = Gap;
  }

  return &C->Base;
}

TUI_WIDGET *
EFIAPI
TuiGridNew (
  IN INT32  Cols,
  IN INT32  Gap
  )
{
  TUI_CONTAINER  *C;

  C = (TUI_CONTAINER *)TuiContainerNew (TuiDirColumn, Gap);
  if (C != NULL) {
    C->GridCols = TUI_MAX (Cols, 1);
  }

  return &C->Base;
}

//
// -------------------------------------------------------------------- Label
//
STATIC
VOID
LabelMeasure (
  IN TUI_WIDGET  *W,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  *Pw = TuiStrWidth (W->Text);
  *Ph = 1;
}

STATIC
VOID
LabelPaint (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_LABEL  *L;
  UINT8      A;
  UINTN      Starts[64];
  UINTN      Lens[64];
  UINTN      N;
  UINTN      I;
  CHAR16     Save;

  L = (TUI_LABEL *)W;
  A = TuiAttr (S, ((W->Flags & TUI_WF_DISABLED) != 0) ? TuiRoleDim :
                  ((W->Flags & TUI_WF_ERROR) != 0) ? TuiRoleError : L->Role);
  TuiFill (S, W->Rect, L' ', A);
  if (W->Text == NULL) {
    return;
  }

  N = TuiWrap (W->Text, W->Rect.W, Starts, Lens, 64);
  for (I = 0; I < N && I < 64 && (INT32)I < W->Rect.H; I++) {
    Save                          = W->Text[Starts[I] + Lens[I]];
    W->Text[Starts[I] + Lens[I]] = 0;
    TuiPutStr (S, W->Rect.X, W->Rect.Y + (INT32)I, W->Rect.W, &W->Text[Starts[I]], A);
    W->Text[Starts[I] + Lens[I]] = Save;
  }
}

CONST TUI_WIDGET_CLASS  gTuiLabelClass = {
  "Label", sizeof (TUI_LABEL), LabelMeasure, NULL, LabelPaint, NULL, NULL
};

TUI_WIDGET *
EFIAPI
TuiLabelNew (
  IN CONST CHAR16  *Text,
  IN TUI_ROLE      Role
  )
{
  TUI_LABEL  *L;

  L = (TUI_LABEL *)TuiWidgetNew (&gTuiLabelClass);
  if (L != NULL) {
    L->Role = Role;
    TuiSetText (&L->Base, Text);
  }

  return &L->Base;
}

//
// ------------------------------------------------------------------ TabBar
//
STATIC
VOID
TabMeasure (
  IN TUI_WIDGET  *W,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  *Pw = TUI_SIZE_FILL;
  *Ph = 1;
}

STATIC
VOID
TabPaint (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_TABBAR  *T;
  UINTN       I;
  INT32       X;
  INT32       Tw;
  INT32       Need;
  UINT8       A;

  T = (TUI_TABBAR *)W;
  TuiFill (S, W->Rect, L' ', TuiAttr (S, TuiRoleTab));
  // Scroll so that the active tab is visible.
  Need = 0;
  for (I = 0; I <= T->Active && I < T->Count; I++) {
    Need += TuiStrWidth (T->Labels[I]) + 2;
  }

  T->Scroll = (Need > W->Rect.W) ? (Need - W->Rect.W) : 0;
  X         = W->Rect.X + 1 - T->Scroll;
  for (I = 0; I < T->Count; I++) {
    Tw = TuiStrWidth (T->Labels[I]);
    A  = TuiAttr (S, (I == T->Active) ? TuiRoleTabActive : TuiRoleTab);
    if (X + Tw + 2 > W->Rect.X) {
      TUI_RECT  Cell;
      Cell.X = X;
      Cell.Y = W->Rect.Y;
      Cell.W = Tw + 2;
      Cell.H = 1;
      TuiFill (S, Cell, L' ', A);
      TuiPutStr (S, X + 1, W->Rect.Y, Tw, T->Labels[I], A);
    }

    X += Tw + 2;
  }
}

STATIC
BOOLEAN
TabEvent (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S,
  IN TUI_EVENT   *E
  )
{
  TUI_TABBAR  *T;

  T = (TUI_TABBAR *)W;
  if ((E->Type != TuiEvtKey) || (T->Count == 0)) {
    return FALSE;
  }

  if (TuiKeyIs (&E->Key, SCAN_LEFT, 0)) {
    TuiTabBarSetActive (W, (T->Active == 0) ? T->Count - 1 : T->Active - 1);
  } else if (TuiKeyIs (&E->Key, SCAN_RIGHT, 0)) {
    TuiTabBarSetActive (W, (T->Active + 1) % T->Count);
  } else {
    return FALSE;
  }

  TuiEmit (S, W, TuiEvtSelect, (INTN)T->Active);
  return TRUE;
}

STATIC
VOID
TabDestroy (
  IN TUI_WIDGET  *W
  )
{
  TUI_TABBAR  *T;

  T = (TUI_TABBAR *)W;
  TuiStrArrayFree (T->Count, T->Labels);
}

CONST TUI_WIDGET_CLASS  gTuiTabBarClass = {
  "TabBar", sizeof (TUI_TABBAR), TabMeasure, NULL, TabPaint, TabEvent, TabDestroy
};

TUI_WIDGET *
EFIAPI
TuiTabBarNew (
  IN UINTN         Count,
  IN CONST CHAR16  **Labels
  )
{
  TUI_TABBAR  *T;

  T = (TUI_TABBAR *)TuiWidgetNew (&gTuiTabBarClass);
  if (T != NULL) {
    T->Count  = Count;
    T->Labels = TuiStrArrayDup (Count, Labels);
  }

  return &T->Base;
}

VOID
EFIAPI
TuiTabBarSetActive (
  IN TUI_WIDGET  *TabBar,
  IN UINTN       Index
  )
{
  TUI_TABBAR  *T;

  T = (TUI_TABBAR *)TabBar;
  if (Index < T->Count) {
    T->Active = Index;
  }
}

//
// -------------------------------------------------------------------- List
//
STATIC
INT32
RowHeight (
  IN TUI_WIDGET  *Row
  )
{
  INT32  Pw;
  INT32  Ph;

  TuiMeasure (Row, &Pw, &Ph);
  return TUI_MAX (Ph, 1);
}

STATIC
VOID
ListMeasure (
  IN TUI_WIDGET  *W,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  *Pw = TUI_SIZE_FILL;
  *Ph = TUI_SIZE_FILL;
}

STATIC
INT32
RowIndex (
  IN TUI_WIDGET  *List,
  IN TUI_WIDGET  *Row
  )
{
  TUI_WIDGET  *C;
  INT32       I;

  I = 0;
  for (C = List->Child; C != NULL; C = C->Next, I++) {
    if (C == Row) {
      return I;
    }
  }

  return -1;
}

STATIC
VOID
ListLayout (
  IN TUI_WIDGET  *W
  )
{
  TUI_LIST    *L;
  TUI_RECT    In;
  TUI_RECT    R;
  TUI_WIDGET  *C;
  INT32       Y;
  INT32       H;
  INT32       I;
  INT32       SelIdx;
  INT32       SelTop;
  INT32       SelH;
  INT32       Acc;

  L  = (TUI_LIST *)W;
  In = TuiInner (W);
  if (In.W > 2) {
    In.W -= 1;     // scroll indicator column
  }

  // Keep the selected row visible: compute its virtual position.
  SelIdx = (L->Sel != NULL) ? RowIndex (W, L->Sel) : -1;
  if (SelIdx >= 0) {
    if (SelIdx < L->Top) {
      L->Top = SelIdx;
    }

    for ( ; ;) {
      Acc    = 0;
      SelTop = -1;
      SelH   = 1;
      I      = 0;
      for (C = W->Child; C != NULL; C = C->Next, I++) {
        if ((C->Flags & TUI_WF_HIDDEN) != 0 || I < L->Top) {
          continue;
        }

        if (C == L->Sel) {
          SelTop = Acc;
          SelH   = RowHeight (C);
          break;
        }

        Acc += RowHeight (C);
      }

      if ((SelTop < 0) || (SelTop + SelH <= In.H) || (L->Top >= SelIdx)) {
        break;
      }

      L->Top++;
    }
  }

  // Lay out visible rows; hide rows outside the viewport by giving them H=0.
  Y = In.Y;
  I = 0;
  for (C = W->Child; C != NULL; C = C->Next, I++) {
    R.X = In.X;
    R.W = In.W;
    if (((C->Flags & TUI_WF_HIDDEN) != 0) || (I < L->Top) || (Y >= In.Y + In.H)) {
      R.Y = In.Y;
      R.H = 0;
      TuiLayoutTree (C, R);
      continue;
    }

    H   = RowHeight (C);
    R.Y = Y;
    R.H = TUI_MIN (H, In.Y + In.H - Y);
    TuiLayoutTree (C, R);
    Y += H;
  }
}

STATIC
VOID
ListPaint (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_LIST    *L;
  TUI_RECT    In;
  TUI_RECT    Clip;
  TUI_WIDGET  *C;
  BOOLEAN     More;
  INT32       I;

  L  = (TUI_LIST *)W;
  In = TuiInner (W);
  TuiFill (S, In, L' ', TuiAttr (S, TuiRoleNormal));
  Clip    = In;
  S->Clip = Clip;
  More    = FALSE;
  I       = 0;
  for (C = W->Child; C != NULL; C = C->Next, I++) {
    if (C->Rect.H > 0) {
      TuiPaintTree (C, S);
      if (C->Rect.Y + RowHeight (C) > In.Y + In.H) {
        More = TRUE;
      }
    } else if ((I >= L->Top) && ((C->Flags & TUI_WF_HIDDEN) == 0)) {
      More = TRUE;
    }
  }

  S->Clip.X = 0;
  S->Clip.Y = 0;
  S->Clip.W = S->Cols;
  S->Clip.H = S->Rows;
  if (In.W > 2) {
    if (L->Top > 0) {
      TuiPutStr (S, In.X + In.W - 1, In.Y, 1, L"\x25B2", TuiAttr (S, TuiRoleNormal));
    }

    if (More) {
      TuiPutStr (S, In.X + In.W - 1, In.Y + In.H - 1, 1, L"\x25BC", TuiAttr (S, TuiRoleNormal));
    }
  }
}

STATIC
TUI_WIDGET *
ListStep (
  IN TUI_WIDGET  *W,
  IN TUI_WIDGET  *From,
  IN INT32       Dir,
  IN INT32       Count
  )
{
  TUI_WIDGET  *C;
  TUI_WIDGET  *Best;
  TUI_WIDGET  *Prev;
  INT32       Moved;

  Best  = From;
  Moved = 0;
  if (Dir > 0) {
    C = (From != NULL) ? From->Next : W->Child;
    for ( ; C != NULL && Moved < Count; C = C->Next) {
      if (TuiIsFocusable (C)) {
        Best = C;
        Moved++;
      }
    }
  } else {
    while (Moved < Count) {
      Prev = NULL;
      for (C = W->Child; C != NULL && C != Best; C = C->Next) {
        if (TuiIsFocusable (C)) {
          Prev = C;
        }
      }

      if (Prev == NULL) {
        break;
      }

      Best = Prev;
      Moved++;
    }
  }

  return Best;
}

STATIC
BOOLEAN
ListEvent (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S,
  IN TUI_EVENT   *E
  )
{
  TUI_LIST    *L;
  TUI_WIDGET  *N;
  INT32       Page;
  UINT16      Sc;

  L = (TUI_LIST *)W;
  if (E->Type != TuiEvtKey) {
    return FALSE;
  }

  Sc   = E->Key.Key.ScanCode;
  Page = TUI_MAX (TuiInner (W).H - 1, 1);
  N    = L->Sel;
  if (Sc == SCAN_UP) {
    N = ListStep (W, L->Sel, -1, 1);
  } else if (Sc == SCAN_DOWN) {
    N = ListStep (W, L->Sel, 1, 1);
  } else if (Sc == SCAN_PAGE_UP) {
    N = ListStep (W, L->Sel, -1, Page);
  } else if (Sc == SCAN_PAGE_DOWN) {
    N = ListStep (W, L->Sel, 1, Page);
  } else if (Sc == SCAN_HOME) {
    N = ListStep (W, NULL, 1, 1);
  } else if (Sc == SCAN_END) {
    N = ListStep (W, NULL, 1, 0x7FFFFFFF);
  } else {
    return FALSE;
  }

  if ((N != NULL) && (N != L->Sel)) {
    TuiListSelect (S, W, N);
  } else if ((Sc == SCAN_UP) && (L->Top > 0)) {
    L->Top--;        // scroll over leading non-focusable rows
  } else if ((Sc == SCAN_HOME)) {
    L->Top = 0;
  }

  return TRUE;
}

CONST TUI_WIDGET_CLASS  gTuiListClass = {
  "List", sizeof (TUI_LIST), ListMeasure, ListLayout, ListPaint, ListEvent, NULL
};

TUI_WIDGET *
EFIAPI
TuiListNew (
  VOID
  )
{
  return TuiWidgetNew (&gTuiListClass);
}

VOID
EFIAPI
TuiListSelect (
  IN TUI_SCREEN  *S,
  IN TUI_WIDGET  *List,
  IN TUI_WIDGET  *Row OPTIONAL
  )
{
  TUI_LIST  *L;

  L = (TUI_LIST *)List;
  if (Row == NULL) {
    Row = ListStep (List, NULL, 1, 1);
  }

  L->Sel = Row;
  if (Row == NULL) {
    L->Top = 0;
    if (S != NULL) {
      TuiSetFocus (S, List);
    }

    return;
  }

  if (S != NULL) {
    TuiSetFocus (S, Row);
    TuiEmit (S, List, TuiEvtSelect, RowIndex (List, Row));
  }
}

//
// ---------------------------------------------------------------- TextView
//
STATIC
VOID
TextViewMeasure (
  IN TUI_WIDGET  *W,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  *Pw = TUI_SIZE_FILL;
  *Ph = TUI_SIZE_FILL;
}

STATIC
VOID
TextViewPaint (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_TEXTVIEW  *T;
  TUI_RECT      In;
  UINT8         A;
  UINTN         *Starts;
  UINTN         *Lens;
  UINTN         N;
  UINTN         I;
  CHAR16        Save;

  T  = (TUI_TEXTVIEW *)W;
  In = TuiInner (W);
  A  = TuiAttr (S, T->Role);
  TuiFill (S, In, L' ', A);
  if ((W->Text == NULL) || (In.W <= 0)) {
    return;
  }

  N      = TuiWrap (W->Text, In.W, NULL, NULL, 0);
  Starts = AllocatePool ((N + 1) * sizeof (UINTN));
  Lens   = AllocatePool ((N + 1) * sizeof (UINTN));
  if ((Starts == NULL) || (Lens == NULL)) {
    goto Done;
  }

  TuiWrap (W->Text, In.W, Starts, Lens, N);
  if (T->Top > (INT32)N - 1) {
    T->Top = TUI_MAX ((INT32)N - 1, 0);
  }

  for (I = (UINTN)T->Top; I < N && (INT32)(I - T->Top) < In.H; I++) {
    Save                          = W->Text[Starts[I] + Lens[I]];
    W->Text[Starts[I] + Lens[I]] = 0;
    TuiPutStr (S, In.X, In.Y + (INT32)(I - T->Top), In.W, &W->Text[Starts[I]], A);
    W->Text[Starts[I] + Lens[I]] = Save;
  }

Done:
  if (Starts != NULL) {
    FreePool (Starts);
  }

  if (Lens != NULL) {
    FreePool (Lens);
  }
}

CONST TUI_WIDGET_CLASS  gTuiTextViewClass = {
  "TextView", sizeof (TUI_TEXTVIEW), TextViewMeasure, NULL, TextViewPaint, NULL, NULL
};

TUI_WIDGET *
EFIAPI
TuiTextViewNew (
  IN TUI_ROLE  Role
  )
{
  TUI_TEXTVIEW  *T;

  T = (TUI_TEXTVIEW *)TuiWidgetNew (&gTuiTextViewClass);
  if (T != NULL) {
    T->Role = Role;
  }

  return &T->Base;
}

//
// -------------------------------------------------------------------- Menu
//
STATIC
VOID
MenuMeasure (
  IN TUI_WIDGET  *W,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  TUI_MENU  *M;
  UINTN     I;

  M   = (TUI_MENU *)W;
  *Pw = 0;
  for (I = 0; I < M->Count; I++) {
    *Pw = TUI_MAX (*Pw, TuiStrWidth (M->Items[I]) + 2);
  }

  *Ph = (INT32)M->Count;
}

STATIC
VOID
MenuPaint (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_MENU  *M;
  TUI_RECT  In;
  TUI_RECT  Row;
  UINTN     I;
  UINT8     A;
  BOOLEAN   Focused;

  M       = (TUI_MENU *)W;
  In      = TuiInner (W);
  Focused = (BOOLEAN)(S->Focus == W);
  TuiFill (S, In, L' ', TuiAttr (S, TuiRoleNormal));
  if (M->Sel < (UINTN)M->Top) {
    M->Top = (INT32)M->Sel;
  }

  if ((INT32)M->Sel >= M->Top + In.H) {
    M->Top = (INT32)M->Sel - In.H + 1;
  }

  for (I = (UINTN)M->Top; I < M->Count && (INT32)(I - M->Top) < In.H; I++) {
    A     = TuiAttr (S, (I == M->Sel && Focused) ? TuiRoleFocus : TuiRoleNormal);
    Row.X = In.X;
    Row.Y = In.Y + (INT32)(I - M->Top);
    Row.W = In.W;
    Row.H = 1;
    TuiFill (S, Row, L' ', A);
    TuiPutStr (S, In.X + 1, Row.Y, In.W - 2, M->Items[I], A);
  }
}

STATIC
BOOLEAN
MenuEvent (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S,
  IN TUI_EVENT   *E
  )
{
  TUI_MENU  *M;
  UINTN     Old;
  INT32     Page;
  UINT16    Sc;

  M = (TUI_MENU *)W;
  if ((E->Type != TuiEvtKey) || (M->Count == 0)) {
    return FALSE;
  }

  Old  = M->Sel;
  Sc   = E->Key.Key.ScanCode;
  Page = TUI_MAX (TuiInner (W).H - 1, 1);
  if (Sc == SCAN_UP) {
    M->Sel = (M->Sel == 0) ? M->Count - 1 : M->Sel - 1;
  } else if (Sc == SCAN_DOWN) {
    M->Sel = (M->Sel + 1) % M->Count;
  } else if (Sc == SCAN_PAGE_UP) {
    M->Sel = (M->Sel > (UINTN)Page) ? M->Sel - Page : 0;
  } else if (Sc == SCAN_PAGE_DOWN) {
    M->Sel = TUI_MIN (M->Sel + Page, M->Count - 1);
  } else if (Sc == SCAN_HOME) {
    M->Sel = 0;
  } else if (Sc == SCAN_END) {
    M->Sel = M->Count - 1;
  } else if (TuiKeyIs (&E->Key, SCAN_NULL, CHAR_CARRIAGE_RETURN)) {
    TuiEmit (S, W, TuiEvtActivate, (INTN)M->Sel);
    return TRUE;
  } else {
    return FALSE;
  }

  if (Old != M->Sel) {
    TuiEmit (S, W, TuiEvtSelect, (INTN)M->Sel);
  }

  return TRUE;
}

STATIC
VOID
MenuDestroy (
  IN TUI_WIDGET  *W
  )
{
  TUI_MENU  *M;

  M = (TUI_MENU *)W;
  TuiStrArrayFree (M->Count, M->Items);
}

CONST TUI_WIDGET_CLASS  gTuiMenuClass = {
  "Menu", sizeof (TUI_MENU), MenuMeasure, NULL, MenuPaint, MenuEvent, MenuDestroy
};

TUI_WIDGET *
EFIAPI
TuiMenuNew (
  IN UINTN         Count,
  IN CONST CHAR16  **Items,
  IN UINTN         Sel
  )
{
  TUI_MENU  *M;

  M = (TUI_MENU *)TuiWidgetNew (&gTuiMenuClass);
  if (M != NULL) {
    M->Count       = Count;
    M->Items       = TuiStrArrayDup (Count, Items);
    M->Sel         = (Sel < Count) ? Sel : 0;
    M->Base.Flags |= TUI_WF_FOCUSABLE;
  }

  return &M->Base;
}
