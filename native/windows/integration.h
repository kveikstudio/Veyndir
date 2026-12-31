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
static int vSet(int bit,int on)
{
    if(bit!=1 && bit!=2)return 0;
    if(!!(vOptions&bit)==on)return 1;
    if(bit==1){
        if(on){
            vShortcut=SetWindowsHookExW(WH_KEYBOARD_LL,vRemap,GetModuleHandleW(NULL),0);
            if(!vShortcut) return 0;
        }else{
            UnhookWindowsHookEx(vShortcut);vShortcut=NULL;vDown=0;
        }
    }else{
        if(on && !RegisterHotKey(vAgent,2,MOD_ALT|MOD_CONTROL|MOD_NOREPEAT,'V')) return 0;
        if(!on) UnregisterHotKey(vAgent,2);
    }
    vOptions^=bit;
    if(bit==2)vDialogWatch(on);
    SetPropW(vAgent,L"VeyndirOptions",(HANDLE)(UINT_PTR)vOptions);
    vTray(NIM_MODIFY);
    if(!vOptions) PostMessageW(vAgent,WM_CLOSE,0,0);
    return 1;
}
static LRESULT CALLBACK vProc(HWND h,UINT m,WPARAM w,LPARAM l)
{
    if(m==vRestart && vRestart){if(!vTray(NIM_ADD))DestroyWindow(h);return 0;}
    switch(m){
    case V_FOCUS: if(vOptions&2)vWatchDialog(GetForegroundWindow());return 0;
    case WM_TIMER: if(w==V_CHECK_DIALOG)vCheckDialog();return 0;
    case V_SET: return vSet((int)w,!!l);
    case WM_HOTKEY: if(w==2 && (vOptions&2))vChoose(); return 0;
    case V_OPEN: if(vOptions&1) vLaunch(NULL);return 0;
    case V_TRAY:
        if(l==WM_LBUTTONUP || l==WM_RBUTTONUP){
            HMENU menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,4,UI(72));
            if(vOptions&1) AppendMenuW(menu,MF_STRING,1,UI(73));
            if(vOptions&2) AppendMenuW(menu,MF_STRING,2,UI(74));
            AppendMenuW(menu,MF_STRING,3,UI(75));
            POINT p; GetCursorPos(&p); SetForegroundWindow(h);
            int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,h,NULL);
            DestroyMenu(menu);
            if(id==4)vLaunch(NULL);
            else if(id==3 && vRemember(3,0))DestroyWindow(h);
            else if((id==1 || id==2) && vRemember(id,0))vSet(id,0);
        }
        return 0;
    case WM_DESTROY:
        vDialogWatch(0);
        if(vShortcut)UnhookWindowsHookEx(vShortcut);
        if(vOptions&2)UnregisterHotKey(h,2);
        vTray(NIM_DELETE);RemovePropW(h,L"VeyndirOptions");PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
static HWND vHost(void){return FindWindowW(vAgentClass,NULL);}
static int vEnabled(int bit)
{
    HWND h=vHost();
    return h && ((UINT_PTR)GetPropW(h,L"VeyndirOptions")&bit);
}
static void vAgentRun(int bit)
{
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\Veyndir.Session.06");
    if(!mutex || GetLastError()==ERROR_ALREADY_EXISTS){
        MessageBoxW(NULL,UI(77),L"Veyndir",MB_ICONINFORMATION);
        if(mutex)CloseHandle(mutex);return;
    }
    WNDCLASSW cls={.lpfnWndProc=vProc,.hInstance=GetModuleHandleW(NULL),.lpszClassName=vAgentClass};
    RegisterClassW(&cls);
    vRestart=RegisterWindowMessageW(L"TaskbarCreated");
    vAgent=CreateWindowW(vAgentClass,UI(79),WS_POPUP,0,0,0,0,NULL,NULL,cls.hInstance,NULL);
    int tray=vAgent && vTray(NIM_ADD);
    if(tray){
        if(bit&1)vSet(1,1);
        if(bit&2)vSet(2,1);
    }
    if(!tray || !vOptions){
        if(vAgent)DestroyWindow(vAgent);
        MessageBoxW(NULL,UI(80),L"Veyndir",MB_ICONWARNING);
    }else{
        if(vOptions!=bit)issue(UI(81));
        MSG msg;
        while(GetMessageW(&msg,NULL,0,0)>0) DispatchMessageW(&msg);
    }
    CloseHandle(mutex);
}
static void vToggle(int bit)
{
    int live=!!vEnabled(bit),saved=vLogin(0,0);
    int on=!live && !(saved>=0 && (saved&bit));
    if(on && MessageBoxW(win,bit==1?
        UI(82):
        UI(761),
        UI(84),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
    if(!vRemember(bit,on))return;
    if(!on && !live)return;
    HWND h=vHost();
    DWORD_PTR ok=0;
    if(h){
        if(!SendMessageTimeoutW(h,V_SET,bit,on,SMTO_ABORTIFHUNG,1500,&ok) || !ok){
            vRemember(bit,!on);
            issue(UI(85));
        }
    }else if(on && !vLaunch(bit==1?L"--enable-e":L"--enable-dialog")){
        vRemember(bit,0);
        issue(UI(88));
    }
}
static void vDesktopBounds(void)
{
    RECT r;
    if(SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0))
        SetWindowPos(win,HWND_BOTTOM,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_FRAMECHANGED);
}
static void vToggleDesk(void)
{
    HWND h=FindWindowW(vDeskClass,NULL);
    int saved=vLogin(0,0);
    if(h || (saved>=0 && (saved&4))){if(vRemember(4,0) && h)PostMessageW(h,WM_CLOSE,0,0);return;}
    if(MessageBoxW(win,UI(89),L"Veyndir",MB_YESNO|MB_ICONQUESTION)==IDYES && vRemember(4,1) && !vLaunch(L"--desktop")){
        vRemember(4,0);
        issue(UI(91));
    }
}
static int vMode(void)
{
    if(!wcsstr(GetCommandLineW(),L"--"))return 0;
    int argc=0;WCHAR **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    int end=0;
    if(argv && argc==2 && !wcsncmp(argv[1],L"--restore-",10) && argv[1][10]>='1' && argv[1][10]<='7' && !argv[1][11]){
        int bits=argv[1][10]-'0';
        if((bits&4) && !FindWindowW(vDeskClass,NULL))vLaunch(L"--desktop");
        if((bits&3) && !vHost())vAgentRun(bits&3);
        end=1;
    }else if(argv && argc==2 && (!wcscmp(argv[1],L"--enable-e") || !wcscmp(argv[1],L"--enable-dialog"))){
        int bit=!wcscmp(argv[1],L"--enable-e")?1:2;
        int saved=vLogin(0,0);
        if(saved>0 && (saved&bit))vAgentRun(bit);
        end=1;
    }else if(argv && argc==2 && (!wcscmp(argv[1],L"--session-win-e")||!wcscmp(argv[1],L"--session-dialog"))){
        vAgentRun(!wcscmp(argv[1],L"--session-win-e")?1:2);end=1;
    }else if(argv && argc==2 && !wcscmp(argv[1],L"--desktop")){
        HWND previous=FindWindowW(vDeskClass,NULL);
        if(previous){ShowWindow(previous,SW_RESTORE);SetForegroundWindow(previous);end=1;}
        else vDesktop=1;
    }else if(argv && argc==5 && !wcscmp(argv[1],L"--pick")){
        vDialog=(HWND)(UINT_PTR)_wcstoui64(argv[2],NULL,10);
        vInput=(HWND)(UINT_PTR)_wcstoui64(argv[3],NULL,10);
        vPid=wcstoul(argv[4],NULL,10);
        if(!vValid()){issue(UI(97));end=1;}
    }
    LocalFree(argv);return end;
}
