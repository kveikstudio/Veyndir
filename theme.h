#include <dwmapi.h>
#pragma once
static BOOL night;
static DWORD appearance;
static COLORREF ink,muted,teal,panelColor,surface,highlight,edge;
static const WCHAR prefsKey[]=L"Software\\Veyndir";
static DWORD prefNumber(const WCHAR *name)
{
    DWORD n=0,size=sizeof n;
    return RegGetValueW(HKEY_CURRENT_USER,prefsKey,name,RRF_RT_REG_DWORD,NULL,&n,&size)==ERROR_SUCCESS?n:0;
}
static BOOL saveNumber(const WCHAR *name,DWORD value)
{
    return RegSetKeyValueW(HKEY_CURRENT_USER,prefsKey,name,REG_DWORD,&value,sizeof value)==ERROR_SUCCESS;
}
static void palette(void)
{
    DWORD light=1,size=sizeof light;
    if(!appearance) RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&light,&size);
    night=appearance==2 || (!appearance && !light);
    ink=night?RGB(229,236,241):RGB(32,48,59);
    muted=night?RGB(169,187,200):RGB(90,107,119);
    teal=night?RGB(103,223,194):RGB(0,104,88);
    surface=night?RGB(26,32,39):RGB(255,255,255);
    panelColor=night?RGB(35,43,52):RGB(243,246,248);
    highlight=night?RGB(25,75,72):RGB(214,239,232);
    edge=night?RGB(53,66,78):RGB(226,233,238);
    static HBRUSH brushes[2][3];
    HBRUSH *b=brushes[!!night];
    if(!b[0]){
        b[0]=CreateSolidBrush(surface);
        b[1]=CreateSolidBrush(panelColor);
        b[2]=CreateSolidBrush(highlight);
    }
    white=b[0];pale=b[1];accent=b[2];
}
static void themeInit(void)
{
    appearance=prefNumber(L"Theme");
    if(appearance>2)appearance=0;
#ifdef VEYNDIR_SHOTS
    WCHAR code[12];
    if(GetEnvironmentVariableW(L"VEYNDIR_SHOT_LANG",code,12))
        for(int i=0;i<ARRAYSIZE(localeCodes);i++) if(!lstrcmpW(code,localeCodes[i]))uiLang=i;
    appearance=GetEnvironmentVariableW(L"VEYNDIR_SHOT_DARK",code,12)?2:1;
#endif
    palette();
}
static void themeMenu(HMENU settings)
{
    HMENU modes=CreatePopupMenu();
    for(int i=0;i<3;i++) AppendMenuW(modes,MF_STRING|(appearance==i?MF_CHECKED:0),200+i,UI(606+i));
    AppendMenuW(settings,MF_POPUP,(UINT_PTR)modes,UI(605));
}
static LRESULT CALLBACK listThemeProc(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data)
{
    if(night && msg==WM_NOTIFY && ((NMHDR*)l)->code==NM_CUSTOMDRAW && ((NMHDR*)l)->hwndFrom==ListView_GetHeader(h)){
        NMCUSTOMDRAW *cd=(NMCUSTOMDRAW*)l;
        if(cd->dwDrawStage==CDDS_PREPAINT){
            RECT r;GetClientRect(cd->hdr.hwndFrom,&r);FillRect(cd->hdc,&r,pale);
            return CDRF_NOTIFYITEMDRAW;
        }
        if(cd->dwDrawStage==CDDS_ITEMPREPAINT){
            int i=(int)cd->dwItemSpec;
            WCHAR str[128]={0};
            HDITEMW item={.mask=HDI_TEXT|HDI_FORMAT,.pszText=str,.cchTextMax=128};
            Header_GetItem(cd->hdr.hwndFrom,i,&item);
            RECT r=cd->rc;
            FillRect(cd->hdc,&r,pale);
            int state=SaveDC(cd->hdc);
            SetTextColor(cd->hdc,ink);SetBkMode(cd->hdc,TRANSPARENT);
            SelectObject(cd->hdc,font);
            InflateRect(&r,-6,0);
            if(item.fmt&HDF_SORTUP)StringCchCatW(str,128,L" ↑");
            if(item.fmt&HDF_SORTDOWN)StringCchCatW(str,128,L" ↓");
            DrawTextW(cd->hdc,str,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|((item.fmt&HDF_RIGHT)?DT_RIGHT:0));
            RestoreDC(cd->hdc,state);
            return CDRF_SKIPDEFAULT;
        }
    }
    return DefSubclassProc(h,msg,w,l);
}
static BOOL CALLBACK themeChild(HWND c,LPARAM unused)
{
    WCHAR name[64];
    GetClassNameW(c,name,64);
    if(!lstrcmpiW(name,WC_LISTVIEWW)){
        SetWindowTheme(c,night?L"DarkMode_Explorer":L"Explorer",NULL);
        HWND header=ListView_GetHeader(c);
        if(header) SetWindowTheme(header,night?L"DarkMode_ItemsView":NULL,NULL);
        ListView_SetBkColor(c,surface);
        ListView_SetTextBkColor(c,surface);
        ListView_SetTextColor(c,ink);
        SetWindowSubclass(c,listThemeProc,333,0);
    }else if(!lstrcmpiW(name,L"EDIT") || !lstrcmpiW(name,L"ListBox") || !lstrcmpiW(name,L"Button"))
        SetWindowTheme(c,night?L"DarkMode_Explorer":NULL,NULL);
    return TRUE;
}
static void themeWindow(HWND h)
{
    DwmSetWindowAttribute(h,20,&night,sizeof night);
    EnumChildWindows(h,themeChild,0);
}
static void themeRefresh(void)
{
    palette();
    themeWindow(win);
    RedrawWindow(win,NULL,NULL,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_FRAME);
}
static void themeSave(int mode)
{
    if(!saveNumber(L"Theme",mode)){MessageBoxW(win,UI(617),L"Veyndir",MB_ICONERROR);return;}
    appearance=mode;
    themeRefresh();
}
