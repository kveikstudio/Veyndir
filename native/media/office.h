#pragma once
extern int lx_office_type(const WCHAR *,size_t);
extern WCHAR *lx_office_preview(const WCHAR *,size_t);
static int officeType(const WCHAR *path){return lx_office_type(path,wcslen(path));}
static WCHAR *officePreview(const WCHAR *path){return lx_office_preview(path,wcslen(path)+1);}
