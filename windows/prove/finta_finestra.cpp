// finta_finestra.cpp - fa da finestra di un plugin JUCE (compilato come AudioGridderServer.exe, solo per le prove in Wine):
// senza barra di Windows, titolo "Sint", bordo 1, barra disegnata 27, dentro 400x300. Scrive in un file i clic e i tasti.
#include <windows.h>
#include <windowsx.h>
#include <cstdio>
static FILE *f; static int k;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto sc = [&](const char *t, int a, int b) { fprintf(f, "%s %d %d\n", t, a, b); fflush(f); };
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT p; HDC d = BeginPaint(h, &p); RECT r{0, 0, 402, 328};
        auto riempi = [d](RECT q, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(d, &q, b); DeleteObject(b); };
        riempi(r, RGB(255, 0, 255));                                        // barra e bordo: non devono arrivare all'Amiga
        riempi({1, 27, 401, 327}, RGB(10, 200, 30));
        riempi({1, 27, 11, 37}, RGB(250, 1, 2));                            // angolo in alto a sinistra del plugin
        riempi({1 + k % 350, 127, 21 + k % 350, 147}, RGB(0, 0, 255));
        EndPaint(h, &p); return 0;
    }
    case WM_TIMER: if (w == 2) { DestroyWindow(h); return 0; } k += 3; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN: sc("giu", GET_X_LPARAM(l) - 1, GET_Y_LPARAM(l) - 27); SetCapture(h); SetFocus(h); return 0;
    case WM_LBUTTONUP: sc("su", GET_X_LPARAM(l) - 1, GET_Y_LPARAM(l) - 27); ReleaseCapture(); return 0;
    case WM_MOUSEMOVE: if (w & MK_LBUTTON) sc("trascina", GET_X_LPARAM(l) - 1, GET_Y_LPARAM(l) - 27); return 0;
    case WM_RBUTTONDOWN: sc("destro", GET_X_LPARAM(l) - 1, GET_Y_LPARAM(l) - 27); return 0;
    case WM_MOUSEWHEEL: sc("rotella", GET_WHEEL_DELTA_WPARAM(w), (int)(w & 0xFFFF)); return 0;
    case WM_CHAR: sc("testo", (int)w, 0); return 0;
    case WM_KEYDOWN: sc("tasto", (int)w, GetKeyState(VK_CONTROL) < 0); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
int WINAPI WinMain(HINSTANCE i, HINSTANCE, LPSTR a, int) {
    f = fopen(a, "w"); if (!f) return 1;
    SetProcessDPIAware();
    WNDCLASSW c{}; c.hInstance = i; c.lpfnWndProc = proc; c.lpszClassName = L"JUCE_prova"; RegisterClassW(&c);
    HWND h = CreateWindowExW(WS_EX_APPWINDOW, c.lpszClassName, L"Sint", WS_POPUP | WS_VISIBLE, 200, 150, 402, 328, nullptr, nullptr, i, nullptr);
    SetTimer(h, 1, 40, nullptr); SetTimer(h, 2, 70000, nullptr);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
