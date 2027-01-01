#include <dwmapi.h>
#include <commdlg.h>
#pragma once
static BOOL night;
static DWORD appearance,themeAccent;
typedef struct {
    HBRUSH background,bar;
    HFONT face,heavy,icon;
    COLORREF ink,muted,accent,surface,panel;
    int dpi;
    COLORREF edge,highlight,hot;
    HFONT mini;
} PaintStyle;
static PaintStyle paintStyle;
static COLORREF surface,highlight,edge;
static HBRUSH themeSurfaces[10];
_Static_assert(sizeof(MENUITEMINFOW)==80 && offsetof(MENUITEMINFOW,hbmpItem)==72 &&
    sizeof(BITMAPINFO)==44 && SM_CYMENUCHECK==72 && MIIM_BITMAP==128 &&
    LVM_GETHEADER==0x101f && LVM_SETBKCOLOR==0x1001 && LVM_SETTEXTBKCOLOR==0x1026 &&
    LVM_SETTEXTCOLOR==0x1024 && GCLP_HBRBACKGROUND==-10,"Blood theme ABI");
extern DWORD lx_theme_number(const WCHAR *,size_t);
extern int lx_theme_store(const WCHAR *,size_t,DWORD);
extern void lx_theme_init(DWORD *,DWORD *);
extern void lx_theme_palette(DWORD,DWORD,HBRUSH *,size_t,PaintStyle *,BOOL *);
extern void lx_theme_menu(HMENU,DWORD,DWORD,UINT_PTR *,size_t);
extern BOOL CALLBACK lx_theme_child(HWND,LPARAM);
extern void lx_theme_apply(HWND,HBRUSH *,size_t,HBRUSH,WNDENUMPROC,SUBCLASSPROC);
extern void lx_theme_refresh(HWND);
extern void lx_theme_action(HWND,int,DWORD *,DWORD *);
int lx_theme_night(void){return night;}
static DWORD prefNumber(const WCHAR *name){return lx_theme_number(name,wcslen(name)+1);}
static BOOL saveNumber(const WCHAR *name,DWORD value){return lx_theme_store(name,wcslen(name)+1,value);}
static void palette(void)
{
    lx_theme_palette(appearance,themeAccent,themeSurfaces,ARRAYSIZE(themeSurfaces),&paintStyle,&night);
    // Existing native dialogs borrow these handles and colors directly.
    white=paintStyle.background;
    surface=paintStyle.surface;
    edge=paintStyle.edge;
    highlight=paintStyle.highlight;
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
_Static_assert(sizeof(HDITEMW)==72 && offsetof(HDITEMW,pszText)==8 && offsetof(HDITEMW,cchTextMax)==24 &&
    offsetof(HDITEMW,fmt)==28 && HDM_GETITEMW==0x120b,"Blood header item ABI");
extern LRESULT CALLBACK lx_theme_header(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
static BOOL CALLBACK themeChild(HWND c,LPARAM unused){return lx_theme_child(c,(LPARAM)lx_theme_header);}
static void themeWindow(HWND h){lx_theme_apply(h,themeSurfaces,ARRAYSIZE(themeSurfaces),white,lx_theme_child,lx_theme_header);}
static void themeRefresh(void){palette();lx_theme_refresh(win);}
static void themeAction(int code){lx_theme_action(win,code,&appearance,&themeAccent);}
static void themeSave(int mode){themeAction(200+mode);}
_Static_assert(sizeof(CHOOSECOLORW)==72 && offsetof(CHOOSECOLORW,hwndOwner)==8 &&
    offsetof(CHOOSECOLORW,rgbResult)==24 && offsetof(CHOOSECOLORW,lpCustColors)==32 &&
    offsetof(CHOOSECOLORW,Flags)==40 && (CC_RGBINIT|CC_FULLOPEN|CC_SOLIDCOLOR)==0x83,"Blood custom color ABI");
COLORREF *lx_theme_custom(void){static COLORREF custom[16];return custom;}
