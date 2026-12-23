// gui_win.cpp - il programma e la sua finestrella - SkIzZoLFs / LfsCrew - GPL v3
// Due riquadri con la loro barra da trascinare (stato sopra, log sotto, divisione trascinabile) e una fila di pulsanti.
// Si aggiorna 2 volte al secondo leggendo una "fotografia": non tocca mai il filo dell'audio.
#ifdef _WIN32
#include <cctype>
#include "servizio.h"
#include "win_testi.h"
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <algorithm>
#include <thread>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
enum { ID_COPIA = 101, ID_SVUOTA, ID_REG, ID_IMPO, ID_RIAVVIA, ID_SPEGNI, ID_SERVER, ID_CONDIVISA, ID_LINGUA, ID_OK, ID_ANNULLA };
constexpr UINT MSG_FINITO = WM_APP + 1;

static Servizio *sv;
static HINSTANCE istanza;
static HWND finestra, statoW, logW, avvisoW, pulsanti[6], impoW;
static std::string problema;                        // avviso in evidenza, in alto
static HFONT fontTesto, fontGUI;
static double scala = 1;
static int divisione = 320;                         // altezza del riquadro di sopra, a 96 DPI
static bool trascina = false, chiudendo = false, riparti = false;
static uint64_t logVisto = 0;
static std::string statoMostrato;
static std::vector<std::string> argomenti;

static int S(int x) { return (int)(x * scala + 0.5); }
static std::wstring L(const char *it, const char *en) { return largo(T(it, en)); }

// ---------------------------------------------------------------- impostazioni in un file di testo
struct Scelte { std::string server = "127.0.0.1", condivisa, lingua = "auto"; } scelte;
static std::string fileImpostazioni() { return unisci(cartellaDati(), "impostazioni.txt"); }
static void leggiScelte() {
    FILE *f = apriFile(fileImpostazioni(), "rb");
    if (!f) return;
    char b[1024];
    while (fgets(b, sizeof b, f)) {
        std::string r = b;
        while (!r.empty() && (r.back() == '\n' || r.back() == '\r' || r.back() == ' ')) r.pop_back();
        size_t u = r.find('=');
        if (u == std::string::npos) continue;
        std::string k = r.substr(0, u), v = r.substr(u + 1);
        if (k == "server" && !v.empty()) scelte.server = v;
        else if (k == "condivisa") scelte.condivisa = v;
        else if (k == "lingua") scelte.lingua = v;
    }
    fclose(f);
}
static bool scriviScelte() {
    FILE *f = apriFile(fileImpostazioni(), "wb");
    if (!f) return false;
    bool ok = fprintf(f, "server=%s\r\ncondivisa=%s\r\nlingua=%s\r\n", scelte.server.c_str(), scelte.condivisa.c_str(), scelte.lingua.c_str()) > 0;
    return fclose(f) == 0 && ok;
}

// ---------------------------------------------------------------- testo dello stato
static std::string testoStato(std::string *guaio = nullptr) {
    auto f = sv->fotoGUI();
    if (guaio) *guaio = f.problema;
    std::string ip, r;
    for (auto &x : indirizziPC()) ip += (ip.empty() ? "" : ", ") + x;
    auto riga = [&r](const std::string &x) { r += x + "\r\n"; };
    riga(fmt(T("Amiga VST Bridge per Windows %s  -  versione di prova", "Amiga VST Bridge for Windows %s  -  test version"), VERSIONE_BRIDGE));
    riga(std::string(T("Indirizzo di questo PC (da scrivere in VSTRack): ", "Address of this PC (to type in VSTRack): ")) + (ip.empty() ? T("nessuna rete", "no network") : ip));
    riga(fmt(T("Porte: regia TCP %d, note UDP %d, finestra TCP %d, suono UDP %d + canale", "Ports: control TCP %d, notes UDP %d, window TCP %d, sound UDP %d + channel"), sv->imp.portaRegia, sv->imp.portaRegia, sv->imp.portaFinestra, sv->imp.baseSuono));
    riga(std::string("VSTRack: ") + (f.collegatoDa.empty() ? T("non collegato", "not connected") : T("collegato da ", "connected from ") + f.collegatoDa));
    riga(std::string("AudioGridderServer") + (f.serverLocale ? "" : " (" + sv->imp.server + ")") + ": " + (f.agsAcceso ? T("acceso ", "running ") + f.agsVersione : T("SPENTO: va avviato", "NOT RUNNING: start it")));
    riga(fmt(T("Uscita: %s, %d Hz  -  riserva %d blocchi (%d ms)%s", "Output: %s, %d Hz  -  reserve %d blocks (%d ms)%s"), f.ahi ? "AHI" : "Arne", (int)f.freq, f.obiettivo, f.obiettivo * BLOCCO * 1000 / 47931, f.automatica ? T(", automatica", ", automatic") : ""));
    riga(f.tempo.empty() ? std::string(T("Tempo ai plugin: non ancora detto (arriva col primo plugin)", "Tempo to plugins: not told yet (comes with the first plugin)"))
                         : (char)std::toupper((unsigned char)f.tempo[0]) + f.tempo.substr(1));
    riga(fmt(T("Tempo per fare un blocco: medio %.2f ms, massimo %.1f ms (ne dura %.2f)  -  note ricevute %d", "Time to make a block: average %.2f ms, longest %.1f ms (it lasts %.2f)  -  notes received %d"), f.renderMedio, f.renderMax, BLOCCO * 1000.0 / f.freq, f.note));
    if (f.registra) riga(fmt(T("REGISTRA: %d s", "RECORDING: %d s"), f.secondiReg));
    if (!f.finestra.empty()) riga(T("Finestra: ", "Window: ") + f.finestra);
    riga("");
    riga(T("PLUGIN", "PLUGINS"));
    if (f.slot.empty()) riga(T("  nessuno", "  none"));
    for (auto &s : f.slot) {
        std::string d = s.n < SLOT_MAX ? fmt("  %2d  ", s.n + 1) : fmt("  %s%d.%d ", T("MIX", "MIX"), (s.n - EFF_BASE) / POSTI + 1, (s.n - EFF_BASE) % POSTI + 1);
        d += s.nome + (s.marca.empty() ? "" : " (" + s.marca + ")");
        if (s.stato != 2) d += "  -  " + s.msg;
        else {
            if (s.n < SLOT_MAX) d += fmt("  -  MIDI %s, Arne %d, volume %d%%%s", s.midi ? std::to_string(s.midi).c_str() : T("tutti", "all"), s.arne, s.volume, s.muto ? ", MUTE" : "");
            if (s.latenza) d += fmt(T(", ritardo %d ms", ", delay %d ms"), (int)(s.latenza * 1000.0 / f.freq));
        }
        riga(d);
    }
    riga("");
    riga(T("CANALI", "CHANNELS"));
    if (f.canali.empty()) riga(T("  nessuno", "  none"));
    for (auto &c : f.canali)
        riga("  " + (c.numero ? fmt("Arne %-2d", c.numero) : std::string("AHI    ")) + (c.parcheggiato ? T("  parcheggiato", "  parked") : !c.vivo ? T("  RackA1 non risponde", "  RackA1 does not answer")
             : fmt(T("  coda %2d  buchi %d  volume %3d%%", "  queue %2d  gaps %d  volume %3d%%"), c.coda, c.buchi, 100 * c.picco / 32767) + (c.limitati ? fmt(T("  limitati %d", "  limited %d"), c.limitati) : "")));
    bool titolo = false;
    for (int i = 0; i < RIGHE; i++) {
        auto &x = f.righe[(size_t)i];
        if (!x.ingresso) continue;
        if (!titolo) { riga(""); riga("MIXER"); titolo = true; }
        riga(fmt(T("  %d  ingresso %s -> uscita %d  volume %d%%%s%s", "  %d  input %s -> output %d  volume %d%%%s%s"), i + 1, x.ingresso == 255 ? T("TUTTI", "ALL") : std::to_string(x.ingresso).c_str(), x.uscita, x.volume, x.muto ? "  MUTE" : "", x.fx ? "" : "  FX OFF"));
    }
    return r;
}

// ---------------------------------------------------------------- aggiornamento
static void disponi();
static void aggiorna() {
    std::string g, t = testoStato(&g);
    if (g != problema) { problema = g; SetWindowTextW(avvisoW, largo(g).c_str()); ShowWindow(avvisoW, g.empty() ? SW_HIDE : SW_SHOW); disponi(); }
    if (t != statoMostrato) {                       // si riscrive senza far saltare la barra
        statoMostrato = t;
        int riga = (int)SendMessageW(statoW, EM_GETFIRSTVISIBLELINE, 0, 0);
        DWORD a = 0, b = 0; SendMessageW(statoW, EM_GETSEL, (WPARAM)&a, (LPARAM)&b);
        SendMessageW(statoW, WM_SETREDRAW, FALSE, 0);
        SetWindowTextW(statoW, largo(t).c_str());
        SendMessageW(statoW, EM_SETSEL, a, (LPARAM)b);
        SendMessageW(statoW, EM_LINESCROLL, 0, riga - (int)SendMessageW(statoW, EM_GETFIRSTVISIBLELINE, 0, 0));
        SendMessageW(statoW, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(statoW, nullptr, TRUE);
    }
    std::vector<std::string> nuove; bool daCapo = false;
    if (!logNuove(logVisto, nuove, daCapo)) return;
    if (GetWindowTextLengthW(logW) > 400000 && !daCapo) { daCapo = true; nuove = logCopia(); }
    std::string s; for (auto &x : nuove) s += x + "\r\n";
    SCROLLINFO i{}; i.cbSize = sizeof i; i.fMask = SIF_ALL; GetScrollInfo(logW, SB_VERT, &i);
    bool infondo = i.nPos + (int)i.nPage >= i.nMax - 1;                     // chi sta leggendo piu' su non viene spostato
    int riga = (int)SendMessageW(logW, EM_GETFIRSTVISIBLELINE, 0, 0);
    DWORD a = 0, b = 0; SendMessageW(logW, EM_GETSEL, (WPARAM)&a, (LPARAM)&b);
    SendMessageW(logW, WM_SETREDRAW, FALSE, 0);
    if (daCapo) SetWindowTextW(logW, largo(s).c_str());
    else { int n = GetWindowTextLengthW(logW); SendMessageW(logW, EM_SETSEL, (WPARAM)n, n); SendMessageW(logW, EM_REPLACESEL, FALSE, (LPARAM)largo(s).c_str()); }
    if (infondo) SendMessageW(logW, WM_VSCROLL, SB_BOTTOM, 0);
    else { SendMessageW(logW, EM_SETSEL, a, (LPARAM)b); SendMessageW(logW, EM_LINESCROLL, 0, riga - (int)SendMessageW(logW, EM_GETFIRSTVISIBLELINE, 0, 0)); }
    SendMessageW(logW, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(logW, nullptr, TRUE);
}
static void disponi() {
    RECT r; GetClientRect(finestra, &r);
    int m = S(8), hb = S(28), w = r.right - 2 * m, fondo = r.bottom - m - hb - m;
    int d = std::max(S(120), std::min(S(divisione), fondo - S(80)));
    int ha = problema.empty() ? 0 : S(40);          // striscia rossa dell'avviso
    MoveWindow(avvisoW, m, m, w, S(36), TRUE);
    MoveWindow(statoW, m, m + ha, w, d - m - ha, TRUE);
    MoveWindow(logW, m, d + S(6), w, fondo - d - S(6), TRUE);
    int lb = (w - 5 * S(6)) / 6;
    for (int i = 0; i < 6; i++) MoveWindow(pulsanti[i], m + i * (lb + S(6)), r.bottom - m - hb, lb, hb, TRUE);
}
static void caratteri() {
    if (fontTesto) DeleteObject(fontTesto);
    if (fontGUI) DeleteObject(fontGUI);
    fontTesto = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    fontGUI = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    for (HWND h : {statoW, logW}) SendMessageW(h, WM_SETFONT, (WPARAM)fontTesto, TRUE);
    SendMessageW(avvisoW, WM_SETFONT, (WPARAM)fontGUI, TRUE);
    for (HWND h : pulsanti) SendMessageW(h, WM_SETFONT, (WPARAM)fontGUI, TRUE);
}
static void copiaLog() {
    std::string t = testoStato() + "\r\n"; for (auto &x : logCopia()) t += x + "\r\n";
    std::wstring w = largo(t);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * 2);
    if (!g) return;
    if (void *p = GlobalLock(g)) { std::copy(w.c_str(), w.c_str() + w.size() + 1, (wchar_t *)p); GlobalUnlock(g); }
    bool dato = false;
    if (OpenClipboard(finestra)) { EmptyClipboard(); dato = SetClipboardData(CF_UNICODETEXT, g) != nullptr; CloseClipboard(); }
    if (!dato) GlobalFree(g);
}
static void finisci(bool ancora) {
    if (chiudendo) return;
    chiudendo = true; riparti = ancora;
    scriviLog(ancora ? T("Bridge: riavvio", "Bridge: restarting") : T("Bridge: chiudo", "Bridge: closing"));
    for (HWND h : pulsanti) EnableWindow(h, FALSE);
    avviaFilo([] { sv->chiudi(); PostMessageW(finestra, MSG_FINITO, 0, 0); });      // la finestrella intanto resta viva
}

// ---------------------------------------------------------------- finestra delle impostazioni
static LRESULT CALLBACK procImpo(HWND h, UINT m, WPARAM w, LPARAM l) {
    static bool pronta = false;
    switch (m) {
    case WM_CREATE: {
        pronta = false; impoW = h;
        auto c = [h](const wchar_t *cl, const std::wstring &t, DWORD st, DWORD ex, int x, int y, int ww, int hh, int id) {
            HWND k = CreateWindowExW(ex, cl, t.c_str(), WS_CHILD | WS_VISIBLE | st, S(x), S(y), S(ww), S(hh), h, (HMENU)(INT_PTR)id, istanza, nullptr);
            SendMessageW(k, WM_SETFONT, (WPARAM)fontGUI, TRUE); return k;
        };
        c(L"STATIC", L("PC con AudioGridderServer (127.0.0.1 = questo)", "PC with AudioGridderServer (127.0.0.1 = this one)"), 0, 0, 12, 12, 400, 18, 0);
        c(L"EDIT", largo(scelte.server), WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 12, 32, 400, 24, ID_SERVER);
        c(L"STATIC", L("Cartella di rete dell'Amiga (vuota = \\\\<Amiga>\\AmigaCondivisa)", "Amiga network folder (empty = \\\\<Amiga>\\AmigaCondivisa)"), 0, 0, 12, 66, 400, 18, 0);
        c(L"EDIT", largo(scelte.condivisa), WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 12, 86, 400, 24, ID_CONDIVISA);
        c(L"STATIC", L("Lingua", "Language"), 0, 0, 12, 120, 400, 18, 0);
        HWND k = c(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 12, 140, 200, 120, ID_LINGUA);
        for (auto &t : {L("Come Windows", "Same as Windows"), std::wstring(L"Italiano"), std::wstring(L"English")}) SendMessageW(k, CB_ADDSTRING, 0, (LPARAM)t.c_str());
        SendMessageW(k, CB_SETCURSEL, scelte.lingua == "italiano" ? 1 : scelte.lingua == "english" ? 2 : 0, 0);
        c(L"BUTTON", L"Ok", WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 180, 184, 130, 28, ID_OK);
        c(L"BUTTON", L("Annulla", "Cancel"), WS_TABSTOP, 0, 318, 184, 94, 28, ID_ANNULLA);
        pronta = true;
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(w), cosa = HIWORD(w);
        if (pronta && (((id == ID_SERVER || id == ID_CONDIVISA) && cosa == EN_CHANGE) || (id == ID_LINGUA && cosa == CBN_SELCHANGE)))
            SetWindowTextW(GetDlgItem(h, ID_OK), L("Applica e riavvia", "Apply and restart").c_str());
        if (id == ID_ANNULLA || id == IDCANCEL) DestroyWindow(h);
        if (id == ID_OK || id == IDOK) {
            auto leggi = [h](int k) { wchar_t b[512]; int n = GetDlgItemTextW(h, k, b, 512); std::string s = stretto(std::wstring(b, (size_t)n)); size_t a = s.find_first_not_of(' '), z = s.find_last_not_of(' '); return a == std::string::npos ? std::string() : s.substr(a, z - a + 1); };
            Scelte n; std::string s = leggi(ID_SERVER);
            if (!s.empty()) n.server = s;
            n.condivisa = leggi(ID_CONDIVISA);
            LRESULT k = SendDlgItemMessageW(h, ID_LINGUA, CB_GETCURSEL, 0, 0);
            n.lingua = k == 1 ? "italiano" : k == 2 ? "english" : "auto";
            bool cambia = n.server != scelte.server || n.condivisa != scelte.condivisa || n.lingua != scelte.lingua;
            if (cambia) { scelte = n; if (!scriviScelte()) { scriviLog(T("impostazioni non salvate: ", "settings not saved: ") + fileImpostazioni()); cambia = false; } }
            DestroyWindow(h);
            if (cambia) finisci(true);
        }
        return 0;
    }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: impoW = nullptr; return 0;
    default: return DefWindowProcW(h, m, w, l);
    }
}
static void apriImpostazioni() {
    if (impoW) { SetForegroundWindow(impoW); return; }
    RECT r{0, 0, S(424), S(224)}, p; DWORD st = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&r, st, FALSE, WS_EX_DLGMODALFRAME);
    GetWindowRect(finestra, &p);
    CreateWindowExW(WS_EX_DLGMODALFRAME, L"AmigaVSTBridgeImpo", L("Impostazioni", "Settings").c_str(), st | WS_VISIBLE, p.left + S(40), p.top + S(60), r.right - r.left, r.bottom - r.top, finestra, nullptr, istanza, nullptr);
}

// ---------------------------------------------------------------- finestra principale
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto suDivisione = [](int y) { return y >= S(divisione) - S(10) && y <= S(divisione) + S(10); };
    switch (m) {
    case WM_CREATE: {
        finestra = h;
        DWORD st = WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL;
        statoW = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", st, 0, 0, 10, 10, h, nullptr, istanza, nullptr);
        logW = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", st, 0, 0, 10, 10, h, nullptr, istanza, nullptr);
        SendMessageW(logW, EM_SETLIMITTEXT, 0, 0);
        avvisoW = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_CENTER | SS_NOPREFIX, 0, 0, 10, 10, h, nullptr, istanza, nullptr);
        const std::wstring n[6] = {L("Copia log", "Copy log"), L("Svuota log", "Clear log"), L("Registrazioni", "Recordings"), L("Impostazioni", "Settings"), L("Riavvia", "Restart"), L("Spegni", "Quit")};
        for (int i = 0; i < 6; i++) pulsanti[i] = CreateWindowExW(0, L"BUTTON", n[i].c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP, 0, 0, 10, 10, h, (HMENU)(INT_PTR)(ID_COPIA + i), istanza, nullptr);
        caratteri();
        SetTimer(h, 1, 500, nullptr);
        return 0;
    }
    case WM_TIMER: if (!IsIconic(h)) aggiorna(); return 0;
    case WM_SIZE: if (w != SIZE_MINIMIZED) disponi(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = {S(560), S(400)}; return 0;
    case WM_CTLCOLORSTATIC:
        if ((HWND)l == avvisoW) { static const HBRUSH rosso = CreateSolidBrush(RGB(190, 20, 20)); SetBkColor((HDC)w, RGB(190, 20, 20)); SetTextColor((HDC)w, RGB(255, 255, 255)); return (LRESULT)rosso; }
        SetBkColor((HDC)w, GetSysColor(COLOR_WINDOW)); SetTextColor((HDC)w, GetSysColor(COLOR_WINDOWTEXT)); return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_SETCURSOR: {
        POINT p; GetCursorPos(&p); ScreenToClient(h, &p);
        if ((HWND)w == h && LOWORD(l) == HTCLIENT && suDivisione(p.y)) { SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_SIZENS)); return TRUE; }
        return DefWindowProcW(h, m, w, l);
    }
    case WM_LBUTTONDOWN: if (suDivisione(GET_Y_LPARAM(l))) { trascina = true; SetCapture(h); } return 0;
    case WM_MOUSEMOVE:
        if (trascina) { RECT r; GetClientRect(h, &r); int y = std::max(S(120), std::min((int)GET_Y_LPARAM(l), (int)r.bottom - S(130))); divisione = (int)(y / scala); disponi(); }
        return 0;
    case WM_LBUTTONUP: if (trascina) ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: trascina = false; return 0;
    case WM_DPICHANGED: {
        scala = LOWORD(w) / 96.0; caratteri();
        auto r = (const RECT *)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        disponi(); return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case ID_COPIA: copiaLog(); break;
        case ID_SVUOTA: logSvuota(); SetWindowTextW(logW, L""); break;
        case ID_REG: creaCartelle(cartellaMusica()); ShellExecuteW(h, L"open", largo(cartellaMusica()).c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
        case ID_IMPO: apriImpostazioni(); break;
        case ID_RIAVVIA: finisci(true); break;
        case ID_SPEGNI: finisci(false); break;
        default: break;
        }
        return 0;
    case WM_CLOSE: finisci(false); return 0;
    case WM_ENDSESSION: if (w) sv->chiudi(); return 0;
    case MSG_FINITO: DestroyWindow(h); return 0;
    case WM_DESTROY: KillTimer(h, 1); PostQuitMessage(0); return 0;
    default: return DefWindowProcW(h, m, w, l);
    }
}

// ---------------------------------------------------------------- inizio e fine
static std::wstring traVirgolette(const std::string &s) {                   // regole di CommandLineToArgvW
    std::wstring w = largo(s), r = L"\""; size_t b = 0;
    for (wchar_t c : w) { if (c == L'\\') { b++; continue; } r.append(c == L'"' ? 2 * b + 1 : b, L'\\'); b = 0; r += c; }
    r.append(2 * b, L'\\');
    return r + L"\"";
}
static void ripartiDavvero() {
    wchar_t p[2048]; DWORD n = GetModuleFileNameW(nullptr, p, 2048);
    std::wstring c = traVirgolette(stretto(std::wstring(p, n)));
    for (size_t i = 0; i < argomenti.size(); i++) { if (argomenti[i] == "--aspetta") { i++; continue; } c += L" " + traVirgolette(argomenti[i]); }
    c += L" --aspetta " + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION i{};
    if (CreateProcessW(p, &c[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &i)) { CloseHandle(i.hThread); CloseHandle(i.hProcess); }
    else MessageBoxW(nullptr, L("Riavvio non riuscito: riaprire il Bridge a mano.", "Restart failed: open the Bridge again by hand.").c_str(), L"Amiga VST Bridge", MB_OK | MB_ICONWARNING);
}
static void sveglio() {                             // il PC non deve addormentare ne' rallentare il Bridge: e' audio dal vivo
    timeBeginPeriod(1);
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    // Windows 11 allunga i timer dei programmi in secondo piano: si chiede di no (ProcessPowerThrottling = 4)
    using Fn = BOOL(WINAPI *)(HANDLE, int, LPVOID, DWORD);
    if (auto f = reinterpret_cast<Fn>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation")))) {
        struct { ULONG versione, maschera, stato; } t{1, 1 | 4, 0};
        if (!f(GetCurrentProcess(), 4, &t, sizeof t)) { t.maschera = 1; f(GetCurrentProcess(), 4, &t, sizeof t); }
    }
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int mostra) {
    istanza = inst;
    int n = 0;
    if (LPWSTR *a = CommandLineToArgvW(GetCommandLineW(), &n)) { for (int i = 1; i < n; i++) argomenti.push_back(stretto(a[i])); LocalFree(a); }
    double chiudiDopo = 0;
    leggiScelte();
    std::string lingua = scelte.lingua;
    for (size_t i = 0; i + 1 < argomenti.size(); i++) {
        if (argomenti[i] == "--aspetta") { if (HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)strtoul(argomenti[i + 1].c_str(), nullptr, 10))) { WaitForSingleObject(h, 20000); CloseHandle(h); } }
        if (argomenti[i] == "--lingua") lingua = argomenti[i + 1];
        if (argomenti[i] == "--chiudi-dopo") chiudiDopo = atof(argomenti[i + 1].c_str());        // per le prove
    }
    italiano = lingua == "italiano" || (lingua != "english" && PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ITALIAN);
    logApri(); avviaRete(); sveglio();
    Impostazioni imp; imp.server = scelte.server; imp.condivisa = scelte.condivisa;
    imp.daArgomenti(argomenti);
    sv = new Servizio(imp);                         // vive quanto il programma: i suoi fili non finiscono mai
    { HDC d = GetDC(nullptr); scala = GetDeviceCaps(d, LOGPIXELSX) / 96.0; ReleaseDC(nullptr, d); }
    WNDCLASSEXW c{}; c.cbSize = sizeof c; c.hInstance = inst; c.lpfnWndProc = proc; c.lpszClassName = L"AmigaVSTBridge";
    c.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); c.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassExW(&c);
    c.lpfnWndProc = procImpo; c.lpszClassName = L"AmigaVSTBridgeImpo"; RegisterClassExW(&c);
    HWND h = CreateWindowExW(WS_EX_CONTROLPARENT, L"AmigaVSTBridge", largo(std::string("Amiga VST Bridge ") + VERSIONE_BRIDGE).c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, S(820), S(680), nullptr, nullptr, inst, nullptr);
    if (!h) return 1;
    ShowWindow(h, mostra); aggiorna();
    sv->avvia();
    if (chiudiDopo > 0) avviaFilo([h, chiudiDopo] { dormi(chiudiDopo); PostMessageW(h, WM_CLOSE, 0, 0); });
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if ((impoW && IsDialogMessageW(impoW, &m)) || IsDialogMessageW(h, &m)) continue;
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    if (riparti) ripartiDavvero();
    timeEndPeriod(1);
    ExitProcess(0);                                 // i fili staccati finiscono qui
}
#endif
