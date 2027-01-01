#pragma once
#ifdef VEYNDIR_BLOOD
// Win64 ABI bridge. The helper owns one zero-initialized state block for its
// lifetime. Callback handling, event registration and layout live in Blood.
typedef struct {
    HWINEVENTHOOK hook;
    HWND candidate, badge;
    int retries, padding;
} DialogBadgeState;
_Static_assert(sizeof(DialogBadgeState)==32,"DialogBadgeState must match dialog_button.blood");
static DialogBadgeState vBadgeState;
extern void CALLBACK lx_badge_focus(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD);
extern LRESULT CALLBACK lx_badge_proc(HWND,UINT,WPARAM,LPARAM);
extern void lx_badge_toggle(DialogBadgeState *, HWND, int);
extern void lx_badge_watch(DialogBadgeState *, HWND, HWND);
extern void lx_badge_check(DialogBadgeState *, HWND);
HWND lx_badge_owner(void){return vAgent;}
HWND lx_badge_candidate(void){return vBadgeState.candidate;}
const WCHAR *lx_badge_name(void){return L"Veyndir.DialogButton";}
WNDPROC lx_badge_callback(void){return lx_badge_proc;}
WINEVENTPROC lx_badge_listener(void){return lx_badge_focus;}
int lx_badge_common(HWND dlg){return vClass(dlg,L"#32770");}
HWND lx_badge_edit(HWND dlg){return vFileEdit(dlg);}
static void vWatchDialog(HWND dlg){lx_badge_watch(&vBadgeState,vAgent,dlg);}
static void vCheckDialog(void){lx_badge_check(&vBadgeState,vAgent);}
static void vDialogWatch(int on){lx_badge_toggle(&vBadgeState,vAgent,on);}
#else
// The standalone C dialog probe does not link the production Blood callbacks.
#include "../../tests/dialogbutton_probe.h"
#endif
