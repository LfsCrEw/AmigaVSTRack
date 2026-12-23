// foto_prova.cpp - ritaglio e tendine di plugin_win.cpp, con la finestra finta nello stesso programma (il file deve chiamarsi
// AudioGridderProva.exe). Immagini: PNG e JPEG con WIC li prova chi ha Windows.
#include "../Sorgenti/finestra.h"
#include <windows.h>
#include <cstdio>
static HWND tendina;
static void dipingi(HWND h, HDC d) {
    auto r = [d](RECT q, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(d, &q, b); DeleteObject(b); };
    if (h == tendina) { r({0, 0, 60, 40}, RGB(9, 8, 7)); return; }
    r({0, 0, 402, 328}, RGB(255, 0, 255)); r({1, 27, 401, 327}, RGB(10, 200, 30)); r({1, 27, 11, 37}, RGB(250, 1, 2)); r({391, 317, 401, 327}, RGB(1, 2, 250));
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAINT) { PAINTSTRUCT p; dipingi(h, BeginPaint(h, &p)); EndPaint(h, &p); return 0; }
    if (m == WM_PRINT || m == WM_PRINTCLIENT) { dipingi(h, (HDC)w); return 0; }
    return DefWindowProcW(h, m, w, l);
}
int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    static std::atomic<HWND> h{nullptr};
    avviaFilo([] {
        WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"P"; RegisterClassW(&c);
        h = CreateWindowExW(WS_EX_APPWINDOW, L"P", L"Sint", WS_POPUP | WS_VISIBLE, 200, 150, 402, 328, nullptr, nullptr, c.hInstance, nullptr);
        MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) {
            if (m.message == WM_APP) tendina = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"P", L"menu", WS_POPUP | WS_VISIBLE, 301, 277, 60, 40, nullptr, nullptr, c.hInstance, nullptr);
            DispatchMessageW(&m);
        }
    });
    for (int k = 0; k < 200 && !(h && IsWindowVisible(h)); k++) dormi(0.1);       // un Wine appena avviato e' lento
    dormi(1);
    int mw = 400, mh = 300, male = 0;
    auto p = creaPluginLocale("Sint", [&](int &w, int &a) { w = mw; a = mh; });
    Quadro q;
    auto px = [&q](int x, int y) { if (x >= q.w || y >= q.h) return -1; auto b = &q.px[(size_t)(y * q.w + x) * 4]; return (b[2] << 16) | (b[1] << 8) | b[0]; };
    auto ok = [&male](bool c, const char *t) { if (!c) male++; printf("%s %s\n", c ? "ok " : "NO ", t); };
    ok(p->foto(q) && q.w == 400 && q.h == 300 && px(0, 0) == 0xFA0102 && px(10, 10) == 0x0AC81E && px(399, 299) == 0x0102FA, "ritaglio con la misura di AudioGridder");
    ok(px(100, 100) == 0x0AC81E, "niente tendina");
    PostMessageW(h, WM_APP, 0, 0); dormi(0.5);
    ok(p->foto(q) && px(100, 100) == 0x090807 && px(159, 139) == 0x090807 && px(160, 140) == 0x0AC81E && px(99, 100) == 0x0AC81E, "tendina sopra il plugin, al posto giusto");
    mw = 0; dormi(1.5); ok(p->foto(q) && q.w == 400 && q.h == 300 && px(0, 0) == 0xFA0102, "senza misura: bordi di serie");
    mw = 900; ok(p->foto(q) && q.w == 400, "misura assurda: bordi di serie");
    auto righe = [] { int n = 0; for (auto &x : logCopia()) if (x.find("NESSUNA IMMAGINE") != std::string::npos) { n++; printf("    %s\n", x.c_str()); } return n; };
    auto no = creaPluginLocale("Non esiste", [](int &, int &) {});
    for (int k = 0; k < 10; k++) { no->foto(q); dormi(0.2); }
    ok(righe() == 0, "finestra assente da 2 s: ancora niente righe");
    for (int k = 0; k < 20; k++) { no->foto(q); dormi(0.2); }
    ok(righe() == 1, "finestra assente da 6 s: UNA riga");
    printf("%d sbagliati\n", male); fflush(stdout); ExitProcess((UINT)male);
}
