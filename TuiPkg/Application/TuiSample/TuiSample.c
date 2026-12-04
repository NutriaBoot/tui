/** @file
  TuiSample - standalone demo of TuiLib: tabs, settings list, help panel,
  every field kind and the built-in dialogs, operated with the keyboard only.

  On exit it prints the final values, which the QEMU acceptance test checks.

  Copyright (c) 2026, edk2-tui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/TuiLib.h>
#include <Library/UefiLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/PrintLib.h>
#include <Library/BaseLib.h>

typedef struct {
  TUI_SCREEN    Screen;
  TUI_WIDGET    *Tabs;
  TUI_WIDGET    *Lists[4];
  TUI_WIDGET    *Help;
  TUI_FIELD     *Toggle;
  TUI_FIELD     *Choice;
  TUI_FIELD     *Number;
  TUI_FIELD     *Text;
  TUI_FIELD     *Password;
  TUI_FIELD     *Order;
  TUI_FIELD     *Date;
  TUI_FIELD     *Time;
  TUI_FIELD     *Hidden;
  UINTN         Activations;
  BOOLEAN       Saved;
} SAMPLE;

STATIC SAMPLE  mS;

STATIC CONST CHAR16  *mTabNames[]  = { L"Main", L"Advanced", L"Boot", L"Exit" };
STATIC CONST CHAR16  *mChoices[]   = { L"Auto", L"Enabled", L"Disabled", L"Custom" };
STATIC CONST CHAR16  *mBootItems[] = { L"UEFI Shell", L"Hard Disk", L"Network", L"USB" };

STATIC
VOID
ShowTab (
  IN UINTN  Index
  )
{
  UINTN  I;

  for (I = 0; I < 4; I++) {
    TuiSetFlag (mS.Lists[I], TUI_WF_HIDDEN, (BOOLEAN)(I != Index));
  }

  TuiTabBarSetActive (mS.Tabs, Index);
  TuiListSelect (&mS.Screen, mS.Lists[Index], ((TUI_LIST *)mS.Lists[Index])->Sel);
}

STATIC
BOOLEAN
EFIAPI
OnEvent (
  IN TUI_WIDGET  *W,
  IN TUI_EVENT   *E,
  IN VOID        *Ctx
  )
{
  TUI_SCREEN  *S;
  TUI_TABBAR  *T;

  S = &mS.Screen;
  T = (TUI_TABBAR *)mS.Tabs;
  switch (E->Type) {
    case TuiEvtFocus:
      TuiSetText (mS.Help, (E->Source->Help != NULL) ? E->Source->Help : L"");
      return TRUE;

    case TuiEvtChange:
      if (E->Source == &mS.Toggle->Base) {
        // Dependent item: shown only while the toggle is on (like suppressif).
        TuiSetFlag (&mS.Hidden->Base, TUI_WF_HIDDEN, (BOOLEAN) !mS.Toggle->Bool);
      }

      return TRUE;

    case TuiEvtActivate:
      if (E->Source->Tag == 1) {
        mS.Activations++;
        TuiMessageBox (S, L"Information", L"Action executed.", TuiMsgOk);
        return TRUE;
      }

      if (E->Source->Tag == 2) {
        if (TuiMessageBox (S, L"Save & Exit", L"Save configuration and exit?", TuiMsgYesNo) == 0) {
          mS.Saved = TRUE;
          S->Quit  = TRUE;
        }

        return TRUE;
      }

      if (E->Source->Tag == 3) {
        if (TuiMessageBox (S, L"Exit", L"Discard changes and exit?", TuiMsgYesNo) == 0) {
          S->Quit = TRUE;
        }

        return TRUE;
      }

      return FALSE;

    case TuiEvtKey:
      // Global keys reach the root when no widget consumed them.
      if (TuiKeyIs (&E->Key, SCAN_LEFT, 0) || TuiKeyIs (&E->Key, SCAN_RIGHT, 0)) {
        ShowTab ((E->Key.Key.ScanCode == SCAN_LEFT) ? (T->Active + T->Count - 1) % T->Count : (T->Active + 1) % T->Count);
        return TRUE;
      }

      if (TuiKeyIs (&E->Key, SCAN_F1, 0)) {
        TuiMessageBox (S, L"General Help", L"Left/Right: select tab  Up/Down: select item  Enter: change  +/-: change value  F9: defaults  F10: save & exit  Esc: exit", TuiMsgOk);
        return TRUE;
      }

      if (TuiKeyIs (&E->Key, SCAN_F9, 0)) {
        if (TuiMessageBox (S, L"Load Defaults", L"Load optimized defaults?", TuiMsgYesNo) == 0) {
          mS.Toggle->Bool        = TRUE;
          mS.Choice->ChoiceIndex = 0;
          mS.Number->Num         = 100;
          TuiSetFlag (&mS.Hidden->Base, TUI_WF_HIDDEN, FALSE);
        }

        return TRUE;
      }

      if (TuiKeyIs (&E->Key, SCAN_F10, 0)) {
        if (TuiMessageBox (S, L"Save & Exit", L"Save configuration and exit?", TuiMsgYesNo) == 0) {
          mS.Saved = TRUE;
          S->Quit  = TRUE;
        }

        return TRUE;
      }

      return FALSE;

    case TuiEvtCancel:
      if (TuiMessageBox (S, L"Exit", L"Discard changes and exit?", TuiMsgYesNo) == 0) {
        S->Quit = TRUE;
      }

      return TRUE;

    default:
      return FALSE;
  }
}

STATIC
VOID
Add (
  IN TUI_WIDGET    *List,
  IN TUI_FIELD     *F,
  IN CONST CHAR16  *Help
  )
{
  TuiSetHelp (&F->Base, Help);
  TuiAppend (List, &F->Base);
}

EFI_STATUS
EFIAPI
TuiSampleMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  TUI_WIDGET  *Root;
  TUI_WIDGET  *Body;
  TUI_WIDGET  *Title;
  TUI_WIDGET  *Status1;
  TUI_FIELD   *F;
  UINTN       I;

  ZeroMem (&mS, sizeof (mS));
  Status = TuiScreenInit (&mS.Screen, 0, 0);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Root = TuiContainerNew (TuiDirColumn, 0);
  TuiSetHandler (Root, OnEvent, NULL);
  Title = TuiLabelNew (L"TuiPkg Sample Setup Utility", TuiRoleTitle);
  TuiAppend (Root, Title);
  mS.Tabs = TuiTabBarNew (4, mTabNames);
  TuiAppend (Root, mS.Tabs);

  Body        = TuiContainerNew (TuiDirRow, 0);
  Body->PrefH = TUI_SIZE_FILL;
  TuiAppend (Root, Body);
  for (I = 0; I < 4; I++) {
    mS.Lists[I]         = TuiListNew ();
    mS.Lists[I]->PrefW  = TUI_SIZE_FILL;
    mS.Lists[I]->Weight = 2;
    mS.Lists[I]->Flags |= TUI_WF_FRAME;
    TuiAppend (Body, mS.Lists[I]);
  }

  mS.Help         = TuiTextViewNew (TuiRolePanel);
  mS.Help->PrefW  = TUI_SIZE_FILL;
  mS.Help->Flags |= TUI_WF_FRAME;
  TuiSetText (mS.Help, L"");
  TuiAppend (Body, mS.Help);

  Status1 = TuiLabelNew (L"\x2190\x2192:Tab  \x2191\x2193:Item  Enter:Select  +/-:Change  F1:Help  F9:Defaults  F10:Save&Exit  ESC:Exit", TuiRoleStatus);
  TuiAppend (Root, Status1);

  // Main
  Add (mS.Lists[0], TuiFieldNew (TuiFieldSubtitle, L"System Information"), NULL);
  F = TuiButtonNew (L"Firmware Version", FALSE);
  TuiFieldSetValueText (F, L"TuiSample 0.1");
  Add (mS.Lists[0], F, L"Read-only information row.");
  mS.Date = TuiDateTimeNew (L"System Date", FALSE, 2026, 12, 5);
  Add (mS.Lists[0], mS.Date, L"Enter/Tab: next field  +/-: change  0-9: type");
  mS.Time = TuiDateTimeNew (L"System Time", TRUE, 12, 34, 56);
  Add (mS.Lists[0], mS.Time, L"Enter/Tab: next field  +/-: change  0-9: type");
  mS.Text = TuiTextNew (L"Asset Tag", L"ABC", 0, 16, FALSE);
  Add (mS.Lists[0], mS.Text, L"Free text, up to 16 characters.");

  // Advanced
  Add (mS.Lists[1], TuiFieldNew (TuiFieldSubtitle, L"CPU Configuration"), NULL);
  mS.Toggle = TuiToggleNew (L"Feature Toggle", TRUE);
  TuiFieldSetValueText (mS.Toggle, NULL);
  Add (mS.Lists[1], mS.Toggle, L"Space, Enter or +/- toggles. Hides 'Dependent Option' when off.");
  mS.Hidden = TuiNumericNew (L"Dependent Option", 3, 1, 9, 1, FALSE);
  Add (mS.Lists[1], mS.Hidden, L"Visible only while the toggle is on.");
  mS.Choice = TuiChoiceNew (L"Mode", 4, mChoices, 0);
  Add (mS.Lists[1], mS.Choice, L"Enter opens a list. +/- cycles.");
  mS.Number = TuiNumericNew (L"Limit (MHz)", 100, 0, 5000, 100, FALSE);
  Add (mS.Lists[1], mS.Number, L"+/- by 100, Enter to type a value 0-5000.");
  F = TuiChoiceNew (L"Locked Setting", 4, mChoices, 2);
  F->Base.Flags |= TUI_WF_DISABLED;
  Add (mS.Lists[1], F, L"Grayed out: cannot be changed.");
  F = TuiButtonNew (L"Run Action", FALSE);
  F->Base.Tag = 1;
  Add (mS.Lists[1], F, L"Executes an action.");
  for (I = 0; I < 20; I++) {
    CHAR16  Name[32];
    UnicodeSPrint (Name, sizeof (Name), L"Filler Option %d", I + 1);
    F = TuiToggleNew (Name, (BOOLEAN)(I & 1));
    Add (mS.Lists[1], F, L"Scrolling test row.");
  }

  // Boot
  Add (mS.Lists[2], TuiFieldNew (TuiFieldSubtitle, L"Boot Configuration"), NULL);
  mS.Order = TuiOrderedNew (L"Boot Order", 4, mBootItems);
  Add (mS.Lists[2], mS.Order, L"Enter opens the list; +/- moves the selected entry.");
  mS.Password = TuiTextNew (L"Administrator Password", L"", 3, 20, TRUE);
  Add (mS.Lists[2], mS.Password, L"3-20 characters, shown masked.");

  // Exit
  F = TuiButtonNew (L"Save Changes and Exit", FALSE);
  F->Base.Tag = 2;
  Add (mS.Lists[3], F, L"Save and leave.");
  F = TuiButtonNew (L"Discard Changes and Exit", FALSE);
  F->Base.Tag = 3;
  Add (mS.Lists[3], F, L"Leave without saving.");

  mS.Screen.Root = Root;
  ShowTab (0);
  TuiRun (&mS.Screen, 0);
  TuiScreenFini (&mS.Screen);

  Print (L"TUISAMPLE RESULT saved=%d toggle=%d choice=%d number=%ld text=%s pwlen=%d order=%d%d%d%d date=%04d%02d%02d time=%02d%02d%02d act=%d dep=%d\n",
    mS.Saved, mS.Toggle->Bool, mS.Choice->ChoiceIndex, mS.Number->Num, mS.Text->Str,
    StrLen (mS.Password->Str), mS.Order->Order[0], mS.Order->Order[1], mS.Order->Order[2], mS.Order->Order[3],
    mS.Date->Date[0], mS.Date->Date[1], mS.Date->Date[2], mS.Time->Date[0], mS.Time->Date[1], mS.Time->Date[2],
    mS.Activations, mS.Hidden->Num);
  TuiWidgetFree (Root);
  return EFI_SUCCESS;
}
