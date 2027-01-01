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
static int vLaunch(const WCHAR *argument)
{
    WCHAR exe[2048];
    DWORD n=GetModuleFileNameW(NULL,exe,ARRAYSIZE(exe));
    if(!n || n>=ARRAYSIZE(exe)) return 0;
    WCHAR cmd[2400];
    if(FAILED(fmt(cmd,L"\"%s\" %s",exe,argument?argument:L"")))return 0;
    STARTUPINFOW si={.cb=sizeof si};
    PROCESS_INFORMATION pi;
    if(!CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return 0;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}
static int vClass(HWND h,const WCHAR *type)
{
    WCHAR s[80];
    return h && GetClassNameW(h,s,ARRAYSIZE(s)) && !lstrcmpiW(s,type);
}
static BOOL CALLBACK vFindEdit(HWND h,LPARAM p)
{
    if(!vClass(h,L"Edit") || !IsWindowVisible(h) || !IsWindowEnabled(h) ||
       (GetWindowLongW(h,GWL_STYLE)&(ES_PASSWORD|ES_READONLY|ES_MULTILINE))) return TRUE;
    HWND parent=GetParent(h);
    if(GetDlgCtrlID(h)==0x3e9 && vClass(parent,L"ComboBox") &&
       vClass(GetParent(parent),L"FloatNotifySink")){
        *(HWND*)p=h;
        return FALSE;
    }
    HWND a=h;
    for(int i=0;i<4 && a;i++,a=GetParent(a)){
        int id=GetDlgCtrlID(a);
        if((a==h && id==0x480) || (id==0x47c && (vClass(a,L"ComboBoxEx32")||vClass(a,L"ComboBox")))){
            *(HWND*)p=h;
            return FALSE;
        }
    }
    return TRUE;
}
static BOOL CALLBACK vDialogParts(HWND h,LPARAM p)
{
    unsigned *parts=(unsigned*)p;
    if(!IsWindowVisible(h))return TRUE;
    if(vClass(h,L"SHELLDLL_DefView")) *parts |= 1;
    if(vClass(h,L"Button") && GetDlgCtrlID(h)==IDOK) *parts |= 2;
    if(vClass(h,L"Button") && GetDlgCtrlID(h)==IDCANCEL) *parts |= 4;
    return *parts!=7;
}
static HWND vFileEdit(HWND dlg)
{
    if(!vClass(dlg,L"#32770") || !IsWindowVisible(dlg) || !IsWindowEnabled(dlg))return NULL;
    unsigned parts=0;
    EnumChildWindows(dlg,vDialogParts,(LPARAM)&parts);
    if(parts!=7)return NULL;
    HWND edit=NULL;
    EnumChildWindows(dlg,vFindEdit,(LPARAM)&edit);
    return edit;
}
static int vValid(void)
{
    DWORD pid=0,editPid=0;
    if(!vDialog || !vInput || !GetWindowThreadProcessId(vDialog,&pid) ||
       !GetWindowThreadProcessId(vInput,&editPid)) return 0;
    return pid==vPid && editPid==vPid && vFileEdit(vDialog)==vInput;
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
#include "dialogbutton.h"
static void vTransfer(void)
{
    if(!vValid()){issue(UI(62));return;}
    WCHAR path[N];
    int i=selected();
    if(i>=visible)return;
    UINT n=ListView_GetSelectedCount(list);
    if(n>1){
        // The common Open dialog accepts a sequence of quoted absolute names.
        // Applications decide whether they allow multiple files.
        if(GetDlgCtrlID(vInput)!=0x47c){issue(UI(63));return;}
        if(n>8){issue(UI(766));return;}
        path[0]=0;
        UINT used=0;
        for(;i>=0 && i<visible;i=ListView_GetNextItem(list,i,LVNI_SELECTED)){
            if(view[i]->attr&DIR){issue(UI(63));return;}
            WCHAR one[N];
            if(FAILED(join(one,cwd,view[i]->name)) || wcschr(one,'\"') ||
               FAILED(StringCchCatW(path,1025,used?L" \"":L"\"")) ||
               FAILED(StringCchCatW(path,1025,one)) || FAILED(StringCchCatW(path,1025,L"\""))){
                issue(UI(766));return;
            }
            used++;
        }
        if(used!=n){issue(UI(63));return;}
    }else{
        if(i>=0){
            if(GetDlgCtrlID(vInput)==0x480 && FindWindowExW(vDialog,NULL,L"DUIViewWndClassName",NULL)
               && !(view[i]->attr&DIR)){issue(UI(764));return;}
            if(FAILED(join(path,cwd,view[i]->name))) return;
        }else cp(path,cwd);
        if((i<0 || (view[i]->attr&DIR)) && path[wcslen(path)-1]!='\\' &&
           FAILED(StringCchCatW(path,N,L"\\"))) return;
    }
    WCHAR question[1600];
    fmt(question,n>1?UI(765):UI(763),path);
    if(MessageBoxW(win,question,UI(66),MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES) return;
    DWORD_PTR ok=0;
    if(!vValid() || !SendMessageTimeoutW(vInput,WM_SETTEXT,0,(LPARAM)path,SMTO_ABORTIFHUNG|SMTO_BLOCK,800,&ok) || !ok){
        issue(UI(67));return;
    }
    DWORD_PTR length=0;
    if(!vValid() || !SendMessageTimeoutW(vInput,WM_GETTEXTLENGTH,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,800,&length)
       || length!=wcslen(path)){issue(UI(67));return;}
    SetForegroundWindow(vDialog);
    PostMessageW(win,WM_CLOSE,0,0);
}
// Only the exact Win+E chord is consumed. The callback never logs or stores input.
static LRESULT CALLBACK vRemap(int code,WPARAM w,LPARAM l)
{
    if(code==HC_ACTION) {
        const KBDLLHOOKSTRUCT *e=(const KBDLLHOOKSTRUCT*)l;
        if(e->vkCode=='E'){
            if(e->flags&LLKHF_UP) {
                if(vDown){vDown=0;return 1;}
            } else if(vDown) return 1;
            else if(((GetAsyncKeyState(VK_LWIN)|GetAsyncKeyState(VK_RWIN))&0x8000) &&
                    !((GetAsyncKeyState(VK_SHIFT)|GetAsyncKeyState(VK_CONTROL)|GetAsyncKeyState(VK_MENU))&0x8000)){
                if(PostMessageW(vAgent,V_OPEN,0,0)){
                    vDown=1;
                    // A consumed E leaves Windows seeing a standalone Win key.
                    // Mark the chord using an unassigned, non-text virtual key.
                    INPUT mask[2]={0};
                    mask[0].type=mask[1].type=INPUT_KEYBOARD;
                    mask[0].ki.wVk=mask[1].ki.wVk=0xe8;
                    mask[1].ki.dwFlags=KEYEVENTF_KEYUP;
                    SendInput(2,mask,sizeof(INPUT));
                    return 1;
                }
            }
        }
    }
    return CallNextHookEx(NULL,code,w,l);
}
static int vTray(DWORD op)
{
    NOTIFYICONDATAW ni={.cbSize=sizeof ni,.hWnd=vAgent,.uID=1,.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE,
                         .uCallbackMessage=V_TRAY,.hIcon=vIcon()};
    fmt(ni.szTip,L"Veyndir%s%s",(vOptions&1)?L" · Win+E":L"",(vOptions&2)?UI(70):L"");
    return Shell_NotifyIconW(op,&ni);
}

// The standalone dialog and shortcut probes compile only the native callbacks.
// The application also links the Blood session controller below.
#ifdef VEYNDIR_BLOOD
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
int lx_agent_remember(int bit,int enabled){return vRemember(bit,enabled);}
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
int lx_agent_shortcut(int on)
{
    if(on){
        vShortcut=SetWindowsHookExW(WH_KEYBOARD_LL,vRemap,GetModuleHandleW(NULL),0);
        return vShortcut!=NULL;
    }
    if(vShortcut)UnhookWindowsHookEx(vShortcut);
    vShortcut=NULL;vDown=0;
    return 1;
}
#endif
