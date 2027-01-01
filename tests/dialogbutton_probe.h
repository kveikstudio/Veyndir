#pragma once
// Standalone C fixture only. Exercises native dialog detection, transfer and
// non-activation. It cannot verify the production Blood event loop or layout.
#ifdef VEYNDIR_BLOOD
#error Standalone probe only
#endif
// Out-of-context notifications only. No injected code and no changes to foreign windows.
#define V_FOCUS (WM_APP+177)
#define V_CHECK_DIALOG 177
static HWINEVENTHOOK vForeground;
static HWND vCandidate,vBadge;
static int vRetries;
static void vWatchDialog(HWND dlg)
{
    KillTimer(vAgent,V_CHECK_DIALOG);
    if(vBadge) ShowWindow(vBadge,SW_HIDE);
    vCandidate=NULL;
    if((vOptions&2) && vClass(dlg,L"#32770") && GetForegroundWindow()==dlg){
        vCandidate=dlg;
        // Let asynchronous common dialogs finish creating their children.
        vRetries=5;
        SetTimer(vAgent,V_CHECK_DIALOG,150,NULL);
    }
}
static void CALLBACK vFocusEvent(HWINEVENTHOOK hook,DWORD event,HWND h,LONG obj,LONG child,DWORD thread,DWORD now)
{
    if(vAgent && (vOptions&2)) PostMessageW(vAgent,V_FOCUS,0,0);
}
static LRESULT CALLBACK vBadgeProc(HWND h,UINT m,WPARAM w,LPARAM l)
{
    switch(m){
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: SetCapture(h);InvalidateRect(h,NULL,FALSE);return 0;
    case WM_CAPTURECHANGED: InvalidateRect(h,NULL,FALSE);return 0;
    case WM_LBUTTONUP:{
        if(GetCapture()!=h)return 0;
        ReleaseCapture();
        POINT point;RECT area;
        if(GetCursorPos(&point) && GetWindowRect(h,&area) && PtInRect(&area,point))
            SendMessageW(h,BM_CLICK,0,0);
        return 0;
    }
    case BM_CLICK:
        if((vOptions&2) && vCandidate && vCandidate==GetForegroundWindow() && vFileEdit(vCandidate))
            vChoose();
        return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT paint;HDC dc=BeginPaint(h,&paint);RECT area;
        GetClientRect(h,&area);
        DrawFrameControl(dc,&area,DFC_BUTTON,DFCS_BUTTONPUSH|(GetCapture()==h?DFCS_PUSHED:0));
        DrawTextW(dc,UI(760),-1,&area,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        EndPaint(h,&paint);return 0;
    }
    case WM_CLOSE: ShowWindow(h,SW_HIDE); return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
static void vCheckDialog(void)
{
    HWND dlg=vCandidate;
    if(!(vOptions&2) || !dlg || dlg!=GetForegroundWindow() || !IsWindow(dlg)){
        vWatchDialog(NULL);return;
    }
    if(!vFileEdit(dlg)){
        if(vBadge) ShowWindow(vBadge,SW_HIDE);
        if(vRetries<=1) vWatchDialog(NULL);
        else vRetries--;
        return;
    }
    if(vRetries){
        vRetries=0;
        SetTimer(vAgent,V_CHECK_DIALOG,450,NULL);
    }
    RECT r;
    MONITORINFO mon={.cbSize=sizeof mon};
    if(!GetWindowRect(dlg,&r) || !GetMonitorInfoW(MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST),&mon)){
        vWatchDialog(NULL);return;
    }
    int dpi=(int)GetDpiForWindow(vAgent);
    int w=MulDiv(203,dpi,96),h=MulDiv(33,dpi,96),gap=MulDiv(4,dpi,96);
    RECT work=mon.rcWork;
    int x=min(work.right-w,max(work.left,r.right-w)),y=r.bottom+gap;
    if(y+h>work.bottom){
        if(r.top-gap-h>=work.top)y=r.top-gap-h;
        else {
            y=max(work.top,min(work.bottom-h,r.bottom-h));
            if(r.right+gap+w<=work.right)x=r.right+gap;
            else if(r.left-gap-w>=work.left)x=r.left-gap-w;
            else { if(vBadge) ShowWindow(vBadge,SW_HIDE);return; }
        }
    }
    if(!vBadge){
        WNDCLASSW cls={.lpfnWndProc=vBadgeProc,.hInstance=GetModuleHandleW(NULL),
                        .lpszClassName=L"Veyndir.DialogButton",.hCursor=LoadCursorW(NULL,IDC_HAND)};
        RegisterClassW(&cls);
        vBadge=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,cls.lpszClassName,UI(760),
            WS_POPUP,x,y,w,h,NULL,NULL,cls.hInstance,NULL);
        if(!vBadge){vWatchDialog(NULL);return;}
    }
    RECT old;
    if(!IsWindowVisible(vBadge) || !GetWindowRect(vBadge,&old) || old.left!=x || old.top!=y ||
        old.right-x!=w || old.bottom-y!=h)
        SetWindowPos(vBadge,HWND_TOP,x,y,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
}
static void vDialogWatch(int on)
{
    if(!on){
        if(vForeground){UnhookWinEvent(vForeground);vForeground=NULL;}
        vWatchDialog(NULL);
        if(vBadge){DestroyWindow(vBadge);vBadge=NULL;}
    }else{
        vForeground=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,NULL,
            vFocusEvent,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
        if(vForeground)vWatchDialog(GetForegroundWindow());
    }
}
