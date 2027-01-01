// Tour storage lives on the stack for the entire synchronous Blood dialog.
typedef struct {
    HWND h,edit,button[10];
    DWORD original;
    int page,selected,matches;
    BOOL added,enable,offer,done,preview;
    HFONT heading;
} Tour;
_Static_assert(sizeof(Tour)==144 && offsetof(Tour,button)==16 && offsetof(Tour,page)==100 &&
    offsetof(Tour,preview)==128 && offsetof(Tour,heading)==136 && sizeof(DRAWITEMSTRUCT)==64 &&
    offsetof(DRAWITEMSTRUCT,rcItem)==40 && offsetof(DRAWITEMSTRUCT,hwndItem)==24,"Welcome ABI");
extern LRESULT CALLBACK lx_win_tour(HWND,UINT,WPARAM,LPARAM);
extern void lx_welcome(Tour *,HWND,const WCHAR *,WNDPROC);
extern void lx_welcome_action(Tour *,int);
void lx_welcome_dialog(Tour *t){lx_dialog(D_TOUR,t->h,t->edit,t);}
HICON lx_welcome_icon(void){return vIcon();}
DWORD lx_welcome_mode(void){return appearance;}
COLORREF lx_welcome_color(int active){return active?highlight:edge;}
void lx_welcome_preview(int mode,HWND h){appearance=mode;themeRefresh();themeWindow(h);}
static void tourAction(Tour *t,int i){lx_welcome_action(t,i);}
static void welcome(void)
{
    Tour t={.original=appearance};
    int saved=vLogin(0,0);
    t.offer=!vEnabled(1) && !(saved>=0 && (saved&1));
    lx_welcome(&t,win,L"VeyndirWelcome",lx_win_tour);
    if(!t.h)return;
    saveNumber(L"WelcomeSeen",1);
    if(t.done){
        if(t.original!=appearance)themeSave(appearance);
        if(t.offer && t.enable && !vEnabled(1))vToggle(1);
    }else if(t.original!=appearance){appearance=t.original;themeRefresh();}
}
