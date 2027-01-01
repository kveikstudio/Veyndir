#include "../language.h"
#pragma once
#include <commctrl.h>
#include "login.h"
#define V_TRAY (WM_APP+174)
#define V_SET (WM_APP+175)
#define V_OPEN (WM_APP+176)
static const WCHAR vAgentClass[]=L"Veyndir.Session.06",vDeskClass[]=L"Veyndir.Desktop.06";
static HWND vAgent, vDialog, vInput, vPick;
static DWORD vPid;
static int vDesktop,vOptions,vDown;
static HHOOK vShortcut;
static UINT vRestart;
static HICON vIcon(void) {return LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1));}
#ifdef VEYNDIR_BLOOD
_Static_assert(sizeof(INPUT)==40 && offsetof(INPUT,ki)==8,"Win64 keyboard input");
extern LRESULT CALLBACK lx_remap(int,WPARAM,LPARAM);
extern int lx_shortcut(int,HHOOK *);
extern int lx_do_launch(const WCHAR *,size_t);
extern int lx_file_valid(HWND,HWND,DWORD);
extern HWND lx_file_edit(HWND);
extern BOOL CALLBACK lx_enum_parts(HWND,LPARAM),lx_enum_file(HWND,LPARAM);
extern void lx_transfer_paths(HWND,HWND,DWORD,HWND,HWND);
extern int lx_tray_icon(DWORD,NOTIFYICONDATAW *);
HOOKPROC lx_key_proc(void){return lx_remap;}
int lx_key_down(void){return vDown;}
void lx_key_set(int down){vDown=down;}
WNDENUMPROC lx_enum_callback(int edit){return edit?lx_enum_file:lx_enum_parts;}
static int vClass(HWND h,const WCHAR *type){
    WCHAR s[80];
    return h && GetClassNameW(h,s,ARRAYSIZE(s)) && !lstrcmpiW(s,type);
}
static HWND vFileEdit(HWND dlg){return lx_file_edit(dlg);}
static int vLaunch(const WCHAR *args){return lx_do_launch(args,args?wcslen(args):0);}
static int vValid(void){return lx_file_valid(vDialog,vInput,vPid);}
#include "dialogbutton.h"
static void vTransfer(void){lx_transfer_paths(vDialog,vInput,vPid,win,list);}
int lx_picker_path(int index,WCHAR *out){
    if(index>=visible)return -1;
    if(index<0){StringCchCopyW(out,N,cwd);return 1;}
    if(FAILED(join(out,cwd,view[index]->name)))return -1;
    return !!(view[index]->attr&DIR);
}
int lx_picker_selected(void){return selected();}
int lx_picker_ask(const WCHAR *path,int multiple){
    WCHAR question[1600];
    if(FAILED(fmt(question,multiple?UI(765):UI(763),path)))return 0;
    return MessageBoxW(win,question,UI(66),MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES;
}
static void vChoose(void)
{
    HWND dlg=GetForegroundWindow(),edit=vFileEdit(dlg);
    if(!edit){
        MessageBoxW(NULL,UI(762),L"Veyndir",MB_ICONINFORMATION);
        return;
    }
    WCHAR args[160]; DWORD pid=0;
    GetWindowThreadProcessId(dlg,&pid);
    fmt(args,L"--pick %llu %llu %lu",(U)(UINT_PTR)dlg,(U)(UINT_PTR)edit,pid);
    if(!vLaunch(args)) MessageBoxW(NULL,UI(61),L"Veyndir",MB_ICONERROR);
}
static int vTray(DWORD op)
{
    NOTIFYICONDATAW ni={.cbSize=sizeof ni,.hWnd=vAgent,.uID=1,.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE,
                         .uCallbackMessage=V_TRAY,.hIcon=vIcon()};
    fmt(ni.szTip,L"Veyndir%s%s",(vOptions&1)?L" · Win+E":L"",(vOptions&2)?UI(70):L"");
    return lx_tray_icon(op,&ni);
}

extern int lx_agent_set(HWND,int,int,int);
extern LRESULT lx_agent_event(HWND,UINT,WPARAM,LPARAM,UINT,int);
extern void lx_agent_run(int);
extern int lx_agent_enabled(int);
extern void lx_agent_toggle(HWND,int);
extern void lx_agent_bounds(HWND);
extern void lx_agent_desktop(HWND);
extern int lx_agent_mode(void);
static int vSet(int bit,int on){return lx_agent_set(vAgent,vOptions,bit,on);}
static LRESULT CALLBACK vProc(HWND h,UINT m,WPARAM w,LPARAM l)
{
    return lx_agent_event(h,m,w,l,vRestart,vOptions);
}
static HWND vHost(void){return FindWindowW(vAgentClass,NULL);}
static int vEnabled(int bit){return lx_agent_enabled(bit);}
static void vAgentRun(int bit){lx_agent_run(bit);}
static void vToggle(int bit){lx_agent_toggle(win,bit);}
static void vDesktopBounds(void){lx_agent_bounds(win);}
static void vToggleDesk(void){lx_agent_desktop(win);}
static int vMode(void){return lx_agent_mode();}

const WCHAR *lx_agent_class(void){return vAgentClass;}
const WCHAR *lx_agent_desk_class(void){return vDeskClass;}
WNDPROC lx_agent_proc(void){return vProc;}
int lx_agent_login(void){return vLogin(0,0);}
int lx_agent_remember(int bit,int enabled){if(vLogin(enabled?bit:0,enabled?0:bit)>=0)return 1;issue(UI(136));return 0;}
int lx_agent_launch(const WCHAR *args){return vLaunch(args);}
void lx_agent_issue(int id){issue(UI(id));}
int lx_agent_tray(DWORD op){return vTray(op);}
void lx_agent_init(HWND h,UINT message){vAgent=h;vRestart=message;}
int lx_agent_options(void){return vOptions;}
void lx_agent_update(int options){vOptions=options;}
void lx_agent_watch(int on){vDialogWatch(on);}
void lx_agent_focus(void){vWatchDialog(GetForegroundWindow());}
void lx_agent_check(void){vCheckDialog();}
void lx_agent_choose(void){vChoose();}
void lx_agent_set_desktop(void){vDesktop=1;}
int lx_agent_picker(HWND dialog,HWND edit,DWORD pid)
{
    vDialog=dialog;vInput=edit;vPid=pid;
    return vValid();
}
int lx_agent_shortcut(int on){return lx_shortcut(on,&vShortcut);}
#else
#include "../../tests/integration_probe.h"
#endif
