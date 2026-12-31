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
static COLORREF themeMix(COLORREF a,COLORREF b,int percent)
{
    int p=100-percent;
    return RGB((GetRValue(a)*p+GetRValue(b)*percent)/100,
               (GetGValue(a)*p+GetGValue(b)*percent)/100,
               (GetBValue(a)*p+GetBValue(b)*percent)/100);
}
// Linear sRGB scaled to 10,000. Integer math avoids a floating point library.
static int themeLuminance(COLORREF c)
{
    static const WORD linear[256]={
        0,3,6,9,12,15,18,21,24,27,30,33,37,40,44,48,
        52,56,60,65,70,75,80,86,91,97,103,110,116,123,130,137,
        144,152,160,168,176,185,194,203,212,222,232,242,252,262,273,284,
        296,307,319,331,343,356,369,382,395,409,423,437,452,467,482,497,
        513,529,545,561,578,595,612,630,648,666,685,704,723,742,762,782,
        802,823,844,865,887,908,931,953,976,999,1022,1046,1070,1095,1119,1144,
        1170,1195,1221,1248,1274,1301,1329,1356,1384,1413,1441,1470,1500,1529,1559,1590,
        1620,1651,1683,1714,1746,1779,1812,1845,1878,1912,1946,1981,2016,2051,2086,2122,
        2159,2195,2232,2270,2307,2346,2384,2423,2462,2502,2542,2582,2623,2664,2705,2747,
        2789,2831,2874,2918,2961,3005,3050,3095,3140,3185,3231,3278,3325,3372,3419,3467,
        3515,3564,3613,3663,3712,3763,3813,3864,3916,3968,4020,4072,4125,4179,4233,4287,
        4342,4397,4452,4508,4564,4621,4678,4735,4793,4851,4910,4969,5029,5089,5149,5210,
        5271,5333,5395,5457,5520,5583,5647,5711,5776,5841,5906,5972,6038,6105,6172,6240,
        6308,6376,6445,6514,6584,6654,6724,6795,6867,6939,7011,7084,7157,7231,7305,7379,
        7454,7529,7605,7682,7758,7835,7913,7991,8070,8148,8228,8308,8388,8469,8550,8632,
        8714,8796,8879,8963,9047,9131,9216,9301,9387,9473,9560,9647,9734,9823,9911,10000
    };
    return (2126*linear[GetRValue(c)]+7152*linear[GetGValue(c)]+722*linear[GetBValue(c)])/10000;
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
static COLORREF themeReadable(COLORREF seed)
{
    int a=themeLuminance(surface),b=themeLuminance(panelColor);
    int c=themeLuminance(highlight),d=themeLuminance(edge);
    int background=(night?max(max(a,b),max(c,d)):min(min(a,b),min(c,d)))+500;
    COLORREF towards=night?RGB(255,255,255):RGB(0,0,0);
    for(int p=0;p<100;p+=5){
        COLORREF candidate=themeMix(seed,towards,p);
        int color=themeLuminance(candidate)+500;
        if(night ? color*10>=background*46 : background*10>=color*46)return candidate;
    }
    return towards;
}
static void palette(void)
{
    DWORD light=1,size=sizeof light;
    if(!appearance) RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&light,&size);
    DWORD mode=appearance?appearance:(light?1:2);
    night=mode==2 || mode==THEME_MIDNIGHT || mode==THEME_BLACK;
    ink=night?RGB(229,236,241):RGB(32,48,59);
    muted=night?RGB(169,187,200):RGB(77,94,105);
    surface=night?RGB(26,32,39):RGB(255,255,255);
    panelColor=night?RGB(35,43,52):RGB(243,246,248);
    edge=night?RGB(53,66,78):RGB(226,233,238);
    if(mode==THEME_PAPER){
        surface=RGB(253,249,239);panelColor=RGB(244,238,222);edge=RGB(231,223,204);
        ink=RGB(52,42,29);muted=RGB(100,81,62);
    }else if(mode==THEME_MIDNIGHT){
        surface=RGB(14,22,44);panelColor=RGB(24,35,62);edge=RGB(42,56,86);
        muted=RGB(167,186,217);
    }else if(mode==THEME_BLACK){
        surface=RGB(0,0,0);panelColor=RGB(18,18,18);edge=RGB(48,48,48);
        ink=RGB(248,248,248);muted=RGB(183,183,183);
    }
    if(!themeAccent && mode<=2){
        teal=night?RGB(103,223,194):RGB(0,104,88);
        highlight=night?RGB(25,75,72):RGB(214,239,232);
    }else{
        COLORREF seed=themeSeed(themeAccent);
        highlight=themeMix(surface,seed,night?18:13);
        teal=themeReadable(seed);
    }
    themeHot=themeMix(teal,night?RGB(255,255,255):RGB(0,0,0),20);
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
