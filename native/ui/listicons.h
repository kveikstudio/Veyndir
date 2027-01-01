extern HIMAGELIST lx_list_icons(int,int);
static HIMAGELIST makeIcons(int w,int h){return lx_list_icons(w,h);}
static void addListIcons(HWND target)
{
    HIMAGELIST icons=makeIcons(px(30),px(32));
    if(icons) ListView_SetImageList(target,icons,LVSIL_SMALL);
}
