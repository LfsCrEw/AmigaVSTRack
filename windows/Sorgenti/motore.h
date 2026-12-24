// motore.h - il motore dell'audio - SkIzZoLFs / LfsCrew - GPL v3
// UN SOLO filo ad alta priorita' serve tutti i canali Arne. L'Amiga fa da orologio: ogni "FILL" di un RackA1 dice quanti
// blocchi gli mancano; quando la coda di quel canale e' vuota il motore fa UN blocco nuovo per TUTTI (strumenti -> righe
// del MIXER con i loro effetti -> uscite) e i plugin lavorano in parallelo. Stesse regole di Motore.swift 1.0y.
#pragma once
#include "audiogridder.h"
#include <array>
#include <climits>
#include <deque>
#include <map>
#include <set>

class Servizio;
using Stereo = std::array<float, BLOCCO * 2>;       // un blocco stereo intrecciato

struct Slot {                                       // i campi si toccano sotto Servizio::lk; le note hanno il loro lock
    int n = 0;
    int stato = 0;                                  // 0 vuoto, 1 si carica, 2 pronto, 3 errore
    int midi = 0, arne = 14, volume = 100, muto = 0;
    std::string nome, marca, formato, msg, pid;
    int latenza = 0;
    std::shared_ptr<AudioGridder> ag;
    int giro = 0;                                   // cresce a ogni carica/togli: un caricamento vecchio non vince
    Byti arriva, daDare;                            // stato del plugin: a pezzi dall'Amiga, completo da dare al plugin
    bool haStato = false;
    std::vector<float> uscita;                      // risposta di AudioGridder: SOLO il filo dell'audio

    void aggiungiNota(double t, const Midi &m) { std::lock_guard<std::mutex> g(lkNote); if (note.size() < 20000) note.push_back({t, m}); }
    void svuotaNote() { std::lock_guard<std::mutex> g(lkNote); note.clear(); }
    std::vector<AudioGridder::NotaBlocco> prendiNote(double inizio, double anticipo, double freq);
private:
    std::mutex lkNote;
    std::vector<std::pair<double, Midi>> note;      // (ora d'arrivo, messaggio)
};

struct Riga { int ingresso = 0, uscita = 13, volume = 100, muto = 0, zitto = 1, fx = 0; };     // fx 0 = bypass

struct FotoMotore {
    struct Strumento { Slot *slot; std::shared_ptr<AudioGridder> ag; int arne, volume, muto; };
    std::vector<Strumento> strumenti;
    std::map<int, std::pair<Slot *, std::shared_ptr<AudioGridder>>> effetti;
    std::array<Riga, RIGHE> righe;
    double freq = FREQ;
    bool ahi = false;
};

/// Quando il FILL tarda: Arne consuma un blocco ogni BLOCCO/47931 s, quindi si sa quanti ne ha finiti (1.0y).
class Previsione {
public:
    void fill(uint32_t suonati, uint32_t buchi, double ora);
    int finiti(double ora) const;                   // blocchi finiti dopo quelli contati nell'ultimo FILL
private:
    static constexpr double passo = BLOCCO / FREQ;
    bool ok = false;
    double base = 0, tUltimo = 0;
    uint32_t s0 = 0, b0 = 0;
};

/// Linea di ritardo stereo (compensazione del ritardo degli effetti). Scrive sempre: la storia c'e' gia' quando serve.
class Ritardo {
public:
    void passa(Stereo &x, int d);
private:
    static constexpr int CAP = 65536;               // fotogrammi (~1,36 s)
    std::vector<float> b = std::vector<float>(2 * CAP, 0.f);
    int w = 0;
};

struct Canale {                                     // SOLO il filo dell'audio
    Canale(int numero, const sockaddr_in &dest);
    int numero;
    UDP u;
    sockaddr_in dest;
    int seq = 0xFFFF, ultimoSeq = 0;
    std::deque<Stereo> coda;
    double ultimoFill = 0, fillVero = 0;
    Previsione prev;
    bool contaBuchi = false; uint32_t buchiBase = 0;
    bool parcheggiato = false;                      // RackA1 tenuto acceso, ma senza suono in rete
    int stCoda = 0, stBuchi = 0, stPicco = 0, limitati = 0;
    float guad = 1;                                 // guadagno del limitatore
    static constexpr size_t LUNGO = 8 + BLOCCO * 4;
    std::array<std::array<uint8_t, LUNGO>, 64> mandati;     // per rimandare quelli che la rete perde ("RIMA")
    std::array<int, 64> mandatiSeq;
    std::array<size_t, 64> mandatiLen{};            // W7: quanti byte ha quel pacchetto (8 = silenzio corto)
    bool silenzioCorto = false;                     // W7: RackA1 0.9 lo dice nel FILL (capacita', bit 0)
    // W8: RackA1 0.10 (bit 1): "N blocchi di silenzio" in 10 byte e FILL radi; conta il numero dei pacchetti, non i byte
    bool multi = false;
    bool ultimoZitto = true;                        // W8: l'ultimo blocco mandato era silenzio
    // W8: con FILL radi, in silenzio la coda scende di 4 prima di riempirsi: 2 blocchi in piu' (fermi di 39 ms = buchi)
    int extra() const { return multi && ultimoZitto ? 2 : 0; }
    int attesaPrimo = 0, attesaN = 0;               // silenzi tenuti da parte per il prossimo pacchetto multiplo
};

struct Diagnosi {                                   // di chi e' il buco: numeri per canale, ogni 5 s
    double pausaMax = 0; int pauseLunghe = 0, codaMin = INT_MAX;
    bool haPersi = false, haRecuperati = false, haA1 = false;
    uint32_t persi = 0, pieni = 0, recuperati = 0;  // contatori totali di RackA1 0.7
    int rimandati = 0, previsti = 0;
    std::array<uint32_t, 3> a1{};                   // RackA1 0.8: fermi piu' lunghi in us (sveglia, ricezione, invio)
};
struct StatoCanale { int numero = 0, coda = 0, buchi = 0, picco = 0, limitati = 0; bool vivo = false, parcheggiato = false; };

class Motore {
public:
    explicit Motore(Servizio &s) : sv(s) {}
    void avvia();
    void imposta(const std::set<int> &canali, const std::string &ip, const std::set<int> &parcheggiati);
    std::vector<StatoCanale> fotografia();
    void leggiDiagnosi(std::map<int, Diagnosi> &d, double &giroMax);
    void leggiRender(double &medio, double &massimo);
    void renderGUI(double &medio, double &massimo);
    static int limita(Canale &c, Stereo &x);        // torna il picco prima del limitatore
private:
    Servizio &sv;
    std::map<int, std::unique_ptr<Canale>> canali;
    std::mutex lkVoluti;
    std::set<int> voluti, parcVoluti; std::string ipVoluto; bool cambiati = true;
    int64_t pos = 0;
    bool haAnticipo = false; double anticipo = 0;
    std::vector<double> storiaAvanti; size_t iStoria = 0;    // W7: "avanti" degli ultimi ~2 s
    double tLogAnticipo = 0, eccessoDetto = 0;
    std::mutex lkStato;
    std::vector<StatoCanale> stato;
    double renderMax = 0, renderMedio = 0, renderMaxFin = 0, tRenderMax = 0, giroMax = 0;
    std::map<int, Diagnosi> diag;
    Byti posBlocco;
    std::map<int, float> guadSlot, guadRiga;
    std::map<int, Ritardo> ritS, ritD, ritR;
    int compensazione = 0;

    struct Lavoro { Slot *s; std::shared_ptr<AudioGridder> ag; std::vector<AudioGridder::NotaBlocco> midi; const Stereo *x; };
    void filo();
    void sincronizza();
    void fill(Canale &c, const uint8_t *p, int n, double ora);
    void prevedi(Canale &c, double ora);
    void rimanda(Canale &c, int primo, int quanti);
    int manda(Canale &c, int n, bool zitto);         // blocchi davvero mandati
    int mandaGiri(Canale &c, int n, bool zitto);
    void svuota(Canale &c);                          // W8: i silenzi tenuti da parte
    // 1.0yW5: un giro del filo non fa piu' di ~4 ms di suono nuovo, poi torna a leggere la rete. Con un plugin pesante
    // (3-6 ms a blocco) 20 blocchi di fila erano 70-80 ms senza leggere i FILL: pause finte, previsione che esagera, "pieni".
    static constexpr double GIRO_MAX = 0.004;
    double tGiro = 0; bool tagliato = false;
    void orologio(double freq, double &inizio, double &ant);
    std::map<int, Stereo> giro(std::vector<Lavoro> &lavori);
    void ritarda(std::map<int, Ritardo> &tab, int k, Stereo &x, int d);
    void rendi();
};
