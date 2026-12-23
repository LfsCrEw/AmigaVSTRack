// gui_prova.cpp - fotografa la finestrella e le impostazioni in due BMP e prova "Riavvia" (senza schermo, in Wine).
#include "../Sorgenti/gui_win.cpp"
static void salva(HWND h, const char *nome) {
    RECT r; GetWindowRect(h, &r); int w = r.right - r.left, a = r.bottom - r.top;
    BITMAPINFO i{}; i.bmiHeader.biSize = sizeof i.bmiHeader; i.bmiHeader.biWidth = w; i.bmiHeader.biHeight = -a; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32;
    void *px; HDC d = CreateCompatibleDC(nullptr); HBITMAP b = CreateDIBSection(d, &i, 0, &px, nullptr, 0); SelectObject(d, b);
    // i controlli si disegnano uno per uno: Wine senza schermo non compone le finestre
    SendMessageW(h, WM_PRINT, (WPARAM)d, PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND);
    for (HWND k = GetWindow(h, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) {
        RECT c; GetWindowRect(k, &c); SaveDC(d); SetViewportOrgEx(d, c.left - r.left, c.top - r.top, nullptr); IntersectClipRect(d, 0, 0, c.right - c.left, c.bottom - c.top);
        SendMessageW(k, WM_PRINT, (WPARAM)d, PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN); RestoreDC(d, -1);
    }
    GdiFlush();
    BITMAPFILEHEADER f{}; f.bfType = 0x4D42; f.bfOffBits = sizeof f + sizeof i.bmiHeader; f.bfSize = f.bfOffBits + (DWORD)(w * a * 4);
    FILE *o = fopen(nome, "wb"); fwrite(&f, sizeof f, 1, o); fwrite(&i.bmiHeader, sizeof i.bmiHeader, 1, o); fwrite(px, 4, (size_t)(w * a), o); fclose(o);
}
static struct Parti { Parti() {
    if (wcsstr(GetCommandLineW(), L"--aspetta")) { FILE *f = fopen("ripartito.txt", "w"); fputs(stretto(GetCommandLineW()).c_str(), f); fclose(f); ExitProcess(0); }
    std::thread([] {
        dormi(4); for (int k = 0; k < 60; k++) scriviLog(fmt("riga di prova %d", k)); dormi(1.5);
        salva(finestra, "gui.bmp");
        KillTimer(finestra, 1); problema = "AudioGridderServer gira da AMMINISTRATORE: sull'Amiga la finestra dei plugin non si vede o non risponde ai clic.\r\nChiuderlo e riaprirlo senza \"Esegui come amministratore\".";
        SetWindowTextW(avvisoW, largo(problema).c_str()); ShowWindow(avvisoW, SW_SHOW); disponi(); dormi(0.5);
        RECT ra, rs; GetWindowRect(avvisoW, &ra); GetWindowRect(statoW, &rs); FILE *f = fopen("avviso.txt", "w"); fprintf(f, "visibile %d, avviso %ld..%ld, stato da %ld\n", IsWindowVisible(avvisoW), ra.top, ra.bottom, rs.top); fclose(f);
        salva(finestra, "gui2.bmp");
        PostMessageW(finestra, WM_COMMAND, ID_IMPO, 0); dormi(1); salva(impoW, "impo.bmp");
        SetWindowTextW(GetDlgItem(impoW, ID_SERVER), L"192.168.1.5"); dormi(0.3); salva(impoW, "impo2.bmp");
        PostMessageW(impoW, WM_COMMAND, ID_ANNULLA, 0); dormi(0.3); PostMessageW(finestra, WM_COMMAND, ID_RIAVVIA, 0);
    }).detach();
} } parti;
