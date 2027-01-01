#pragma once
extern HRESULT lx_pdf_render(const WCHAR *,size_t,UINT,UINT *,UINT *,BYTE **,UINT *);
static HRESULT pdfRender(const WCHAR *path,UINT pageIndex,UINT *width,UINT *height,BYTE **pixels,UINT *pageCount)
{
    return lx_pdf_render(path,wcslen(path)+1,pageIndex,width,height,pixels,pageCount);
}
