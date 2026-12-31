#include <dwmapi.h>
#include <commdlg.h>
#pragma once
static BOOL night;
static DWORD appearance,themeAccent;
static COLORREF themeHot;
enum { THEME_PAPER=3, THEME_MIDNIGHT, THEME_BLACK };
#define THEME_CUSTOM 0x01000000u
// Each tint is a starting point. Adapt it to the active surfaces before use.
static const COLORREF themeSeeds[]={
    RGB(0,150,129),0,RGB(34,115,225),RGB(128,85,221),RGB(203,48,116),
    RGB(217,85,40),RGB(198,133,19),RGB(60,144,61)
};
static HBRUSH themeSurfaces[5][2];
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
static COLORREF themeSeed(DWORD choice)
{
    if(choice==1){
        DWORD c;
        BOOL opaque;
        if(SUCCEEDED(DwmGetColorizationColor(&c,&opaque)))
            return RGB((c>>16)&255,(c>>8)&255,c&255);
        return GetSysColor(COLOR_HIGHLIGHT);
    }
    if(choice & THEME_CUSTOM)return choice & 0xFFFFFFu;
    return themeSeeds[choice<ARRAYSIZE(themeSeeds)?choice:0];
}
extern void lx_frame_palette(DWORD *colors, size_t count, DWORD mode, DWORD seed, int customized);
static void palette(void)
{
    DWORD light=1,size=sizeof light;
    if(!appearance) RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&light,&size);
    DWORD mode=appearance?appearance:(light?1:2);
    DWORD colors[9];
    lx_frame_palette(colors, ARRAYSIZE(colors), mode, themeSeed(themeAccent), !!themeAccent);
    night=(BOOL)colors[0];
    ink=colors[1];
    muted=colors[2];
    surface=colors[3];
    panelColor=colors[4];
    edge=colors[5];
    teal=colors[6];
    highlight=colors[7];
    themeHot=colors[8];
    // Window classes may retain a background brush. Keep one stable pair per mode.
    HBRUSH *b=themeSurfaces[mode-1];
    if(!b[0]){
        b[0]=CreateSolidBrush(surface);
        b[1]=CreateSolidBrush(panelColor);
    }
    white=b[0];pale=b[1];
    if(accent)DeleteObject(accent);
    accent=CreateSolidBrush(highlight);
}
static void themeInit(void)
{
    appearance=prefNumber(L"Theme");
    if(appearance>THEME_BLACK)appearance=0;
    themeAccent=prefNumber(L"Accent");
    if(themeAccent>=ARRAYSIZE(themeSeeds) && (themeAccent>>24)!=1)themeAccent=0;
#ifdef VEYNDIR_SHOTS
    WCHAR code[12];
    if(GetEnvironmentVariableW(L"VEYNDIR_SHOT_LANG",code,12))
        for(int i=0;i<ARRAYSIZE(localeCodes);i++) if(!lstrcmpW(code,localeCodes[i]))uiLang=i;
    appearance=GetEnvironmentVariableW(L"VEYNDIR_SHOT_DARK",code,12)?2:1;
    themeAccent=0;
#endif
    palette();
}
// A bounded set of menu icons, created only when the More menu opens.
static void themeSwatch(HMENU menu,int slot,UINT id,COLORREF color)
{
    static HBITMAP bitmaps[9];
    static COLORREF last[9];
    if(!bitmaps[slot] || last[slot]!=color){
        if(bitmaps[slot])DeleteObject(bitmaps[slot]);
        int n=max(12,GetSystemMetrics(SM_CYMENUCHECK)-2);
        BITMAPINFO bi={0};
        bi.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),n,-n,1,32,BI_RGB};
        DWORD *pixels=NULL;
        bitmaps[slot]=CreateDIBSection(NULL,&bi,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
        if(!bitmaps[slot])return;
        last[slot]=color;
        DWORD dot=0xff000000u|RGB(GetBValue(color),GetGValue(color),GetRValue(color));
        for(int y=0;y<n;y++) for(int x=0;x<n;x++){
            int dx=x*2+1-n,dy=y*2+1-n,dist=dx*dx+dy*dy;
            pixels[y*n+x]=dist>(n-1)*(n-1)?0:dist>(n-3)*(n-3)?0xff808080u:dot;
        }
    }
    MENUITEMINFOW info={.cbSize=sizeof info,.fMask=MIIM_BITMAP,.hbmpItem=bitmaps[slot]};
    SetMenuItemInfoW(menu,id,FALSE,&info);
}
static void themeMenu(HMENU settings)
{
    HMENU modes=CreatePopupMenu(),colors=CreatePopupMenu();
    for(int i=0;i<3;i++) AppendMenuW(modes,MF_STRING|(appearance==i?MF_CHECKED:0),200+i,UI(606+i));
    AppendMenuW(modes,MF_SEPARATOR,0,NULL);
    for(int i=0;i<3;i++) AppendMenuW(modes,MF_STRING|(appearance==3+i?MF_CHECKED:0),240+i,UI(720+i));
    AppendMenuW(settings,MF_POPUP,(UINT_PTR)modes,UI(605));
    for(int i=0;i<ARRAYSIZE(themeSeeds);i++){
        AppendMenuW(colors,MF_STRING|(themeAccent==i?MF_CHECKED:0),230+i,UI(724+i));
        themeSwatch(colors,i,230+i,themeSeed(i));
    }
    AppendMenuW(colors,MF_SEPARATOR,0,NULL);
    AppendMenuW(colors,MF_STRING|(themeAccent & THEME_CUSTOM ? MF_CHECKED:0),238,UI(732));
    if(themeAccent & THEME_CUSTOM)themeSwatch(colors,8,238,themeSeed(themeAccent));
    AppendMenuW(settings,MF_POPUP,(UINT_PTR)colors,UI(723));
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
    HBRUSH bg=(HBRUSH)GetClassLongPtrW(h,GCLP_HBRBACKGROUND);
    if(bg && bg!=white){
        for(int i=0;i<ARRAYSIZE(themeSurfaces);i++)
            if(bg==themeSurfaces[i][0]){SetClassLongPtrW(h,GCLP_HBRBACKGROUND,(LONG_PTR)white);break;}
    }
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


static void themeAction(int code)
{
    if(code>=240 && code<=242){themeSave(THEME_PAPER+code-240);return;}
    if(code<230 || code>238)return;
    DWORD choice=code-230;
    if(code==238){
        // Resolve the common dialog lazily, from the Windows system directory only.
        HMODULE dll=LoadLibraryExW(L"comdlg32.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        typedef BOOL (WINAPI *PickColor)(LPCHOOSECOLORW);
        PickColor choose=dll?(PickColor)GetProcAddress(dll,"ChooseColorW"):NULL;
        static COLORREF custom[16];
        CHOOSECOLORW dialog={.lStructSize=sizeof dialog,.hwndOwner=win,.rgbResult=themeSeed(themeAccent),
            .lpCustColors=custom,.Flags=CC_RGBINIT|CC_FULLOPEN|CC_SOLIDCOLOR};
        if(!choose)MessageBoxW(win,UI(733),L"Veyndir",MB_ICONERROR);
        BOOL ok=choose && choose(&dialog);
        if(dll)FreeLibrary(dll);
        if(!ok)return;
        choice=THEME_CUSTOM|(dialog.rgbResult & 0xFFFFFFu);
    }
    if(!saveNumber(L"Accent",choice)){MessageBoxW(win,UI(617),L"Veyndir",MB_ICONERROR);return;}
    themeAccent=choice;
    themeRefresh();
}
