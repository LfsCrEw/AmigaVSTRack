// rete.h - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
// Socket TCP e UDP (Winsock o POSIX). I socket sono tutti NON bloccanti: ogni attesa e' a fette di 0,25 s e guarda se il
// collegamento e' stato chiuso da un altro filo. Cosi' chiudi() sveglia sempre chi aspetta, e il numero del socket non
// torna al sistema finche' qualcuno lo usa (si chiude nel distruttore).
#pragma once
#include "base.h"
#include <memory>
#include <stdexcept>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Presa = SOCKET;
constexpr Presa NIENTE_PRESA = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
using Presa = int;
constexpr Presa NIENTE_PRESA = -1;
#endif

struct Errore : std::runtime_error { using std::runtime_error::runtime_error; };

void avviaRete();
bool indirizzo(const std::string &host, int porta, sockaddr_in &a);
std::string testoIP(const in_addr &a);
std::vector<std::string> indirizziPC();
bool hostLocale(const std::string &host);

constexpr double PER_SEMPRE = -1;

class TCP {
public:
    explicit TCP(Presa s);
    ~TCP();
    TCP(const TCP &) = delete;
    TCP &operator=(const TCP &) = delete;
    static std::shared_ptr<TCP> connetti(const std::string &host, int porta, double attesa);
    void manda(const void *p, size_t n, double pazienza = 30);      // errore se per tanto tempo non passa niente
    void manda(const Byti &b, double pazienza = 30) { manda(b.data(), b.size(), pazienza); }
    void leggi(void *p, size_t n, double attesa);   // attesa = tempo massimo fra un pezzo e l'altro
    Byti leggi(size_t n, double attesa);
    void salta(size_t n, double attesa);
    bool aspetta(double attesa);                    // c'e' qualcosa da leggere?
    void invioCorto(int byte);                      // SO_SNDBUF
    void chiudi();
private:
    Presa s;
    std::atomic<bool> chiusa{false};
};

class Ascoltatore {
public:
    explicit Ascoltatore(int porta);
    ~Ascoltatore();
    std::shared_ptr<TCP> accetta(std::string &da, double attesa);   // nullptr = nessuno entro l'attesa
private:
    Presa s;
};

class UDP {
public:
    explicit UDP(int porta = 0);
    ~UDP();
    void manda(const void *p, size_t n, const sockaddr_in &a);      // non aspetta mai, gli errori si ignorano
    int ricevi(void *p, size_t n, in_addr *da = nullptr);           // non aspetta: -1 = niente
    bool aspetta(double attesa);
    Presa presa() const { return s; }
private:
    Presa s;
};

/// Aspetta che almeno una presa sia leggibile; pronta[i] = 1 per quelle leggibili.
bool aspettaUna(const std::vector<Presa> &p, std::vector<uint8_t> &pronta, double attesa);

// ---------- byte in fila (big endian per l'Amiga, little endian per AudioGridder) ----------
struct Byte {
    Byti b;
    explicit Byte(size_t capienza = 64) { b.reserve(capienza); }
    void u8(int x) { b.push_back((uint8_t)x); }
    void u16be(int x) { u8(x >> 8); u8(x); }
    void u32be(uint32_t x) { for (int s = 24; s >= 0; s -= 8) b.push_back((uint8_t)(x >> s)); }
    void i32le(int32_t x) { uint32_t v = (uint32_t)x; for (int s = 0; s < 32; s += 8) b.push_back((uint8_t)(v >> s)); }
    void u16le(int x) { u8(x); u8(x >> 8); }
    void u64le(uint64_t x) { for (int s = 0; s < 64; s += 8) b.push_back((uint8_t)(x >> s)); }
    void f32le(float x);
    void f64le(double x);
    void zeri(size_t n) { b.insert(b.end(), n, 0); }
    void byte(const Byti &x) { b.insert(b.end(), x.begin(), x.end()); }
    void byte(const void *p, size_t n) { auto q = (const uint8_t *)p; b.insert(b.end(), q, q + n); }
    void testo(const std::string &t) { byte(t.data(), t.size()); }
};
inline int32_t i32le(const uint8_t *b) { return (int32_t)((uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24); }
inline uint64_t u64le(const uint8_t *b) { uint64_t v = 0; for (int k = 7; k >= 0; k--) v = v << 8 | b[k]; return v; }
inline int u16be(const uint8_t *b) { return b[0] << 8 | b[1]; }
inline uint32_t u32be(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }

Byti messaggio(const char *tag, const Byti &d = {});                // etichetta 4 byte + lunghezza u32 be + dati
Byti testi(std::initializer_list<std::string> parti);               // parti separate da \0 (UTF-8)
Byti latin1(const std::string &utf8, size_t massimo);               // per i testi che l'Amiga stampa cosi' come sono
std::string daLatin1(const uint8_t *p, size_t n);
std::string primoTesto(const uint8_t *p, size_t n, bool latin = false);
std::string accorcia(const std::string &utf8, size_t massimo);      // mai a meta' di un carattere

struct Midi { uint8_t n = 0; uint8_t b[3] = {0, 0, 0}; };
std::vector<Midi> dividiMIDI(const uint8_t *b, size_t n);
