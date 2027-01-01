#pragma once
// Convert native buffers into borrowed Blood slices without copying pixels.
extern void lx_folder_cover(DWORD *,size_t,int,int,const DWORD *,size_t,int,const DWORD *,size_t,int);
void lx_thumb_slices(DWORD *dst,int w,int h,DWORD *a,int aw,int ah,DWORD *b,int bw,int bh)
{
    lx_folder_cover(dst,w*h,w,h,a,aw*ah,aw,b,bw*bh,bw);
}
