// Two generic list icons. Avoid initializing shell icon handlers on the first frame.
// Coordinates in quarter pixels, premultiplied BGRA, independent of the window theme.
extern void lx_icon_pixels(DWORD *,size_t,int,int,int);
static HIMAGELIST makeIcons(int w,int h)
{
    HIMAGELIST icons=ImageList_Create(w,h,ILC_COLOR32,2,0);
    if(!icons)return NULL;
    BITMAPINFO bi={0};
    bi.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
    DWORD *bits=NULL;
    HBITMAP image=CreateDIBSection(NULL,&bi,DIB_RGB_COLORS,(void**)&bits,NULL,0);
    if(!image){ImageList_Destroy(icons);return NULL;}
    for(int file=0;file<=1;file++){
        lx_icon_pixels(bits,(size_t)w*h,w,h,file);
        ImageList_Add(icons,image,NULL);
    }
    DeleteObject(image);
    return icons;
}
static void addListIcons(HWND target)
{
    HIMAGELIST icons=makeIcons(px(30),px(32));
    if(icons) ListView_SetImageList(target,icons,LVSIL_SMALL);
}
