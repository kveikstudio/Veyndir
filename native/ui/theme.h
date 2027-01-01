#include <dwmapi.h>
#include <commdlg.h>
#pragma once
static BOOL night;
static DWORD appearance,themeAccent;
static COLORREF themeHot;
static COLORREF ink,muted,teal,panelColor,surface,highlight,edge;
static HBRUSH themeSurfaces[11];
_Static_assert(sizeof(MENUITEMINFOW)==80 && offsetof(MENUITEMINFOW,hbmpItem)==72 &&
    sizeof(BITMAPINFO)==44 && SM_CYMENUCHECK==72 && MIIM_BITMAP==128 &&
    LVM_GETHEADER==0x101f && LVM_SETBKCOLOR==0x1001 && LVM_SETTEXTBKCOLOR==0x1026 &&
    LVM_SETTEXTCOLOR==0x1024 && GCLP_HBRBACKGROUND==-10,"Blood theme ABI");
extern DWORD lx_theme_number(const WCHAR *,size_t);
extern int lx_theme_store(const WCHAR *,size_t,DWORD);
extern void lx_theme_init(DWORD *,DWORD *);
extern size_t lx_theme_palette(DWORD,DWORD,DWORD *,size_t,HBRUSH *,size_t);
extern void lx_theme_menu(HMENU,DWORD,DWORD,UINT_PTR *,size_t);
extern BOOL CALLBACK lx_theme_child(HWND,LPARAM);
extern void lx_theme_apply(HWND,HBRUSH *,size_t,HBRUSH,WNDENUMPROC,SUBCLASSPROC);
extern void lx_theme_refresh(HWND);
extern int lx_theme_action(HWND,int,DWORD *,DWORD *);
int lx_theme_night(void){return night;}
static DWORD prefNumber(const WCHAR *name){return lx_theme_number(name,wcslen(name)+1);}
static BOOL saveNumber(const WCHAR *name,DWORD value){return lx_theme_store(name,wcslen(name)+1,value);}
static void palette(void)
{
    DWORD colors[9];
    size_t i=lx_theme_palette(appearance,themeAccent,colors,9,themeSurfaces,11);
    night=(BOOL)colors[0];ink=colors[1];muted=colors[2];surface=colors[3];
    panelColor=colors[4];edge=colors[5];teal=colors[6];highlight=colors[7];themeHot=colors[8];
    white=themeSurfaces[i];pale=themeSurfaces[i+1];accent=themeSurfaces[10];
}
static void themeInit(void)
{
    lx_theme_init(&appearance,&themeAccent);
#ifdef VEYNDIR_SHOTS
    WCHAR code[12];
    if(GetEnvironmentVariableW(L"VEYNDIR_SHOT_LANG",code,12))
        for(int i=0;i<ARRAYSIZE(localeCodes);i++) if(!lstrcmpW(code,localeCodes[i]))uiLang=i;
    appearance=GetEnvironmentVariableW(L"VEYNDIR_SHOT_DARK",code,12)?2:1;
    themeAccent=0;
#endif
    palette();
}
static void themeMenu(HMENU settings)
{
    static UINT_PTR cache[18];
    lx_theme_menu(settings,appearance,themeAccent,cache,18);
}
_Static_assert(offsetof(NMCUSTOMDRAW,dwDrawStage)==24 && offsetof(NMCUSTOMDRAW,hdc)==32 &&
    offsetof(NMCUSTOMDRAW,rc)==40 && offsetof(NMCUSTOMDRAW,dwItemSpec)==56 &&
    NM_CUSTOMDRAW==0xfffffff4 && HDF_SORTUP==0x400 && HDF_SORTDOWN==0x200,"Blood header ABI");
int lx_theme_heading(HWND header,UINT_PTR index,WCHAR *text,size_t capacity)
{
    HDITEMW item={.mask=HDI_TEXT|HDI_FORMAT,.pszText=text,.cchTextMax=(int)capacity};
    Header_GetItem(header,index,&item);
    return item.fmt;
}
extern LRESULT CALLBACK lx_theme_header(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
static BOOL CALLBACK themeChild(HWND c,LPARAM unused){return lx_theme_child(c,(LPARAM)lx_theme_header);}
static void themeWindow(HWND h){lx_theme_apply(h,themeSurfaces,11,white,lx_theme_child,lx_theme_header);}
static void themeRefresh(void){palette();lx_theme_refresh(win);}
static void themeAction(int code)
{
    if(lx_theme_action(win,code,&appearance,&themeAccent))themeRefresh();
}
static void themeSave(int mode){themeAction(200+mode);}
DWORD lx_theme_pick(DWORD initial)
{
    // Resolve the common dialog lazily, from the Windows system directory only.
    HMODULE dll=LoadLibraryExW(L"comdlg32.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    typedef BOOL (WINAPI *PickColor)(LPCHOOSECOLORW);
    PickColor choose=dll?(PickColor)GetProcAddress(dll,"ChooseColorW"):NULL;
    static COLORREF custom[16];
    CHOOSECOLORW dialog={.lStructSize=sizeof dialog,.hwndOwner=win,.rgbResult=initial,
        .lpCustColors=custom,.Flags=CC_RGBINIT|CC_FULLOPEN|CC_SOLIDCOLOR};
    if(!choose)MessageBoxW(win,UI(733),L"Veyndir",MB_ICONERROR);
    BOOL ok=choose && choose(&dialog);
    if(dll)FreeLibrary(dll);
    return ok ? dialog.rgbResult : 0xffffffffu;
}
