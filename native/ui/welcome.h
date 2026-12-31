// The tour owns only example data. No file or shortcut changes until Finish.
typedef struct {
    HWND h,edit,button[10];
    DWORD original;
    int page,selected,matches;
    BOOL added,enable,offer,done,preview;
    HFONT heading;
} Tour;
static RECT tourBox(int x,int y,int w,int h)
{
    return (RECT){px(x),px(y),px(x+w),px(y+h)};
}
static void tourText(HDC dc,RECT r,const WCHAR *s)
{
    int save=SaveDC(dc);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,muted);
    SelectObject(dc,font);
    DrawTextW(dc,s,-1,&r,DT_WORDBREAK|DT_NOPREFIX);
    RestoreDC(dc,save);
}
static void tourDraw(Tour *t,HDC dc)
{
    RECT r;GetClientRect(t->h,&r);FillRect(dc,&r,white);
    DrawIconEx(dc,px(30),px(24),vIcon(),px(38),px(38),0,NULL,DI_NORMAL);
    textAt(dc,tourBox(80,19,420,46),t->heading,t->page==0?UI(610):t->page==1?UI(120):UI(571),ink,0);
    WCHAR step[20];fmt(step,L"%d / 3",t->page+1);
    textAt(dc,tourBox(530,23,78,32),bold,step,teal,DT_RIGHT);
    for(int i=0;i<3;i++) box(dc,tourBox(32+194*i,78,188,4),i<=t->page?teal:edge,4);
    if(!t->page){
        tourText(dc,tourBox(32,98,576,46),UI(611));
        box(dc,tourBox(32,145,576,42),panelColor,10);
        sym(dc,tourBox(39,146,34,40),0xe721,teal);
        if(!t->matches)textAt(dc,tourBox(46,195,530,42),font,UI(468),muted,0);
        textAt(dc,tourBox(32,339,576,36),font,UI(613),muted,0);
    }else if(t->page==1){
        tourText(dc,tourBox(32,100,576,80),UI(614));
        box(dc,tourBox(32,190,576,98),panelColor,13);
        sym(dc,tourBox(46,214,44,48),t->preview?0xe8a5:0xe8b9,teal);
        textAt(dc,tourBox(96,198,294,40),bold,L"Veyndir.ico",ink,0);
        if(t->preview)DrawIconEx(dc,px(124),px(231),vIcon(),px(48),px(48),0,NULL,DI_NORMAL);
        else textAt(dc,tourBox(96,234,300,32),font,UI(612),muted,0);
        textAt(dc,tourBox(32,306,576,32),bold,t->added?UI(622):UI(621),teal,0);
        textAt(dc,tourBox(32,341,576,36),font,UI(623),muted,0);
    }else{
        textAt(dc,tourBox(32,99,576,32),bold,UI(605),ink,0);
        textAt(dc,tourBox(32,213,576,34),bold,UI(84),ink,0);
        if(!t->offer)textAt(dc,tourBox(32,253,576,50),font,UI(568),teal,0);
        tourText(dc,tourBox(32,328,576,52),UI(624));
    }
    box(dc,tourBox(32,389,576,1),edge,0);
}
static void tourButton(Tour *t,int i,const WCHAR *text,int x,int y,int width)
{
    HWND b=t->button[i];
    SetWindowTextW(b,text);
    MoveWindow(b,px(x),px(y),px(width),px(40),FALSE);
    ShowWindow(b,SW_SHOWNA);
    InvalidateRect(b,NULL,FALSE);
}
static void tourResults(Tour *t)
{
    const WCHAR *folders[]={UI(278),UI(279),UI(281)};
    WCHAR term[96];GetWindowTextW(t->edit,term,96);
    t->matches=0;
    for(int i=0;i<3;i++)
        if(!*term || StrStrIW(folders[i],term)){
            int n=t->matches++;
            tourButton(t,n,folders[i],32,195+n*46,576);
        }
    for(int i=t->matches;i<3;i++)ShowWindow(t->button[i],SW_HIDE);
    t->selected=0;
    InvalidateRect(t->h,NULL,FALSE);
}
static void tourPage(Tour *t)
{
    for(int i=0;i<10;i++)ShowWindow(t->button[i],SW_HIDE);
    ShowWindow(t->edit,t->page?SW_HIDE:SW_SHOWNA);
    if(!t->page)tourResults(t);
    if(t->page==1)tourButton(t,3,t->added?UI(208):UI(620),382,218,206);
    if(t->page==2){
        for(int i=0;i<3;i++)tourButton(t,4+i,UI(606+i),32+i*194,146,188);
        if(t->offer)tourButton(t,7,UI(615),32,258,576);
    }
    tourButton(t,8,t->page?UI(106):UI(618),32,407,168);
    tourButton(t,9,t->page==2?UI(616):UI(619),422,407,186);
    SetFocus(t->page?t->button[9]:t->edit);
    InvalidateRect(t->h,NULL,FALSE);
}
static void tourAction(Tour *t,int i)
{
    if(i==8 && !t->page){PostMessageW(t->h,WM_CLOSE,0,0);return;}
    if(i==9 && t->page==2){t->done=TRUE;ShowWindow(t->h,SW_HIDE);return;}
    if(i==8)t->page--;
    else if(i==9 || i<3)t->page++;
    else if(i==3)t->added=!t->added;
    else if(i==7)t->enable=!t->enable;
    else if(i>=4 && i<=6){
        appearance=i-4;themeRefresh();themeWindow(t->h);
    }
    tourPage(t);
}
static LRESULT CALLBACK tourProc(HWND h,UINT m,WPARAM w,LPARAM l)
{
    Tour *t=(Tour*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(!t)return DefWindowProcW(h,m,w,l);
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
    case WM_PRINTCLIENT:tourDraw(t,(HDC)w);return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);tourDraw(t,dc);EndPaint(h,&ps);return 0;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,panelColor);return (LRESULT)pale;
    case WM_COMMAND:
        if((HWND)l==t->edit && HIWORD(w)==EN_CHANGE)tourResults(t);
        if(LOWORD(w)>=100 && LOWORD(w)<110 && HIWORD(w)==BN_CLICKED)tourAction(t,LOWORD(w)-100);
        return 0;
    case WM_DRAWITEM:{
        DRAWITEMSTRUCT *d=(void*)l;int i=d->CtlID-100;
        BOOL on=(i<3 && i==t->selected) || (i>=4 && i<=6 && i-4==appearance) || (i==7 && t->enable);
        RECT r=d->rcItem;HDC dc=d->hDC;
        FillRect(dc,&r,white);
        box(dc,r,i==9?teal:on?highlight:(d->itemState&ODS_SELECTED)?edge:panelColor,12);
        WCHAR title[200];GetWindowTextW(d->hwndItem,title,200);
        if(i<3 || i==7) {
            sym(dc,tourBox(8,0,38,40),i==7?(on?0xe73d:0xe739):0xe8b7,teal);
            r.left+=px(52);
        }
        textAt(dc,r,on || i==9?bold:font,title,i==9?surface:on?teal:ink,i<3 || i==7?DT_LEFT:DT_CENTER);
        if(d->itemState&ODS_FOCUS){InflateRect(&r,-4,-4);DrawFocusRect(dc,&r);}
        return TRUE;
    }}
    return DefWindowProcW(h,m,w,l);
}
static void welcome(void)
{
    Tour t={.original=appearance};
    int saved=vLogin(0,0);
    t.offer=!vEnabled(1) && !(saved>=0 && (saved&1));
    WNDCLASSW cls={.lpfnWndProc=tourProc,.hInstance=GetModuleHandleW(NULL),.lpszClassName=L"VeyndirWelcome",
        .hIcon=vIcon(),.hCursor=LoadCursorW(NULL,IDC_ARROW)};
    RegisterClassW(&cls);
    RECT owner,rc=tourBox(0,0,640,470);GetWindowRect(win,&owner);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_POPUP|WS_CLIPCHILDREN;
    AdjustWindowRect(&rc,style,FALSE);
    int w=rc.right-rc.left,h=rc.bottom-rc.top;
    t.h=CreateWindowExW(WS_EX_COMPOSITED|WS_EX_DLGMODALFRAME,cls.lpszClassName,UI(609),style,
        (owner.left+owner.right-w)/2,(owner.top+owner.bottom-h)/2,w,h,win,NULL,cls.hInstance,NULL);
    if(!t.h)return;
    t.heading=CreateFontW(-px(23),0,0,0,650,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    t.edit=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,px(80),px(156),px(510),px(24),t.h,(HMENU)15,cls.hInstance,NULL);
    SendMessageW(t.edit,WM_SETFONT,(WPARAM)font,0);
    SendMessageW(t.edit,EM_SETCUEBANNER,TRUE,(LPARAM)UI(119));
    SendMessageW(t.edit,EM_SETLIMITTEXT,95,0);
    for(int i=0;i<10;i++) t.button[i]=CreateWindowW(L"BUTTON",L"",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,0,0,1,1,t.h,(HMENU)(INT_PTR)(100+i),cls.hInstance,NULL);
    SetWindowLongPtrW(t.h,GWLP_USERDATA,(LONG_PTR)&t);
    themeWindow(t.h);
    EnableWindow(win,FALSE);
    ShowWindow(t.h,SW_SHOW);tourPage(&t);
    MSG msg;
    while(IsWindowVisible(t.h)){
        int result=GetMessageW(&msg,NULL,0,0);
        if(result<=0){if(!result)PostQuitMessage((int)msg.wParam);break;}
        if(msg.message==WM_KEYDOWN && (msg.hwnd==t.h || IsChild(t.h,msg.hwnd))){
            int k=(int)msg.wParam;
            if(k==VK_ESCAPE){break;}
            if(!t.page && (k==VK_UP || k==VK_DOWN) && t.matches){
                t.selected=(t.selected+t.matches+(k==VK_UP?-1:1))%t.matches;
                for(int i=0;i<t.matches;i++)InvalidateRect(t.button[i],NULL,FALSE);
                SetFocus(t.edit);continue;
            }
            if(k==VK_RETURN){
                int id=GetDlgCtrlID(msg.hwnd);
                if(msg.hwnd!=t.edit || t.matches)tourAction(&t,id>=100 && id<110?id-100:9);
                continue;
            }
            if(t.page==1 && k==VK_SPACE){
                if(GetKeyState(VK_CONTROL)<0)tourAction(&t,3);
                else {t.preview=!t.preview;InvalidateRect(t.h,NULL,FALSE);}
                continue;
            }
        }
        if(!IsDialogMessageW(t.h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    EnableWindow(win,TRUE);DestroyWindow(t.h);DeleteObject(t.heading);SetActiveWindow(win);
    saveNumber(L"WelcomeSeen",1);
    if(t.done){
        if(t.original!=appearance)themeSave(appearance);
        if(t.offer && t.enable && !vEnabled(1))vToggle(1);
    }else if(t.original!=appearance){appearance=t.original;themeRefresh();}
}
