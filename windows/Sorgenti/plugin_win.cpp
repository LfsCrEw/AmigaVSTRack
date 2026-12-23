// plugin_win.cpp - la finestra del plugin su Windows: foto, mouse e tasti veri; immagini WIC; sistema - SkIzZoLFs / LfsCrew - GPL v3
// AudioGridderServer apre il plugin in una finestra JUCE senza barra di Windows (la barra col titolo e' disegnata dentro):
// la si cerca per titolo e programma, si fotografa e si ritaglia il plugin con la misura data da AudioGridder.
#ifdef _WIN32
#include "finestra.h"
#include "sistema.h"
#include "win_testi.h"
#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <map>

#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 2
#endif

static std::string minuscolo(std::string s) { for (auto &c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }
static std::string programmaDi(DWORD pid) {         // percorso del programma, "" se non si puo' sapere
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return "";
    wchar_t p[1024]; DWORD n = 1024;
    std::string r = QueryFullProcessImageNameW(h, 0, p, &n) ? stretto(std::wstring(p, n)) : "";
    CloseHandle(h);
    return r;
}
static std::string nomeDi(DWORD pid) {              // solo il nome del file, anche dei programmi avviati da amministratore
    std::string r;
    HANDLE f = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (f == INVALID_HANDLE_VALUE) return r;
    PROCESSENTRY32W e; e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(f, &e); ok; ok = Process32NextW(f, &e)) if (e.th32ProcessID == pid) { r = minuscolo(stretto(e.szExeFile)); break; }
    CloseHandle(f);
    return r;
}

/// Il programma gira con piu' diritti del Bridge (da amministratore)? Windows allora nega foto della finestra, clic e tasti.
static bool piuAlto(DWORD pid) {
    auto alto = [](HANDLE pr, bool seNonSiSa) {
        HANDLE t; TOKEN_ELEVATION e{}; DWORD n;
        if (!OpenProcessToken(pr, TOKEN_QUERY, &t)) return seNonSiSa;
        bool r = GetTokenInformation(t, TokenElevation, &e, sizeof e, &n) ? e.TokenIsElevated != 0 : seNonSiSa;
        CloseHandle(t);
        return r;
    };
    static const bool io = alto(GetCurrentProcess(), false);
    if (io) return false;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;                   // finito nel frattempo: non e' "piu' alto"
    bool r = alto(h, true);
    CloseHandle(h);
    return r;
}

// ---------------------------------------------------------------- AudioGridderServer acceso? che versione?
bool serverLocaleAcceso(std::string &versione, bool &alto) {
    alto = false;
    static std::map<std::string, std::string> note;                         // percorso -> versione (solo dal filo del server)
    DWORD pid = 0;
    HANDLE f = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (f == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e; e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(f, &e); ok && !pid; ok = Process32NextW(f, &e))
        if (minuscolo(stretto(e.szExeFile)) == "audiogridderserver.exe") pid = e.th32ProcessID;
    CloseHandle(f);
    if (!pid) return false;
    alto = piuAlto(pid);
    std::string p = programmaDi(pid);
    if (p.empty()) return true;
    auto it = note.find(p);
    if (it == note.end()) {
        std::string v; std::wstring w = largo(p); DWORD boh = 0, n = GetFileVersionInfoSizeW(w.c_str(), &boh);
        Byti b(n); VS_FIXEDFILEINFO *i = nullptr; UINT l = 0;
        if (n && GetFileVersionInfoW(w.c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\", (void **)&i, &l) && i && l >= sizeof *i)
            v = fmt("%d.%d.%d", (int)HIWORD(i->dwFileVersionMS), (int)LOWORD(i->dwFileVersionMS), (int)HIWORD(i->dwFileVersionLS));
        it = note.emplace(p, v).first;
    }
    versione = it->second;
    return true;
}

// ---------------------------------------------------------------- scelta di una cartella
static int CALLBACK davantiATutti(HWND h, UINT m, LPARAM, LPARAM) {
    if (m == BFFM_INITIALIZED) { SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); SetForegroundWindow(h); }
    return 0;
}
std::string scegliCartella() {
    if (FAILED(OleInitialize(nullptr))) return "";
    std::wstring t = largo(T("Cartella per le registrazioni (chiesta dall'Amiga)", "Folder for recordings (asked by the Amiga)"));
    wchar_t nome[MAX_PATH] = L"", p[MAX_PATH] = L"";
    BROWSEINFOW b{};
    b.pszDisplayName = nome; b.lpszTitle = t.c_str(); b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; b.lpfn = davantiATutti;
    std::string r;
    if (PIDLIST_ABSOLUTE x = SHBrowseForFolderW(&b)) { if (SHGetPathFromIDListW(x, p)) r = stretto(p); CoTaskMemFree(x); }
    OleUninitialize();
    return r;
}

// ---------------------------------------------------------------- immagini (server su un altro PC)
template <class X> struct Com { X *p = nullptr; ~Com() { if (p) p->Release(); } X *operator->() { return p; } };
bool decodificaImmagine(const Byti &d, Quadro &q) {
    static thread_local struct Inizio { bool ok = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)); ~Inizio() { if (ok) CoUninitialize(); } } com;
    (void)com;
    Com<IWICImagingFactory> f; Com<IWICStream> s; Com<IWICBitmapDecoder> dec; Com<IWICBitmapFrameDecode> fr; Com<IWICFormatConverter> c;
    UINT w = 0, h = 0;
    if (d.empty() || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void **)&f.p))) return false;
    if (FAILED(f->CreateStream(&s.p)) || FAILED(s->InitializeFromMemory(const_cast<BYTE *>(d.data()), (DWORD)d.size()))) return false;
    if (FAILED(f->CreateDecoderFromStream(s.p, nullptr, WICDecodeMetadataCacheOnDemand, &dec.p)) || FAILED(dec->GetFrame(0, &fr.p))) return false;
    if (FAILED(f->CreateFormatConverter(&c.p)) || FAILED(c->Initialize(fr.p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    if (FAILED(c->GetSize(&w, &h)) || w == 0 || h == 0 || w > 8000 || h > 8000) return false;
    q.w = (int)w; q.h = (int)h; q.px.resize((size_t)w * h * 4);
    return SUCCEEDED(c->CopyPixels(nullptr, w * 4, (UINT)q.px.size(), q.px.data()));
}

// ---------------------------------------------------------------- la finestra del plugin
/// Un'immagine in memoria su cui GDI sa disegnare (32 bit, dall'alto in basso).
struct Tela {
    HDC dc = nullptr; HBITMAP bmp = nullptr; HGDIOBJ prima = nullptr; void *px = nullptr; int w = 0, h = 0;
    bool misura(int nw, int nh) {
        if (dc && nw == w && nh == h) return true;
        via();
        BITMAPINFO i{};
        i.bmiHeader.biSize = sizeof i.bmiHeader; i.bmiHeader.biWidth = nw; i.bmiHeader.biHeight = -nh;
        i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32; i.bmiHeader.biCompression = BI_RGB;
        dc = CreateCompatibleDC(nullptr);
        if (!dc) return false;
        bmp = CreateDIBSection(dc, &i, DIB_RGB_COLORS, &px, nullptr, 0);
        if (!bmp) { via(); return false; }
        prima = SelectObject(dc, bmp); w = nw; h = nh;
        return true;
    }
    void via() {
        if (bmp) { SelectObject(dc, prima); DeleteObject(bmp); }
        if (dc) DeleteDC(dc);
        dc = nullptr; bmp = nullptr; px = nullptr; w = h = 0;
    }
    ~Tela() { via(); }
};

static bool daWindows81() {
    static const bool r = [] {
        using Fn = LONG(WINAPI *)(OSVERSIONINFOW *);
        auto f = reinterpret_cast<Fn>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
        OSVERSIONINFOW v{}; v.dwOSVersionInfoSize = sizeof v;
        return f && f(&v) == 0 && (v.dwMajorVersion > 6 || (v.dwMajorVersion == 6 && v.dwMinorVersion >= 3));
    }();
    return r;
}
static double scalaDi(HWND h) {                     // 1 = 96 DPI
    using Fn = UINT(WINAPI *)(HWND);
    static const Fn f = reinterpret_cast<Fn>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
    UINT d = f ? f(h) : 0;
    if (!d) { HDC s = GetDC(nullptr); d = (UINT)GetDeviceCaps(s, LOGPIXELSX); ReleaseDC(nullptr, s); }
    return d >= 48 ? d / 96.0 : 1;
}

class PluginWin : public PluginLocale, public std::enable_shared_from_this<PluginWin> {
public:
    PluginWin(const std::string &t, std::function<void(int &, int &)> m) : titolo(largo(t)), misuraAG(std::move(m)) {}
    ~PluginWin() override { lasciaTutto(); }        // l'Amiga se n'e' andata a meta' di un trascinamento: niente tasti incastrati
    bool foto(Quadro &q) override;
    void mouse(int tipo, double x, double y, int tasti, int rotella) override;
    void tasto(int tipo, int valore, int mod) override;
private:
    const std::wstring titolo;
    const std::function<void(int &, int &)> misuraAG;
    std::atomic<HWND> fin{nullptr}; std::atomic<DWORD> pid{0};
    std::mutex lk;                                  // ritaglio: lo scrive la foto, lo legge il mouse
    int rx = 0, ry = 0; double scala = 1;           // angolo del plugin nella finestra, punti veri per punto mandato
    double tCerca = -1, tTrovata = 0;
    std::atomic<bool> alto{false};                  // il server ha piu' diritti di noi: clic e tasti non arriverebbero
    double tMale = -1; bool dettoMale = false, dettoSchermo = false;        // foto che non riescono (solo dal filo delle foto)
    Tela tela, pezzo, ridotta;                      // solo dal filo delle foto
    std::mutex lkMouse; int premuti = 0, modGiu = 0; bool haPuntatore = false; POINT puntatore{}; int giroRitorno = 0;

    struct Trova { PluginWin *io; HWND r; std::map<DWORD, bool> visti; };
    static BOOL CALLBACK provaUna(HWND h, LPARAM p);
    bool cerca();
    bool dalloSchermo(HWND h, const RECT &r, Tela &t);
    bool unaFoto(HWND h, const RECT &r, Tela &t, bool &schermo, DWORD &errore);
    bool fotoMale(HWND h, const char *cosa, DWORD errore);
    bool inCima(POINT p);
    void alza();
    bool davanti();
    void lasciaTutto();
    static void muovi(POINT p);
    static void bottone(bool destro, bool giu);
    void modificatori(int voluti);
};
std::shared_ptr<PluginLocale> creaPluginLocale(const std::string &t, std::function<void(int &, int &)> m) { return std::make_shared<PluginWin>(t, std::move(m)); }

BOOL CALLBACK PluginWin::provaUna(HWND h, LPARAM p) {                       // dall'alto in basso: vince quella piu' in vista
    auto t = (Trova *)p;
    if (!IsWindowVisible(h)) return TRUE;
    wchar_t b[512]; int n = GetWindowTextW(h, b, 512);
    if (n <= 0 || std::wstring(b, (size_t)n) != t->io->titolo) return TRUE;
    DWORD id = 0; GetWindowThreadProcessId(h, &id);
    auto it = t->visti.find(id);
    if (it == t->visti.end()) it = t->visti.emplace(id, nomeDi(id).compare(0, 12, "audiogridder") == 0).first;
    if (!it->second) return TRUE;
    t->r = h;
    return FALSE;
}
bool PluginWin::cerca() {
    HWND h = fin;
    if (h && IsWindow(h) && IsWindowVisible(h)) return true;
    double ora = adesso();
    if (ora - tCerca < 0.2) return false;
    tCerca = ora;
    Trova t{this, nullptr, {}};
    EnumWindows(provaUna, (LPARAM)&t);
    fin = t.r;
    if (!t.r) return false;
    DWORD id = 0; GetWindowThreadProcessId(t.r, &id); pid = id; tTrovata = ora; alto = piuAlto(id);
    return true;
}
/// Copia dallo schermo, solo se la finestra e' TUTTA in vista: se no all'Amiga arriverebbero pezzi di altri programmi.
/// Le finestre dello stesso programma (tendine) vanno bene.
bool PluginWin::dalloSchermo(HWND h, const RECT &r, Tela &t) {
    DWORD mio = 0; GetWindowThreadProcessId(h, &mio);
    int w = r.right - r.left, a = r.bottom - r.top;
    constexpr int N = 12;
    for (int y = 0; y <= N; y++) for (int x = 0; x <= N; x++) {
        POINT p{r.left + 2 + (LONG)((w - 5) * x / N), r.top + 2 + (LONG)((a - 5) * y / N)};
        HWND s = WindowFromPoint(p); DWORD id = 0;
        if (s) GetWindowThreadProcessId(s, &id);
        if (!s || id != mio) return false;
    }
    HDC s = GetDC(nullptr);
    bool ok = s && BitBlt(t.dc, 0, 0, w, a, s, r.left, r.top, SRCCOPY | CAPTUREBLT);
    if (s) ReleaseDC(nullptr, s);
    return ok;
}
/// schermo = la foto viene dallo schermo (le tendine ci sono gia'); errore = quello di PrintWindow, 0 se non ha fallito
bool PluginWin::unaFoto(HWND h, const RECT &r, Tela &t, bool &schermo, DWORD &errore) {
    int w = r.right - r.left, a = r.bottom - r.top;
    schermo = false; errore = 0;
    if (w < 1 || a < 1 || w > 8000 || a > 8000 || !t.misura(w, a)) return false;
    // Windows 7: prima lo schermo (vede anche l'OpenGL); da 8.1 in su prima la finestra, che va anche coperta
    if (!daWindows81() && dalloSchermo(h, r, t)) return schermo = true;
    SetLastError(0);
    if (PrintWindow(h, t.dc, daWindows81() ? PW_RENDERFULLCONTENT : 0)) return true;
    errore = GetLastError();
    return daWindows81() && (schermo = dalloSchermo(h, r, t));
}
/// Foto non riuscita: dopo 3 s di fila UNA riga con il motivo; torna a parlare solo se nel frattempo ha funzionato.
bool PluginWin::fotoMale(HWND h, const char *cosa, DWORD errore) {
    double ora = adesso();
    if (tMale < 0) tMale = ora;
    if (dettoMale || ora - tMale < 3) return false;
    dettoMale = true;
    std::string d;
    if (h) d = fmt(T(" (errore %lu, visibile %d, iconizzata %d, server da amministratore %d)", " (error %lu, visible %d, minimized %d, server as administrator %d)"),
                   (unsigned long)errore, IsWindowVisible(h) ? 1 : 0, IsIconic(h) ? 1 : 0, alto ? 1 : 0);
    scriviLog(T("finestra: NESSUNA IMMAGINE del plugin: ", "window: NO PICTURE of the plugin: ") + std::string(cosa) + d);
    return false;
}
struct Sopra { HWND h; DWORD pid; std::vector<HWND> v; };
static BOOL CALLBACK provaSopra(HWND x, LPARAM p) {
    auto o = (Sopra *)p;
    if (x == o->h) return FALSE;                    // da qui in giu' sono coperte dal plugin
    DWORD id = 0; GetWindowThreadProcessId(x, &id);
    LONG_PTR st = GetWindowLongPtrW(x, GWL_EXSTYLE);
    if (id == o->pid && IsWindowVisible(x) && !IsIconic(x) && ((st & (WS_EX_TOOLWINDOW | WS_EX_TOPMOST)) || GetWindow(x, GW_OWNER) == o->h)) o->v.push_back(x);
    return TRUE;
}
bool PluginWin::foto(Quadro &q) {
    RECT r;
    if (!cerca()) return fotoMale(nullptr, T("non trovo la sua finestra su questo PC", "its window was not found on this PC"), 0);
    HWND h = fin;
    if (IsIconic(h)) { ShowWindowAsync(h, SW_SHOWNOACTIVATE); return fotoMale(h, T("la finestra e' ridotta a icona", "the window is minimized"), 0); }
    if (!GetWindowRect(h, &r)) { DWORD e = GetLastError(); fin = nullptr; return fotoMale(h, T("la finestra e' sparita", "the window is gone"), e); }
    int w = r.right - r.left, a = r.bottom - r.top, mw = 0, mh = 0;
    double s = scalaDi(h);
    misuraAG(mw, mh);
    if (mw <= 0 && adesso() - tTrovata < 2) return false;                   // la misura giusta arriva con la prima immagine
    int bordo = (int)std::lround(s), sopra = (int)std::lround(27 * s), pw = w - 2 * bordo, ph = a - sopra - bordo;
    if (mw > 0 && mh > 0) {
        int vw = (int)std::lround(mw * s), vh = (int)std::lround(mh * s), lato = (w - vw) / 2, alto = a - vh - lato;
        if (lato >= 0 && lato <= 20 * s && alto >= 0 && alto <= 60 * s) { bordo = lato; sopra = alto; pw = vw; ph = vh; }
    }
    bool schermo = false; DWORD errore = 0;
    if (pw < 8 || ph < 8) return fotoMale(h, fmt(T("misura strana, %dx%d", "strange size, %dx%d"), w, a).c_str(), 0);
    if (!unaFoto(h, r, tela, schermo, errore))
        return fotoMale(h, errore == ERROR_ACCESS_DENIED ? T("Windows nega l'accesso e la finestra non e' tutta in vista", "Windows denies access and the window is not fully visible")
                                                         : T("Windows non la fotografa", "Windows does not capture it"), errore);
    if (schermo && errore && !dettoSchermo) {
        dettoSchermo = true;
        scriviLog(fmt(T("finestra: Windows nega la foto (errore %lu): copio dallo schermo, finche' la finestra del plugin resta tutta in vista", "window: Windows denies the capture (error %lu): copying from the screen, as long as the plugin window stays fully visible"), (unsigned long)errore));
    }
    if (!schermo) {
        // tendine e menu: le altre finestre dello stesso programma che stanno sopra il plugin, dalla piu' bassa alla piu' alta
        Sopra so{h, pid, {}};
        EnumWindows(provaSopra, (LPARAM)&so);
        for (auto it = so.v.rbegin(); it != so.v.rend(); ++it) {
            RECT t, c; bool sc; DWORD er;
            if (GetWindowRect(*it, &t) && IntersectRect(&c, &t, &r) && unaFoto(*it, t, pezzo, sc, er))
                BitBlt(tela.dc, t.left - r.left, t.top - r.top, t.right - t.left, t.bottom - t.top, pezzo.dc, 0, 0, SRCCOPY);
        }
    }
    tMale = -1; dettoMale = false;
    // schermo ingrandito (125%, 150%...): all'Amiga va la misura naturale del plugin
    int ow = (int)std::lround(pw / s), oh = (int)std::lround(ph / s);
    const Tela *da = &tela; int dx = bordo, dy = sopra;
    if (ow != pw || oh != ph) {
        if (!ridotta.misura(ow, oh)) return false;
        SetStretchBltMode(ridotta.dc, HALFTONE); SetBrushOrgEx(ridotta.dc, 0, 0, nullptr);
        if (!StretchBlt(ridotta.dc, 0, 0, ow, oh, tela.dc, bordo, sopra, pw, ph, SRCCOPY)) return false;
        da = &ridotta; dx = dy = 0;
    }
    GdiFlush();
    q.w = ow; q.h = oh; q.px.resize((size_t)ow * (size_t)oh * 4);
    for (int y = 0; y < oh; y++) {
        const uint8_t *o = (const uint8_t *)da->px + ((size_t)(dy + y) * (size_t)da->w + (size_t)dx) * 4;
        std::copy(o, o + (size_t)ow * 4, q.px.data() + (size_t)y * (size_t)ow * 4);
    }
    std::lock_guard<std::mutex> g(lk);
    rx = bordo; ry = sopra; scala = s;
    return true;
}

// ---------------------------------------------------------------- mouse
// Come sul Mac: i plugin vogliono clic VERI. Alla pressione si porta su il plugin, il puntatore arriva sul punto e poi si
// preme; al rilascio il puntatore torna dov'era. Il solo passaggio del mouse non si manda: il PC resta libero.
void PluginWin::muovi(POINT p) {
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = std::max(1, GetSystemMetrics(SM_CXVIRTUALSCREEN)), vh = std::max(1, GetSystemMetrics(SM_CYVIRTUALSCREEN));
    INPUT i{}; i.type = INPUT_MOUSE;
    i.mi.dx = (LONG)(((double)(p.x - vx) + 0.5) * 65536 / vw); i.mi.dy = (LONG)(((double)(p.y - vy) + 0.5) * 65536 / vh);
    i.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    SendInput(1, &i, sizeof i);
}
void PluginWin::bottone(bool destro, bool giu) {
    if (GetSystemMetrics(SM_SWAPBUTTON)) destro = !destro;                  // SendInput lavora sui tasti fisici
    INPUT i{}; i.type = INPUT_MOUSE;
    i.mi.dwFlags = destro ? (giu ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP) : (giu ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
    SendInput(1, &i, sizeof i);
}
static void premi(WORD vk, bool giu, bool esteso = false) {
    INPUT i{}; i.type = INPUT_KEYBOARD;
    i.ki.wVk = vk; i.ki.wScan = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    i.ki.dwFlags = (giu ? 0 : KEYEVENTF_KEYUP) | (esteso ? KEYEVENTF_EXTENDEDKEY : 0);
    SendInput(1, &i, sizeof i);
}
void PluginWin::modificatori(int voluti) {          // 1 Shift, 2 Ctrl, 4 Alt
    static const WORD vk[3] = {VK_SHIFT, VK_CONTROL, VK_MENU};
    for (int k = 0; k < 3; k++) { int b = 1 << k; if ((voluti ^ modGiu) & b) premi(vk[k], (voluti & b) != 0); }
    modGiu = voluti;
}
void PluginWin::lasciaTutto() {
    std::lock_guard<std::mutex> g(lkMouse);
    if (premuti & 1) bottone(false, false);
    if (premuti & 2) bottone(true, false);
    if (modGiu) modificatori(0);
    if (haPuntatore) muovi(puntatore);
    premuti = 0; haPuntatore = false;
}
bool PluginWin::inCima(POINT p) {
    HWND s = WindowFromPoint(p); DWORD id = 0;
    if (s) GetWindowThreadProcessId(s, &id);
    return s && id == pid;
}
void PluginWin::alza() {
    HWND h = fin;
    if (!h) return;
    const UINT f = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS;
    if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOPMOST) { SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, f); return; }
    SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, f); SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0, f);
}
void PluginWin::mouse(int tipo, double x, double y, int mod, int rotella) {
    HWND h = fin; RECT r;
    if (alto) return;                               // Windows li butterebbe via, ma il puntatore si muoverebbe lo stesso
    if (tipo < 1 || tipo == 11 || (tipo > 6 && tipo != 10) || !h || !GetWindowRect(h, &r)) return;     // 11 = doppio clic: lo fa Windows da se'
    POINT p;
    { std::lock_guard<std::mutex> g(lk); p = {r.left + rx + (LONG)(x * scala), r.top + ry + (LONG)(y * scala)}; }
    std::lock_guard<std::mutex> g(lkMouse);
    bool pressione = tipo == 1 || tipo == 4;
    if (pressione || tipo == 10) giroRitorno++;                             // un ritorno ancora in attesa non vale piu'
    if ((pressione || tipo == 10) && !premuti) {
        if (!haPuntatore) haPuntatore = GetCursorPos(&puntatore) != 0;
        if (!inCima(p)) { alza(); for (double fine = adesso() + 0.6; adesso() < fine;) { dormi(0.01); if (inCima(p)) { dormi(0.03); break; } } }
        if (!inCima(p)) { if (haPuntatore) muovi(puntatore); haPuntatore = false; return; }       // mai cliccare in un altro programma
        modificatori(mod & 7);
        muovi(p);
        dormi(0.03);                                // il plugin vuole sentire arrivare il mouse prima del clic
    }
    if (tipo == 10) {
        if (rotella) { INPUT i{}; i.type = INPUT_MOUSE; i.mi.dwFlags = MOUSEEVENTF_WHEEL; i.mi.mouseData = (DWORD)std::max(-1200, std::min(1200, rotella)); SendInput(1, &i, sizeof i); }
    } else {
        bool destro = tipo >= 4; int b = destro ? 2 : 1;
        if (!pressione && !(premuti & b)) return;   // trascinamento o rilascio senza la sua pressione
        if (!pressione) muovi(p);
        if (pressione) { bottone(destro, true); premuti |= b; }
        else if (tipo == 2 || tipo == 5) { bottone(destro, false); premuti &= ~b; }
    }
    if (premuti) return;
    modificatori(0);
    // il puntatore torna dov'era dopo un attimo: certe liste si aprono dopo il rilascio e solo se e' ancora li'
    int mio = ++giroRitorno;
    avviaFilo([w = weak_from_this(), mio] {
        dormi(0.4);
        if (auto io = w.lock()) { std::lock_guard<std::mutex> l(io->lkMouse); if (io->giroRitorno == mio && io->haPuntatore) { muovi(io->puntatore); io->haPuntatore = false; } }
    });
}

// ---------------------------------------------------------------- tasti
bool PluginWin::davanti() {
    auto ok = [this] { HWND s = GetForegroundWindow(); DWORD id = 0; if (s) GetWindowThreadProcessId(s, &id); return s && id == pid; };
    if (ok()) return true;
    HWND h = fin, s = GetForegroundWindow();
    if (!h) return false;
    DWORD io = GetCurrentThreadId(), lui = s ? GetWindowThreadProcessId(s, nullptr) : 0;
    bool unito = lui && lui != io && AttachThreadInput(io, lui, TRUE);      // se no Windows rifiuta di cambiare programma davanti
    alza(); SetForegroundWindow(h);
    if (unito) AttachThreadInput(io, lui, FALSE);
    for (double fine = adesso() + 0.6; adesso() < fine; dormi(0.01)) if (ok()) return true;
    return false;
}
void PluginWin::tasto(int tipo, int valore, int mod) {
    static const WORD sp[13] = {0, VK_RETURN, VK_RETURN, VK_BACK, VK_DELETE, VK_TAB, VK_ESCAPE, VK_UP, VK_DOWN, VK_RIGHT, VK_LEFT, VK_HOME, VK_END};
    if (tipo == 1 ? valore < 1 || valore > 12 : (valore & 255) < 32) return;
    if (alto) return;
    if (!davanti()) { scriviLog(T("tasti: il plugin non viene davanti, tasto non mandato", "keys: the plugin does not come to the front, key not sent")); return; }
    std::lock_guard<std::mutex> g(lkMouse);
    int prima = modGiu, m = (mod & 7) | (mod & 8 ? 2 : 0);                  // Amiga+C/V/X/A/Z -> Ctrl
    if (tipo == 1) {
        bool est = valore == 2 || valore == 4 || valore >= 7;
        modificatori(m);
        premi(sp[valore], true, est); premi(sp[valore], false, est);
        modificatori(prima);
        return;
    }
    wchar_t c = (wchar_t)(valore & 255);            // ISO-8859-1 = i primi 256 punti di Unicode
    HKL tastiera = GetKeyboardLayout(GetWindowThreadProcessId(fin, nullptr));
    if (mod & (2 | 8)) {                            // Ctrl + lettera: conta il tasto, non il testo
        if (c >= 'A' && c <= 'Z') c = (wchar_t)(c + 32);
        SHORT v = VkKeyScanExW(c, tastiera);
        if (v == -1) return;
        modificatori(m);
        premi(LOBYTE(v), true); premi(LOBYTE(v), false);
        modificatori(prima);
        return;
    }
    SHORT v = VkKeyScanExW(c, tastiera);
    bool maiusc = (GetKeyState(VK_CAPITAL) & 1) != 0;
    if (v != -1 && (HIBYTE(v) & ~1) == 0 && !maiusc) {                      // il tasto vero della tastiera di Windows
        modificatori(HIBYTE(v) & 1);
        premi(LOBYTE(v), true); premi(LOBYTE(v), false);
    } else {                                        // carattere che la tastiera non ha: solo il testo
        modificatori(0);
        INPUT i[2]{};
        for (auto &e : i) { e.type = INPUT_KEYBOARD; e.ki.wScan = c; e.ki.dwFlags = KEYEVENTF_UNICODE; }
        i[1].ki.dwFlags |= KEYEVENTF_KEYUP;
        SendInput(2, i, sizeof i[0]);
    }
    modificatori(prima);
}
#endif
