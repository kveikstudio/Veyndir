#pragma once
// The codec entry points still use native COM interfaces.
BYTE *lx_thumb_decode(int movie, const WCHAR *path, int *w, int *h, U *seconds)
{
    return movie ? thumbVideo(path,168,118,w,h,seconds) : thumbPdf(path,168,118,w,h);
}

extern void lx_thumb_child(void);
extern BYTE *lx_thumb_isolated(const WCHAR *,size_t,int,int *,int *,U *);

static void thumbChild(void) { lx_thumb_child(); }
static BYTE *thumbIsolated(const WCHAR *path,int movie,int *w,int *h,U *seconds)
{
    return lx_thumb_isolated(path,wcslen(path)+1,movie,w,h,seconds);
}
