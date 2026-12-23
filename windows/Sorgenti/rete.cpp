// rete.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "rete.h"
#include <algorithm>
#include <cstring>
#ifdef _WIN32
#include <iphlpapi.h>
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
static int ultimoErrore() { return WSAGetLastError(); }
static bool riprova(int e) { return e == WSAEWOULDBLOCK || e == WSAEINTR; }
static void chiudiPresa(Presa s) { closesocket(s); }
static void nonBloccante(Presa s) { u_long uno = 1; ioctlsocket(s, FIONBIO, &uno); }
static std::string spiega(int e) { return fmt("%s %d", T("errore di rete", "network error"), e); }
constexpr int CHIUDI_TUTTO = SD_BOTH;
#else
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <unistd.h>
static int ultimoErrore() { return errno; }
static bool riprova(int e) { return e == EWOULDBLOCK || e == EAGAIN || e == EINTR; }
static void chiudiPresa(Presa s) { close(s); }
static void nonBloccante(Presa s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
static std::string spiega(int e) { return strerror(e); }
constexpr int CHIUDI_TUTTO = SHUT_RDWR;
#endif

static void opzione(Presa s, int livello, int nome, int valore) { setsockopt(s, livello, nome, (const char *)&valore, sizeof valore); }

/// Aspetta una presa sola: 1 pronta, 0 tempo scaduto, -1 errore. Niente fette: attese corte.
static int attendi(Presa s, bool scrivere, double attesa) {
#ifdef _WIN32
    fd_set f, e; FD_ZERO(&f); FD_SET(s, &f); FD_ZERO(&e); FD_SET(s, &e);
    timeval t; t.tv_sec = (long)attesa; t.tv_usec = (long)((attesa - (double)t.tv_sec) * 1e6);
    int r = select(0, scrivere ? nullptr : &f, scrivere ? &f : nullptr, &e, &t);      // su Windows il connect fallito si vede in 'e'
    return r > 0 ? 1 : r == 0 ? 0 : -1;
#else
    pollfd p{s, (short)(scrivere ? POLLOUT : POLLIN), 0};
    int r = poll(&p, 1, (int)(attesa * 1000));
    return r > 0 ? 1 : r == 0 || errno == EINTR ? 0 : -1;
#endif
}

void avviaRete() {
#ifdef _WIN32
    WSADATA d;
    if (WSAStartup(MAKEWORD(2, 2), &d) != 0) scriviLog(T("rete di Windows non disponibile", "Windows networking not available"));
#endif
}

bool indirizzo(const std::string &host, int porta, sockaddr_in &a) {
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)porta);
#ifndef _WIN32
    a.sin_len = sizeof a;
#endif
    if (inet_pton(AF_INET, host.c_str(), &a.sin_addr) == 1) return true;
    addrinfo h{}, *r = nullptr;
    h.ai_family = AF_INET; h.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), nullptr, &h, &r) != 0 || !r) return false;
    a.sin_addr = ((sockaddr_in *)(void *)r->ai_addr)->sin_addr;
    freeaddrinfo(r);
    return true;
}
std::string testoIP(const in_addr &a) {
    char b[64] = "";
    inet_ntop(AF_INET, (void *)&a, b, sizeof b);
    return b;
}
std::vector<std::string> indirizziPC() {
    std::vector<std::string> r;
#ifdef _WIN32
    ULONG n = 32768;
    for (int giro = 0; giro < 3; giro++) {
        Byti m(n);
        auto p = (IP_ADAPTER_ADDRESSES *)(void *)m.data();
        ULONG e = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, p, &n);
        if (e == ERROR_BUFFER_OVERFLOW) continue;                   // n ora dice quanto serve
        if (e != NO_ERROR) break;
        for (auto a = p; a; a = a->Next) {
            if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            for (auto u = a->FirstUnicastAddress; u; u = u->Next)
                if (u->Address.lpSockaddr->sa_family == AF_INET) r.push_back(testoIP(((sockaddr_in *)(void *)u->Address.lpSockaddr)->sin_addr));
        }
        break;
    }
#else
    ifaddrs *l = nullptr;
    if (getifaddrs(&l) != 0) return r;
    for (auto a = l; a; a = a->ifa_next)
        if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && (a->ifa_flags & IFF_UP) && !(a->ifa_flags & IFF_LOOPBACK))
            r.push_back(testoIP(((sockaddr_in *)(void *)a->ifa_addr)->sin_addr));
    freeifaddrs(l);
#endif
    return r;
}
bool hostLocale(const std::string &host) {
    sockaddr_in a;
    if (!indirizzo(host, 0, a)) return false;
    std::string ip = testoIP(a.sin_addr);
    if (ip.compare(0, 4, "127.") == 0) return true;
    auto miei = indirizziPC();
    return std::find(miei.begin(), miei.end(), ip) != miei.end();
}

// ---------------------------------------------------------------- TCP
TCP::TCP(Presa x) : s(x) {
    nonBloccante(s);
    opzione(s, IPPROTO_TCP, TCP_NODELAY, 1);
#ifndef _WIN32
    opzione(s, SOL_SOCKET, SO_NOSIGPIPE, 1);
#endif
}
TCP::~TCP() { chiudi(); chiudiPresa(s); }
void TCP::chiudi() { if (!chiusa.exchange(true)) shutdown(s, CHIUDI_TUTTO); }
void TCP::invioCorto(int byte) { opzione(s, SOL_SOCKET, SO_SNDBUF, byte); }

std::shared_ptr<TCP> TCP::connetti(const std::string &host, int porta, double attesa) {
    sockaddr_in a;
    if (!indirizzo(host, porta, a)) throw Errore(T("indirizzo sconosciuto: ", "unknown address: ") + host);
    Presa s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == NIENTE_PRESA) throw Errore("socket: " + spiega(ultimoErrore()));
    auto t = std::make_shared<TCP>(s);              // da qui in poi la presa la chiude lui
    std::string dove = fmt("%s:%d", host.c_str(), porta);
    if (connect(s, (sockaddr *)&a, sizeof a) != 0) {
        int e = ultimoErrore();
#ifdef _WIN32
        bool inCorso = e == WSAEWOULDBLOCK;
#else
        bool inCorso = e == EINPROGRESS;
#endif
        if (!inCorso) throw Errore(dove + ": " + spiega(e));
        double fine = adesso() + attesa;
        int r = 0;
        while (r == 0 && adesso() < fine) r = attendi(s, true, std::min(0.25, std::max(0.0, fine - adesso())));
        if (r == 0) throw Errore(dove + T(": nessuna risposta", ": no answer"));
        int err = 0; socklen_t l = sizeof err;
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &l);
        if (err != 0 || r < 0) throw Errore(dove + ": " + spiega(err));
    }
    return t;
}
void TCP::manda(const void *p, size_t n, double pazienza) {
    auto q = (const char *)p;
    double fine = adesso() + pazienza;
    while (n > 0) {
        if (chiusa) throw Errore(T("collegamento chiuso", "connection closed"));
        auto k = send(s, q, (int)std::min<size_t>(n, 1 << 20), 0);
        if (k > 0) { q += k; n -= (size_t)k; fine = adesso() + pazienza; continue; }
        int e = ultimoErrore();
        if (k < 0 && !riprova(e)) throw Errore("send: " + spiega(e));
        if (adesso() > fine) throw Errore(T("l'altro non legge piu'", "the other side stopped reading"));
        attendi(s, true, 0.25);
    }
}
bool TCP::aspetta(double attesa) {
    double fine = attesa < 0 ? 0 : adesso() + attesa;
    for (;;) {
        if (chiusa) return true;                    // la lettura dira' "chiuso"
        double resta = attesa < 0 ? 0.25 : std::min(0.25, fine - adesso());
        int r = attendi(s, false, std::max(0.0, resta));
        if (r != 0) return true;
        if (attesa >= 0 && adesso() >= fine) return false;
    }
}
void TCP::leggi(void *p, size_t n, double attesa) {
    auto q = (char *)p;
    while (n > 0) {
        if (chiusa) throw Errore(T("collegamento chiuso", "connection closed"));
        auto k = recv(s, q, (int)std::min<size_t>(n, 1 << 20), 0);
        if (k > 0) { q += k; n -= (size_t)k; continue; }
        if (k == 0) throw Errore(T("collegamento chiuso", "connection closed"));
        int e = ultimoErrore();
        if (!riprova(e)) throw Errore("recv: " + spiega(e));
        if (!aspetta(attesa)) throw Errore(T("tempo scaduto", "timed out"));
    }
}
Byti TCP::leggi(size_t n, double attesa) { Byti b(n); if (n) leggi(b.data(), n, attesa); return b; }
void TCP::salta(size_t n, double attesa) {
    uint8_t b[4096];
    while (n > 0) { size_t k = std::min(n, sizeof b); leggi(b, k, attesa); n -= k; }
}

// ---------------------------------------------------------------- ascolto
static Presa apriPorta(int tipo, int porta) {
    Presa s = socket(AF_INET, tipo, 0);
    if (s == NIENTE_PRESA) throw Errore("socket: " + spiega(ultimoErrore()));
#ifdef _WIN32
    // NON SO_REUSEADDR: su Windows lascerebbe aprire la stessa porta a due Bridge insieme
    if (tipo == SOCK_STREAM || porta != 0) opzione(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
    if (tipo == SOCK_STREAM) opzione(s, SOL_SOCKET, SO_REUSEADDR, 1);
#endif
    nonBloccante(s);
    sockaddr_in a{};
    a.sin_family = AF_INET; a.sin_port = htons((uint16_t)porta); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (sockaddr *)&a, sizeof a) != 0) {
        int e = ultimoErrore();
        chiudiPresa(s);
        throw Errore(fmt("%s %d: ", T("porta", "port"), porta) + spiega(e));
    }
    return s;
}
Ascoltatore::Ascoltatore(int porta) : s(apriPorta(SOCK_STREAM, porta)) { listen(s, 4); }
Ascoltatore::~Ascoltatore() { chiudiPresa(s); }
std::shared_ptr<TCP> Ascoltatore::accetta(std::string &da, double attesa) {
    if (attendi(s, false, attesa) <= 0) return nullptr;
    sockaddr_in a{}; socklen_t l = sizeof a;
    Presa c = accept(s, (sockaddr *)&a, &l);
    if (c == NIENTE_PRESA) return nullptr;
    da = testoIP(a.sin_addr);
    return std::make_shared<TCP>(c);
}

UDP::UDP(int porta) : s(apriPorta(SOCK_DGRAM, porta)) {
#ifdef _WIN32
    // senza questo, un RackA1 non ancora acceso ("porta irraggiungibile") farebbe fallire le letture seguenti
    BOOL no = FALSE; DWORD fatti = 0;
    WSAIoctl(s, SIO_UDP_CONNRESET, &no, sizeof no, nullptr, 0, &fatti, nullptr, nullptr);
#endif
    opzione(s, SOL_SOCKET, SO_RCVBUF, 262144);
    opzione(s, SOL_SOCKET, SO_SNDBUF, 262144);
}
UDP::~UDP() { chiudiPresa(s); }
void UDP::manda(const void *p, size_t n, const sockaddr_in &a) { (void)sendto(s, (const char *)p, (int)n, 0, (const sockaddr *)&a, sizeof a); }
int UDP::ricevi(void *p, size_t n, in_addr *da) {
    sockaddr_in a{}; socklen_t l = sizeof a;
    auto r = recvfrom(s, (char *)p, (int)n, 0, (sockaddr *)&a, &l);
    if (r < 0) return -1;
    if (da) *da = a.sin_addr;
    return (int)r;
}
bool UDP::aspetta(double attesa) { return attendi(s, false, attesa) > 0; }

bool aspettaUna(const std::vector<Presa> &p, std::vector<uint8_t> &pronta, double attesa) {
    pronta.assign(p.size(), 0);
    if (p.empty()) { dormi(attesa); return false; }
#ifdef _WIN32
    fd_set f; FD_ZERO(&f);
    for (Presa x : p) FD_SET(x, &f);                // al massimo 17 canali: FD_SETSIZE e' 64
    timeval t; t.tv_sec = (long)attesa; t.tv_usec = (long)((attesa - (double)t.tv_sec) * 1e6);
    if (select(0, &f, nullptr, nullptr, &t) <= 0) return false;
    for (size_t i = 0; i < p.size(); i++) pronta[i] = FD_ISSET(p[i], &f) ? 1 : 0;
#else
    std::vector<pollfd> q;
    for (Presa x : p) q.push_back({x, POLLIN, 0});
    if (poll(q.data(), (nfds_t)q.size(), (int)(attesa * 1000)) <= 0) return false;
    for (size_t i = 0; i < p.size(); i++) pronta[i] = (q[i].revents & POLLIN) ? 1 : 0;
#endif
    return true;
}

// ---------------------------------------------------------------- byte e testi
void Byte::f32le(float x) { uint32_t v; memcpy(&v, &x, 4); i32le((int32_t)v); }
void Byte::f64le(double x) { uint64_t v; memcpy(&v, &x, 8); u64le(v); }

Byti messaggio(const char *tag, const Byti &d) {
    Byte m(8 + d.size());
    m.byte(tag, 4); m.u32be((uint32_t)d.size()); m.byte(d);
    return std::move(m.b);
}
Byti testi(std::initializer_list<std::string> parti) {
    Byti b; bool primo = true;
    for (auto &p : parti) { if (!primo) b.push_back(0); primo = false; b.insert(b.end(), p.begin(), p.end()); }
    return b;
}
Byti latin1(const std::string &t, size_t massimo) {
    Byti b;
    for (size_t i = 0; i < t.size() && b.size() < massimo;) {
        uint8_t c = (uint8_t)t[i];
        int n = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        uint32_t u = c < 0x80 ? c : 63;
        if (n == 2 && i + 1 < t.size()) { uint32_t v = (uint32_t)(c & 0x1F) << 6 | ((uint8_t)t[i + 1] & 0x3F); if (v < 256) u = v; }
        b.push_back((uint8_t)u);
        i += (size_t)n;
    }
    return b;
}
std::string daLatin1(const uint8_t *p, size_t n) {
    std::string s;
    for (size_t i = 0; i < n; i++) { if (p[i] < 0x80) s += (char)p[i]; else { s += (char)(0xC0 | p[i] >> 6); s += (char)(0x80 | (p[i] & 0x3F)); } }
    return s;
}
std::string primoTesto(const uint8_t *p, size_t n, bool latin) {
    size_t k = 0;
    while (k < n && p[k]) k++;
    return latin ? daLatin1(p, k) : std::string((const char *)p, k);
}
std::string accorcia(const std::string &t, size_t massimo) {
    if (t.size() <= massimo) return t;
    size_t n = massimo;
    while (n > 0 && ((uint8_t)t[n] & 0xC0) == 0x80) n--;
    return t.substr(0, n);
}

/// Divide i byte in messaggi MIDI completi (anche con lo "stato corrente").
std::vector<Midi> dividiMIDI(const uint8_t *b, size_t n) {
    std::vector<Midi> out;
    uint8_t stato = 0;
    size_t i = 0;
    while (i < n) {
        uint8_t x = b[i];
        if (x >= 0xF8) { Midi m; m.n = 1; m.b[0] = x; out.push_back(m); i++; continue; }     // tempo reale
        if (x == 0xF2 && i + 2 < n && b[i + 1] < 0x80 && b[i + 2] < 0x80) {                  // posizione nel brano
            Midi m; m.n = 3; m.b[0] = x; m.b[1] = b[i + 1]; m.b[2] = b[i + 2]; out.push_back(m);
            stato = 0; i += 3; continue;
        }
        if (x >= 0xF0) { stato = 0; i++; while (i < n && b[i] < 0x80) i++; continue; }       // sistema / sysex: si salta
        if (x >= 0x80) { stato = x; i++; }
        if (stato == 0) { i++; continue; }                                                  // dati senza stato
        size_t d = (stato & 0xF0) == 0xC0 || (stato & 0xF0) == 0xD0 ? 1 : 2;
        if (i + d > n) break;
        Midi m; m.n = (uint8_t)(1 + d); m.b[0] = stato; m.b[1] = b[i]; if (d == 2) m.b[2] = b[i + 1];
        out.push_back(m);
        i += d;
    }
    return out;
}
