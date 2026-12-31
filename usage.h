#pragma once

// On-demand view of the existing size jobs. Keep only the largest entries and
// one aggregate, even for very large directories. No new scans or bitmaps.
enum { USAGE_TOP = 10, USAGE_ACTION = 82 };
static HWND usageWindow;
typedef struct
{
    int id, partial;
    U value;
    RECT tile, line;
} UsageBox;
typedef struct
{
    UsageBox items[USAGE_TOP+1];
    LONG serial;
    int n, nboxes, current, action, incomplete, seen, left, loadingNow;
    U total;
} UsagePanel;

static void usageRank(UsagePanel *p)
{
    int prev = p->n ? p->items[p->current].id : -1;
    p->n = p->incomplete = p->current = 0;
    p->total = 0;
    p->seen = count;
    p->left = pending;
    p->loadingNow = loading;
    for (int i=0; i<count; i++)
    {
        Row *r=rows[i];
        if (r->state == 2 || r->state == 3) p->incomplete++;
        if (r->state == 1 || r->state == 3 || !r->bytes) continue;
        p->total += r->bytes;
        if (p->n == USAGE_TOP && r->bytes <= p->items[USAGE_TOP-1].value) continue;
        int at=p->n;
        while (at && r->bytes>p->items[at-1].value)
        {
            p->items[at]=p->items[at-1];
            at--;
        }
        p->items[at]=(UsageBox){.id=i,.partial=r->state==2,.value=r->bytes};
        if(p->n<USAGE_TOP) p->n++;
    }
    U other=p->total;
    for (int i=0; i<p->n; i++)
    {
        other-=p->items[i].value;
        if(p->items[i].id==prev) p->current=i;
    }
    p->nboxes=p->n;
    if(other) p->items[p->nboxes++]=(UsageBox){.id=-1,.value=other};
}

// Recursively split along the longer axis near the halfway point in bytes.
static void usageTiles(UsageBox *v,int n,U sum,RECT area)
{
    if(!n) return;
    if(n==1) { v->tile=area; return; }
    int k=1;
    U part=v[0].value;
    while(k<n-1 && part<sum/2 && sum-2*part>v[k].value) part+=v[k++].value;
    RECT a=area,b=area;
    int w=area.right-area.left,h=area.bottom-area.top;
    double ratio=(double)part/(double)sum;
    if(w>=h) a.right=b.left=area.left+(int)(w*ratio+0.5);
    else a.bottom=b.top=area.top+(int)(h*ratio+0.5);
    usageTiles(v,k,part,a);
    usageTiles(v+k,n-k,sum-part,b);
}
static void usageLabel(HDC dc,RECT r,const WCHAR *s,HFONT face,COLORREF color,UINT align)
{
    SelectObject(dc,face);
    SetTextColor(dc,color);
    DrawTextW(dc,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
}
static void usagePaint(HWND h, HDC dc, UsagePanel *p)
{
    static const COLORREF shades[]={
        RGB(0,104,97),RGB(24,92,139),RGB(95,75,142),RGB(146,75,51),RGB(50,102,75),
        RGB(36,116,132),RGB(79,94,152),RGB(129,72,111),RGB(139,96,39),RGB(72,106,108),RGB(96,105,116)};
    COLORREF paper=surface;
    RECT rc;
    GetClientRect(h,&rc);
    int w=rc.right,y=rc.bottom,g=px(20),split=w*54/100,top=px(92),bottom=y-px(81);
    HBRUSH brush=GetStockObject(DC_BRUSH);
    int saved=SaveDC(dc);
    SetBkMode(dc,TRANSPARENT);
    SetDCBrushColor(dc,paper);
    FillRect(dc,&rc,brush);
    WCHAR size[64],text[512];
    pretty(p->total,size);
    fmt(text,UI(0), (p->left||p->loadingNow||p->incomplete)?L"≥ ":L"",size,p->seen);
    usageLabel(dc,(RECT){g,px(12),split,px(45)},text,bold,ink,DT_LEFT);
    usageLabel(dc,(RECT){split,px(12),w-g,px(45)},UI(3),font,muted,DT_RIGHT);
    usageLabel(dc,(RECT){g,px(45),w-g,top-px(12)},cwd,font,muted,DT_PATH_ELLIPSIS);
    RECT map={g,top,split-px(12),bottom};
    usageTiles(p->items,p->nboxes,p->total,map);
    if(!p->n)
        usageLabel(dc,map,p->loadingNow||p->left ? UI(4) : UI(5),font,muted,DT_CENTER);
    for(int i=0;i<p->nboxes;i++)
    {
        UsageBox *item=&p->items[i];
        RECT t=item->tile;
        const WCHAR *name=item->id<0 ? UI(6) : rows[item->id]->name;
        COLORREF color=item->id<0 ? shades[USAGE_TOP]:shades[i];
        pretty(item->value,size);
        unsigned per=(unsigned)((double)item->value*1000/(double)p->total+0.5);
        fmt(text,L"%s%s  ·  %u,%u %%",item->partial?L"≥ ":L"",size,per/10,per%10);
        InflateRect(&t,-px(1),-px(1));
        if(!IsRectEmpty(&t))
        {
            SetDCBrushColor(dc,color);
            FillRect(dc,&t,brush);
            if(i==p->current)
            {
                InflateRect(&t,-px(3),-px(3));
                SetDCBrushColor(dc,paper);
                FrameRect(dc,&t,brush);
            }
            InflateRect(&t,-px(8),-px(6));
            if(t.right-t.left>px(44) && t.bottom-t.top>=px(18))
            {
                SIZE measure={0};
                SelectObject(dc,bold);
                GetTextExtentPoint32W(dc,name,(int)wcslen(name),&measure);
                if(measure.cx<=t.right-t.left || t.right-t.left>=px(90))
                    usageLabel(dc,(RECT){t.left,t.top,t.right,t.top+px(20)},name,bold,RGB(255,255,255),DT_LEFT);
                if(t.bottom-t.top>=px(43))
                {
                    SelectObject(dc,font);
                    GetTextExtentPoint32W(dc,text,(int)wcslen(text),&measure);
                    const WCHAR *detail=text;
                    if(measure.cx>t.right-t.left) {
                        detail=size;
                        GetTextExtentPoint32W(dc,size,(int)wcslen(size),&measure);
                    }
                    if(measure.cx<=t.right-t.left)
                        usageLabel(dc,(RECT){t.left,t.top+px(22),t.right,t.top+px(43)},detail,font,RGB(255,255,255),DT_LEFT);
                }
            }
        }
        int step=(bottom-top)/(USAGE_TOP+1);
        RECT line={split,top+step*i,w-g,top+step*(i+1)};
        item->line=line;
        if(i==p->current)
        {
            SetDCBrushColor(dc,highlight);
            FillRect(dc,&line,brush);
        }
        int mid=(line.top+line.bottom)/2;
        SetDCBrushColor(dc,color);
        FillRect(dc,&(RECT){split+px(8),mid-px(5),split+px(18),mid+px(5)},brush);
        usageLabel(dc,(RECT){split+px(25),line.top,w-g-px(162),line.bottom},name,i==p->current?bold:font,ink,DT_LEFT);
        usageLabel(dc,(RECT){w-g-px(162),line.top,w-g-px(6),line.bottom},text,font,muted,DT_RIGHT);
    }
    fmt(text,UI(8),
        p->loadingNow?UI(9):L"",p->left,p->incomplete,
        (flags&1)?L"":UI(10));
    usageLabel(dc,(RECT){g,bottom+px(7),w-g,y-px(41)},text,font,muted,DT_LEFT);
    usageLabel(dc,(RECT){g,y-px(41),w-g,y-px(10)},
        UI(11),font,ink,DT_LEFT);
    RestoreDC(dc,saved);
}
static LRESULT CALLBACK usageProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    UsagePanel *p=(UsagePanel *)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(m==WM_NCCREATE)
    {
        p=((CREATESTRUCTW *)l)->lpCreateParams;
        SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)p);
    }
    if(!p) return DefWindowProcW(h,m,w,l);
    if(p->serial!=generation && m!=WM_NCDESTROY && m!=WM_DESTROY && m!=WM_CLOSE)
    {
        PostMessageW(h,WM_CLOSE,0,0);
        return DefWindowProcW(h,m,w,l);
    }
    switch(m)
    {
    case WM_TIMER:
        if(p->seen!=count || p->left!=pending || p->loadingNow!=loading)
        {
            usageRank(p);
            RedrawWindow(h,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
        }
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT: usagePaint(h,(HDC)w,p); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(h,&ps);
        usagePaint(h,dc,p);
        EndPaint(h,&ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        POINT q={(short)LOWORD(l),(short)HIWORD(l)};
        for(int i=0;i<p->n;i++)
            if(PtInRect(&p->items[i].tile,q) || PtInRect(&p->items[i].line,q))
            {
                if(m==WM_LBUTTONDBLCLK && p->current==i) { p->action=1; DestroyWindow(h); }
                else { p->current=i; InvalidateRect(h,NULL,FALSE); }
                break;
            }
        return 0;
    }
    case WM_KEYDOWN:
        if(w==VK_ESCAPE || w==VK_BACK || (w==VK_RETURN && p->n))
        {
            p->action=w==VK_BACK?2:w==VK_RETURN?1:0;
            DestroyWindow(h);
        }
        else if(p->n && (w==VK_DOWN || w==VK_UP))
        {
            p->current=(p->current+p->n+(w==VK_DOWN?1:-1))%p->n;
            InvalidateRect(h,NULL,FALSE);
        }
        return 0;
    }
    return DefWindowProcW(h,m,w,l);
}

static void usageOpen(void)
{
    if(busy) return;
    if(searchMode) { issue(UI(12)); return; }
    if(!(flags&2) && MessageBoxW(win,UI(13),L"Veyndir",MB_YESNO)==IDYES)
    {
        post(25);
        return;
    }
    UsagePanel panel={.serial=generation};
    usageRank(&panel);
    WNDCLASSW cls={.style=CS_DBLCLKS,.lpfnWndProc=usageProc,.hInstance=GetModuleHandleW(NULL),
        .hCursor=LoadCursorW(NULL,IDC_ARROW),.lpszClassName=L"VeyndirUsage"};
    RegisterClassW(&cls);
    RECT owner;
    GetWindowRect(win,&owner);
    MONITORINFO mi={.cbSize=sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
    RECT a=mi.rcWork;
    int width=min(px(984),a.right-a.left),height=min(px(632),a.bottom-a.top);
    int x=max(a.left,min(a.right-width,(owner.left+owner.right-width)/2));
    int y=max(a.top,min(a.bottom-height,(owner.top+owner.bottom-height)/2));
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,UI(16),
        WS_CAPTION|WS_SYSMENU|WS_POPUP,x,y,width,height,win,NULL,cls.hInstance,&panel);
    if(!h) return;
    usageWindow=h;
    busy=1;
    EnableWindow(win,FALSE);
    SetTimer(h,1,300,NULL);
    themeWindow(h);
    if(IsWindowVisible(win)) ShowWindow(h,SW_SHOW);
    SetFocus(h);
    MSG m;
    while(IsWindow(h))
    {
        BOOL got=GetMessageW(&m,NULL,0,0);
        if(got<=0)
        {
            if(!got) PostQuitMessage((int)m.wParam);
            break;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if(IsWindow(h)) DestroyWindow(h);
    usageWindow=NULL;
    busy=0;
    EnableWindow(win,TRUE);
    SetActiveWindow(win);
    SetFocus(list);
    if(!panel.action || panel.serial!=generation) return;
    if(panel.action==2)
    {
        if(!PathIsRootW(cwd)) { post(3); post(USAGE_ACTION); }
        return;
    }
    int id=panel.items[panel.current].id;
    if(id<0 || id>=count) return;
    Row *r=rows[id];
    if(r->attr & DIR)
    {
        if(SUCCEEDED(join(crumbTarget,cwd,r->name))) { post(8); post(USAGE_ACTION); }
    }
    else
    {
        if(*query) { SetWindowTextW(filter,L""); rebuild(); }
        selectName(r->name,0);
    }
}
