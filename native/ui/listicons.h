// Two generic list icons. Avoid initializing shell icon handlers on the first frame.
// Coordinates in quarter pixels, premultiplied BGRA, independent of the window theme.
static unsigned iconSample(int x,int y,int file)
{
    if(file) {
        if(x<22 || y<14 || x>=98 || y>=114 || x-y>59)return 0;
        if(x<26 || y<18 || x>=94 || y>=110 || x-y>55)return 0xff8293a5;
        if(x>=70 && y<42)return 0xffb3c9dc;
        if(x>=38 && x<82 && y>=54 && y<92 && (y-54)%15<5)return 0xff8198ad;
        return 0xffedf5fc;
    }
    if(x<8 || x>=112 || y<24 || y>=104)return 0;
    int dy=min(y-24,103-y),dx=min(x-8,111-x);
    if(dx<8 && dy<8 && (8-dx)*(8-dx)+(8-dy)*(8-dy)>64)return 0;
    if(y<36 && x>46+y-24)return 0;
    if(y<52 && x<66-y+52)return 0xffe89014;
    if(y<52 && y>=44)return 0xfffff1bf;
    if(y<52)return 0xffe89014;
    return 0xffff0000u | ((215-(y-52)*3/4)<<8) | (85-(y-52));
}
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
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            unsigned a=0,r=0,g=0,b=0;
            for(int j=0;j<4;j++)for(int i=0;i<4;i++){
                unsigned c=iconSample((4*x+i)*30/w,(4*y+j)*32/h,file);
                a+=c>>24;r+=(c>>16)&255;g+=(c>>8)&255;b+=c&255;
            }
            bits[y*w+x]=((a/16)<<24)|((r/16)<<16)|((g/16)<<8)|(b/16);
        }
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
