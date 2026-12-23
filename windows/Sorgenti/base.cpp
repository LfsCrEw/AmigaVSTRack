// base.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "base.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <exception>
#include <thread>

std::atomic<bool> italiano{true};

std::string fmt(const char *f, ...) {
    va_list a, b;
    va_start(a, f);
    va_copy(b, a);
    int n = vsnprintf(nullptr, 0, f, a);
    va_end(a);
    std::string s;
    if (n > 0) { s.resize((size_t)n + 1); vsnprintf(&s[0], s.size(), f, b); s.resize((size_t)n); }
    va_end(b);
    return s;
}

void avviaFilo(std::function<void()> f) {
    std::thread([f = std::move(f)] {
        try { f(); }
        catch (const std::exception &e) { scriviLog(std::string(T("errore interno: ", "internal error: ")) + e.what()); }
        catch (...) { scriviLog(T("errore interno sconosciuto", "unknown internal error")); }
    }).detach();
}

#ifdef _WIN32
// ================================================================ Windows (da 7 in su)
#include <winsock2.h>
#include <windows.h>
#include <shlobj.h>
#include "win_testi.h"

std::wstring largo(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
std::string stretto(const std::wstring &w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

double adesso() {
    static const double passo = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1.0 / (double)f.QuadPart; }();
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return (double)c.QuadPart * passo;
}
void dormi(double s) { if (s > 0) Sleep((DWORD)(s * 1000 + 0.5)); }

// "Pro Audio" di MMCSS: lo stesso posto dei programmi musicali. avrt.dll si carica a mano (c'e' da Vista in su).
void alzaPrioritaAudio() {
    using Fn = HANDLE(WINAPI *)(LPCWSTR, LPDWORD);
    bool ok = false;
    if (HMODULE m = LoadLibraryW(L"avrt.dll")) {
        if (auto f = reinterpret_cast<Fn>(reinterpret_cast<void *>(GetProcAddress(m, "AvSetMmThreadCharacteristicsW")))) {
            DWORD compito = 0;
            ok = f(L"Pro Audio", &compito) != nullptr;
        }
    }
    if (!ok) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    scriviLog(ok ? T("filo dell'audio: priorita' Pro Audio", "audio thread: Pro Audio priority")
                 : T("filo dell'audio: priorita' alta (Pro Audio non disponibile)", "audio thread: high priority (Pro Audio not available)"));
}

static std::string cartellaSpeciale(int csidl) {
    wchar_t p[MAX_PATH] = L"";
    if (SHGetFolderPathW(nullptr, csidl | CSIDL_FLAG_CREATE, nullptr, 0, p) != S_OK) return ".";
    return stretto(p);
}
std::string cartellaDati() {
    static const std::string p = [] { auto d = unisci(cartellaSpeciale(CSIDL_LOCAL_APPDATA), "AmigaVSTBridge"); creaCartelle(d); return d; }();
    return p;
}
std::string cartellaMusica() { static const std::string p = unisci(cartellaSpeciale(CSIDL_MYMUSIC), "AmigaVSTRack"); return p; }
std::string unisci(const std::string &a, const std::string &b) {
    if (a.empty()) return b;
    char u = a.back();
    return u == '\\' || u == '/' ? a + b : a + "\\" + b;
}
bool esisteCartella(const std::string &p) {
    DWORD a = GetFileAttributesW(largo(p).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool creaUna(const std::string &p) { return CreateDirectoryW(largo(p).c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS; }
bool cancellaFile(const std::string &p) { return DeleteFileW(largo(p).c_str()) != 0; }
bool spostaFile(const std::string &da, const std::string &a) { return MoveFileExW(largo(da).c_str(), largo(a).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) != 0; }
bool copiaFile(const std::string &da, const std::string &a) { return CopyFileW(largo(da).c_str(), largo(a).c_str(), FALSE) != 0; }
FILE *apriFile(const std::string &p, const char *modo) { return _wfopen(largo(p).c_str(), largo(modo).c_str()); }
#else
// ================================================================ Mac (solo per le prove)
#include <sys/stat.h>
#include <unistd.h>
#include <cstdlib>
double adesso() { return (double)clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1e9; }
void dormi(double s) { if (s > 0) usleep((useconds_t)(s * 1e6)); }
void alzaPrioritaAudio() {}
static std::string prove() { const char *p = getenv("BRIDGE_DATI"); std::string d = p ? p : "./dati_prova"; creaCartelle(d); return d; }
std::string cartellaDati() { static const std::string p = prove(); return p; }
std::string cartellaMusica() { return unisci(cartellaDati(), "musica"); }
std::string unisci(const std::string &a, const std::string &b) { return a.empty() ? b : a.back() == '/' ? a + b : a + "/" + b; }
bool esisteCartella(const std::string &p) { struct stat s; return stat(p.c_str(), &s) == 0 && S_ISDIR(s.st_mode); }
static bool creaUna(const std::string &p) { return mkdir(p.c_str(), 0755) == 0 || errno == EEXIST; }
bool cancellaFile(const std::string &p) { return unlink(p.c_str()) == 0; }
bool spostaFile(const std::string &da, const std::string &a) { return rename(da.c_str(), a.c_str()) == 0; }
bool copiaFile(const std::string &da, const std::string &a) {
    FILE *f = fopen(da.c_str(), "rb"), *g = f ? fopen(a.c_str(), "wb") : nullptr;
    bool ok = g != nullptr;
    if (g) { char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) if (fwrite(b, 1, n, g) != n) { ok = false; break; } fclose(g); }
    if (f) fclose(f);
    return ok;
}
FILE *apriFile(const std::string &p, const char *modo) { return fopen(p.c_str(), modo); }
#endif

std::string genitore(const std::string &p) {
    size_t i = p.find_last_of("/\\");
    return i == std::string::npos ? "" : p.substr(0, i);
}
bool creaCartelle(const std::string &p) {
    if (p.empty()) return false;
    if (esisteCartella(p)) return true;
    std::string g = genitore(p);
    if (!g.empty() && g != p && g.back() != ':' && !esisteCartella(g)) creaCartelle(g);
    return creaUna(p) && esisteCartella(p);
}

std::string oraTesto(const char *formato) {
    time_t t = time(nullptr);
    struct tm l;
#ifdef _WIN32
    localtime_s(&l, &t);
#else
    localtime_r(&t, &l);
#endif
    char b[64];
    return std::string(b, strftime(b, sizeof b, formato, &l));
}

// ---------------------------------------------------------------- log
static std::mutex lkLog;
static std::vector<std::string> righeLog;
static uint64_t primaRiga = 0;                      // numero (da sempre) della prima riga tenuta in righeLog
static FILE *fileLog = nullptr;

void logApri() {
    std::string p = unisci(cartellaDati(), "bridge.log");
    spostaFile(p, unisci(cartellaDati(), "bridge_prima.log"));
    std::lock_guard<std::mutex> g(lkLog);
    fileLog = apriFile(p, "wb");
}
void scriviLog(const std::string &t) {
    std::string r = oraTesto("%H:%M:%S") + "  " + t;
    std::lock_guard<std::mutex> g(lkLog);
    righeLog.push_back(r);
    if (righeLog.size() > 3000) { size_t via = righeLog.size() - 2700; righeLog.erase(righeLog.begin(), righeLog.begin() + (ptrdiff_t)via); primaRiga += via; }
    if (fileLog) { fputs(r.c_str(), fileLog); fputs("\r\n", fileLog); fflush(fileLog); }
#ifndef _WIN32
    puts(r.c_str()); fflush(stdout);
#endif
}
std::vector<std::string> logCopia() { std::lock_guard<std::mutex> g(lkLog); return righeLog; }
bool logNuove(uint64_t &visto, std::vector<std::string> &righe, bool &daCapo) {
    std::lock_guard<std::mutex> g(lkLog);
    uint64_t fine = primaRiga + righeLog.size();
    daCapo = visto < primaRiga;
    if (visto >= fine) return false;
    uint64_t da = daCapo ? primaRiga : visto;
    righe.assign(righeLog.begin() + (ptrdiff_t)(da - primaRiga), righeLog.end());
    visto = fine;
    return true;
}
void logSvuota() { std::lock_guard<std::mutex> g(lkLog); primaRiga += righeLog.size(); righeLog.clear(); }
