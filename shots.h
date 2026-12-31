// Test-only window snapshots of the real controls. No desktop capture.
#include <stdio.h>
static void snapshot(HWND h, const char *file)
{
    RECT r;
    GetClientRect(h, &r);
    int w = r.right, b = r.bottom;
    HDC src = GetDC(h), dc = CreateCompatibleDC(src);
    BITMAPINFO bi = {0};
    bi.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), w, -b, 1, 32, BI_RGB};
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(src, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(dc, bmp);
    if (h == win)
        paintBase(h, dc);
    else
        SendMessageW(h, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT | PRF_ERASEBKGND);
    for (HWND ctrl = GetWindow(h, GW_CHILD); ctrl; ctrl = GetWindow(ctrl, GW_HWNDNEXT))
    {
        if (!(GetWindowLongW(ctrl, GWL_STYLE) & WS_VISIBLE))
            continue;
        RECT c;
        GetWindowRect(ctrl, &c);
        MapWindowPoints(HWND_DESKTOP, h, (POINT *)&c, 2);
        int state = SaveDC(dc);
        IntersectClipRect(dc, c.left, c.top, c.right, c.bottom);
        SetViewportOrgEx(dc, c.left, c.top, NULL);
        SendMessageW(ctrl, WM_PRINT, (WPARAM)dc, PRF_CLIENT | PRF_CHILDREN | PRF_ERASEBKGND | PRF_NONCLIENT);
        RestoreDC(dc, state);
    }
    GdiFlush();
    FILE *f = fopen(file, "wb");
    BITMAPFILEHEADER hdr = {0x4d42, 54 + w * b * 4, 0, 0, 54};
    fwrite(&hdr, 14, 1, f);
    fwrite(&bi.bmiHeader, 40, 1, f);
    fwrite(bits, w * b * 4, 1, f);
    fclose(f);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(h, src);
}
static void diagnostics(void)
{
    static int phase = 0, ticks = 0;
    if (++ticks > 300)
    {
        PostQuitMessage(0);
        return;
    }
    if (pending || ticks < 10)
        return;
    switch (phase)
    {
    case 0:
        selectName(L"Reisefotos", 0);
        post(22);
        phase++;
        break;
    case 1:
        if (TabCtrl_GetItemCount(tabs) != 2)
            return;
        post(50);
        phase++;
        break;
    case 2:
        if (!gallery)
            return;
        selectName(L"Bild 10.jpg", 0);
        snapshot(win, "Screenshots/load.bmp");
        phase++;
        break;
    case 3:
        if (ticks < 45)
            return;
        lx_action(71);
        snapshot(win, "Screenshots/Galerie.bmp");
        post(51);
        phase++;
        break;
    case 4:
        if (!previewWindow || !previewReady)
            return;
        snapshot(previewWindow, "Screenshots/Vorschau.bmp");
        previewClose();
        post(1000);
        phase++;
        break;
    case 5:
        if (gallery || pending || TabCtrl_GetCurSel(tabs) != 0)
            return;
        selectName(L"Reisemappe.zip", 0);
        summary();
        lx_action(71);
        snapshot(win, "Screenshots/Details.bmp");
        post(51);
        phase++;
        break;
    case 6:
        if (!previewWindow || !previewReady)
            return;
        snapshot(previewWindow, "Screenshots/Archiv.bmp");
        previewClose();
        post(21);
        phase++;
        break;
    case 7:
        if (TabCtrl_GetItemCount(tabs) != 1)
            return;
        post(26);
        phase++;
        break;
    case 8:
        if (TabCtrl_GetItemCount(tabs) != 2)
            return;
        FILE *f = fopen("Screenshots/check.txt", "w");
        fprintf(f, "tabs=%d; hidden=%d; cloud=%d/%d/%d; selected=%d; rows=%d\n", TabCtrl_GetItemCount(tabs), flags & 1,
                lx_cloud(0x1000, 1), lx_cloud(0x80000, 1), lx_cloud(0, 9), selected(), visible);
        fclose(f);
        qOpen();
        SetWindowTextW(qe, L"Reise");
        KillTimer(qp, 1);
        KillTimer(qp, 3);
        qUpdate();
        phase++;
        break;
    case 9:
        if (!qContent)
            return;
        snapshot(qp, "Screenshots/Schnellpfad.bmp");
        qClose();
        phase++;
        post(72);
        break;
    case 10:
        if (!shelfWindow)
            return;
        snapshot(shelfWindow, "Screenshots/Ablage.bmp");
        PostMessageW(shelfWindow, WM_CLOSE, 0, 0);
        KillTimer(win, 4);
        PostQuitMessage(0);
        break;
    }
}
