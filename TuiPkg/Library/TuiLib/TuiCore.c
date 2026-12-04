/** @file
  TuiLib core: widget tree, layout, painting, focus, event dispatch, run loop.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "TuiInternal.h"

CHAR16 *
TuiStrDup (
  IN CONST CHAR16  *S
  )
{
  if (S == NULL) {
    return NULL;
  }

  return AllocateCopyPool (StrSize (S), S);
}

CHAR16 **
TuiStrArrayDup (
  IN UINTN         Count,
  IN CONST CHAR16  **Src
  )
{
  CHAR16  **A;
  UINTN   I;

  A = AllocateZeroPool ((Count + 1) * sizeof (CHAR16 *));
  if (A == NULL) {
    return NULL;
  }

  for (I = 0; I < Count; I++) {
    A[I] = TuiStrDup (Src[I] != NULL ? Src[I] : L"");
  }

  return A;
}

VOID
TuiStrArrayFree (
  IN UINTN   Count,
  IN CHAR16  **Arr
  )
{
  UINTN  I;

  if (Arr == NULL) {
    return;
  }

  for (I = 0; I < Count; I++) {
    if (Arr[I] != NULL) {
      FreePool (Arr[I]);
    }
  }

  FreePool (Arr);
}

TUI_WIDGET *
EFIAPI
TuiWidgetNew (
  IN CONST TUI_WIDGET_CLASS  *Class
  )
{
  TUI_WIDGET  *W;

  W = AllocateZeroPool (TUI_MAX (Class->Size, sizeof (TUI_WIDGET)));
  if (W != NULL) {
    W->Class  = Class;
    W->Weight = 1;
  }

  return W;
}

VOID
EFIAPI
TuiWidgetFree (
  IN TUI_WIDGET  *W
  )
{
  if (W == NULL) {
    return;
  }

  TuiRemoveChildren (W);
  if (W->Class->Destroy != NULL) {
    W->Class->Destroy (W);
  }

  if (W->Text != NULL) {
    FreePool (W->Text);
  }

  if (W->Help != NULL) {
    FreePool (W->Help);
  }

  if (W->Title != NULL) {
    FreePool (W->Title);
  }

  FreePool (W);
}

VOID
EFIAPI
TuiAppend (
  IN TUI_WIDGET  *Parent,
  IN TUI_WIDGET  *Child
  )
{
  TUI_WIDGET  **Link;

  if ((Parent == NULL) || (Child == NULL)) {
    return;
  }

  Child->Parent = Parent;
  Child->Next   = NULL;
  for (Link = &Parent->Child; *Link != NULL; Link = &(*Link)->Next) {
  }

  *Link = Child;
}

VOID
EFIAPI
TuiRemoveChildren (
  IN TUI_WIDGET  *Parent
  )
{
  TUI_WIDGET  *C;
  TUI_WIDGET  *N;

  for (C = Parent->Child; C != NULL; C = N) {
    N         = C->Next;
    C->Parent = NULL;
    TuiWidgetFree (C);
  }

  Parent->Child = NULL;
}

VOID
EFIAPI
TuiSetText (
  IN TUI_WIDGET    *W,
  IN CONST CHAR16  *Text
  )
{
  if (W->Text != NULL) {
    FreePool (W->Text);
  }

  W->Text = TuiStrDup (Text);
}

VOID
EFIAPI
TuiSetHelp (
  IN TUI_WIDGET    *W,
  IN CONST CHAR16  *Help OPTIONAL
  )
{
  if (W->Help != NULL) {
    FreePool (W->Help);
  }

  W->Help = TuiStrDup (Help);
}

VOID
EFIAPI
TuiSetTitle (
  IN TUI_WIDGET    *W,
  IN CONST CHAR16  *Title OPTIONAL
  )
{
  if (W->Title != NULL) {
    FreePool (W->Title);
  }

  W->Title = TuiStrDup (Title);
}

VOID
EFIAPI
TuiSetHandler (
  IN TUI_WIDGET   *W,
  IN TUI_HANDLER  Handler,
  IN VOID         *Context
  )
{
  W->Handler = Handler;
  W->Context = Context;
}

VOID
EFIAPI
TuiSetFlag (
  IN TUI_WIDGET  *W,
  IN UINT32      Flag,
  IN BOOLEAN     On
  )
{
  if (On) {
    W->Flags |= Flag;
  } else {
    W->Flags &= ~Flag;
  }
}

TUI_RECT
TuiInner (
  IN TUI_WIDGET  *W
  )
{
  TUI_RECT  R;

  R = W->Rect;
  if ((W->Flags & TUI_WF_FRAME) != 0) {
    R.X++;
    R.Y++;
    R.W = TUI_MAX (0, R.W - 2);
    R.H = TUI_MAX (0, R.H - 2);
  }

  return R;
}

VOID
EFIAPI
TuiMeasure (
  IN  TUI_WIDGET  *W,
  OUT INT32       *PrefW,
  OUT INT32       *PrefH
  )
{
  INT32  Mw;
  INT32  Mh;

  Mw = 1;
  Mh = 1;
  if (W->Class->Measure != NULL) {
    W->Class->Measure (W, &Mw, &Mh);
  }

  if ((W->Flags & TUI_WF_FRAME) != 0) {
    Mw += 2;
    Mh += 2;
  }

  *PrefW = (W->PrefW != 0) ? W->PrefW : Mw;
  *PrefH = (W->PrefH != 0) ? W->PrefH : Mh;
}

VOID
EFIAPI
TuiLayoutTree (
  IN TUI_WIDGET  *W,
  IN TUI_RECT    R
  )
{
  W->Rect = R;
  if (W->Class->Layout != NULL) {
    W->Class->Layout (W);
  }
}

VOID
EFIAPI
TuiPaintTree (
  IN TUI_WIDGET  *W,
  IN TUI_SCREEN  *S
  )
{
  TUI_RECT  Saved;

  if ((W == NULL) || ((W->Flags & TUI_WF_HIDDEN) != 0)) {
    return;
  }

  Saved = S->Clip;
  if ((W->Flags & TUI_WF_FRAME) != 0) {
    TuiFrame (S, W->Rect, TuiAttr (S, TuiRoleBorder), W->Title);
  }

  if (W->Class->Paint != NULL) {
    W->Class->Paint (W, S);
  }

  S->Clip = Saved;
}

BOOLEAN
EFIAPI
TuiIsFocusable (
  IN TUI_WIDGET  *W
  )
{
  TUI_WIDGET  *P;

  if ((W == NULL) || ((W->Flags & TUI_WF_FOCUSABLE) == 0)) {
    return FALSE;
  }

  for (P = W; P != NULL; P = P->Parent) {
    if ((P->Flags & TUI_WF_HIDDEN) != 0) {
      return FALSE;
    }
  }

  return TRUE;
}

STATIC
BOOLEAN
CallHandler (
  IN TUI_WIDGET  *W,
  IN TUI_EVENT   *E
  )
{
  if (W->Handler != NULL) {
    return W->Handler (W, E, W->Context);
  }

  return FALSE;
}

VOID
EFIAPI
TuiSetFocus (
  IN TUI_SCREEN  *S,
  IN TUI_WIDGET  *W
  )
{
  TUI_EVENT   E;
  TUI_WIDGET  *P;

  if (S->Focus == W) {
    return;
  }

  ZeroMem (&E, sizeof (E));
  if (S->Focus != NULL) {
    E.Type   = TuiEvtBlur;
    E.Source = S->Focus;
    CallHandler (S->Focus, &E);
  }

  S->Focus = W;
  if (W != NULL) {
    // Lists keep track of their selected row.
    for (P = W->Parent; P != NULL; P = P->Parent) {
      if (P->Class == &gTuiListClass) {
        ((TUI_LIST *)P)->Sel = W;
        break;
      }
    }

    E.Type   = TuiEvtFocus;
    E.Source = W;
    for (P = W; P != NULL; P = P->Parent) {
      if (CallHandler (P, &E)) {
        break;
      }
    }
  }
}

BOOLEAN
EFIAPI
TuiDispatch (
  IN TUI_SCREEN  *S,
  IN TUI_WIDGET  *W,
  IN TUI_EVENT   *E
  )
{
  TUI_WIDGET  *P;

  for (P = W; P != NULL; P = P->Parent) {
    if ((P->Class->Event != NULL) && P->Class->Event (P, S, E)) {
      return TRUE;
    }

    if (CallHandler (P, E)) {
      return TRUE;
    }

    if ((P->Flags & TUI_WF_MODAL) != 0) {
      break;
    }
  }

  return FALSE;
}

BOOLEAN
EFIAPI
TuiEmit (
  IN TUI_SCREEN      *S,
  IN TUI_WIDGET      *W,
  IN TUI_EVENT_TYPE  Type,
  IN INTN            Index
  )
{
  TUI_EVENT   E;
  TUI_WIDGET  *P;

  ZeroMem (&E, sizeof (E));
  E.Type   = Type;
  E.Source = W;
  E.Index  = Index;
  for (P = W; P != NULL; P = P->Parent) {
    if (CallHandler (P, &E)) {
      return TRUE;
    }
  }

  return FALSE;
}

VOID
TuiPaintBase (
  IN TUI_SCREEN  *S
  )
{
  TUI_RECT  Full;

  Full.X  = 0;
  Full.Y  = 0;
  Full.W  = S->Cols;
  Full.H  = S->Rows;
  S->Clip = Full;
  TuiFill (S, Full, L' ', TuiAttr (S, TuiRoleNormal));
  if (S->Root != NULL) {
    TuiLayoutTree (S->Root, Full);
    TuiPaintTree (S->Root, S);
  }

  S->Clip = Full;
}

VOID
EFIAPI
TuiRefresh (
  IN TUI_SCREEN  *S
  )
{
  TuiPaintBase (S);
  TuiFlush (S);
}

STATIC
TUI_WIDGET *
FirstFocusable (
  IN TUI_WIDGET  *W
  )
{
  TUI_WIDGET  *C;
  TUI_WIDGET  *F;

  if (W == NULL) {
    return NULL;
  }

  if (TuiIsFocusable (W)) {
    return W;
  }

  for (C = W->Child; C != NULL; C = C->Next) {
    F = FirstFocusable (C);
    if (F != NULL) {
      return F;
    }
  }

  return NULL;
}

UINTN
EFIAPI
TuiRun (
  IN TUI_SCREEN  *S,
  IN UINTN       TimerMs
  )
{
  EFI_STATUS    Status;
  EFI_KEY_DATA  Key;
  TUI_EVENT     E;
  TUI_WIDGET    *Target;

  S->Quit = FALSE;
  if ((S->Focus == NULL) && (S->Root != NULL)) {
    TuiSetFocus (S, FirstFocusable (S->Root));
  }

  while (!S->Quit) {
    TuiRefresh (S);
    Status = TuiReadKey (S, &Key, TimerMs);
    ZeroMem (&E, sizeof (E));
    if (Status == EFI_TIMEOUT) {
      E.Type = TuiEvtTimer;
      if (S->Root != NULL) {
        TuiDispatch (S, S->Root, &E);
      }

      continue;
    }

    if (EFI_ERROR (Status)) {
      break;
    }

    E.Type = TuiEvtKey;
    CopyMem (&E.Key, &Key, sizeof (Key));
    Target = (S->Focus != NULL) ? S->Focus : S->Root;
    if ((Target != NULL) && !TuiDispatch (S, Target, &E)) {
      if (TuiKeyIs (&Key, SCAN_ESC, 0)) {
        TuiEmit (S, S->Root, TuiEvtCancel, 0);
      }
    }
  }

  return S->ExitCode;
}
