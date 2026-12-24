// servizio.h - la REGIA: il collegamento con VSTRack sull'Amiga - SkIzZoLFs / LfsCrew - GPL v3
// Stesso protocollo del Bridge Mac 1.0y: TCP 9003, etichetta 4 byte + lunghezza u32 big endian + dati; le etichette
// sconosciute si saltano. Le note arrivano anche in UDP sulla stessa porta ("MIDI" + byte).
#pragma once
#include "finestra.h"
#include "motore.h"
#include "registratore.h"
#include "tempo.h"

struct Impostazioni {
    std::string server = "127.0.0.1";               // dove gira AudioGridderServer
    int portaRegia = 9003, portaFinestra = 9002, baseSuono = 9100;
    int bandaFinestra = 700;                        // KB/s massimi verso RackFinestra (0 = senza limite)
    int reteV4 = 550;                               // KB/s che la rete della V4 regge: audio + finestra insieme
    bool limitatore = true, compensa = true;
    std::string amiga;                              // per le prove: indirizzo fisso dell'Amiga
    std::string condivisa;                          // cartella di rete dell'Amiga, se non e' \\<Amiga>\AmigaCondivisa
    void daArgomenti(const std::vector<std::string> &a);
};

class Servizio {
public:
    explicit Servizio(const Impostazioni &imp);
    void avvia();
    void chiudi();                                  // scarica i plugin e saluta (alla fine del programma)

    const Impostazioni imp;
    Tempo tempo;
    Registratore reg;
    std::atomic<int> obiettivo{8};                  // riserva audio in blocchi ("RISE")

    // dal filo dell'audio
    FotoMotore fotoPerMotore();
    void buchiVisti();
    void erroreSlot(Slot &s, const std::shared_ptr<AudioGridder> &ag, const std::string &msg);

    // per la finestrella
    struct Foto {
        struct S { int n, stato, midi, arne, volume, muto, latenza; std::string nome, marca, msg; };
        std::string collegatoDa, agsVersione, finestra, tempo;
        std::string problema;                       // da mettere in evidenza ("" = tutto bene)
        bool agsAcceso = false, serverLocale = true, ahi = false, automatica = false, registra = false;
        std::vector<S> slot; std::array<Riga, RIGHE> righe; std::vector<StatoCanale> canali;
        double freq = FREQ, renderMedio = 0, renderMax = 0;
        int obiettivo = 8, secondiReg = 0, note = 0;
    };
    Foto fotoGUI();
private:
    std::recursive_mutex lk;                        // slot, righe, ip, uscita, finestra
    std::array<Slot, TOT> slot;
    std::array<Riga, RIGHE> righe;
    std::string ip, collegatoDa, agsVersione;
    std::atomic<bool> agsAcceso{false}, agsAlto{false};       // agsAlto = server da amministratore
    const bool serverLocale;
    bool uscitaAHI = false; int freqAHI = 48000;
    std::shared_ptr<FinestraAmiga> fin; Slot *finSlot = nullptr;
    Motore motore{*this};

    std::mutex lkInvio; std::shared_ptr<TCP> c;     // regia
    std::mutex lkCanali; std::map<int, double> parcheggiati; std::set<int> ultimiVeri; int cana = -1;
    std::mutex lkElenco; struct Voce { std::string id, nome, marca, formato; }; std::vector<Voce> elenco, elencoEff;
    std::mutex lkLed; uint32_t led = 0; std::vector<uint8_t> tempoDetto;
    std::mutex lkStatoPlugin;                       // lettura dello stato dei plugin: uno alla volta
    std::mutex lkDiario; std::string diarioTesto; FILE *diario = nullptr;
    std::mutex lkPoi; std::condition_variable cvPoi; std::deque<std::function<void()>> codaPoi;
    std::atomic<bool> riservaAuto{false}; std::atomic<int> riservaBase{8};
    std::atomic<double> tCresciuta{0}, tUltimaNota{0};
    std::atomic<int> noteRicevute{0}, ultimoTetto{-1};
    std::atomic<double> fattoreFin{1.0};             // 1.0yW3: la finestra rallenta da sola se l'Amiga tarda a chiedere suono
    int calmi = 0;                                   // 1.0yW4: giri da 5 s tranquilli di fila (solo dal filo del log)
    std::atomic<bool> finendo{false};

    void poi(std::function<void()> f);              // lavori che il filo dell'audio non deve aspettare
    void invia(const char *tag, const Byti &d = {});
    void avviso(const std::string &t);
    bool collegato();
    void mandaSlot(Slot &s);
    double frequenza();
    std::set<int> canaliUsati();
    void rifaiCanali();
    void riservaTornaBase();
    void cmdElenco(bool effetti);
    void cmdCarica(int n, int midi, int arne, int volume, const std::string &pid, const Byti *stato = nullptr);
    void carica(Slot &s, const std::string &pid, int giro);
    void cmdTogli(int n);
    void cmdGui(int n);
    void chiudiFinestra(const FinestraAmiga *solo = nullptr);
    double tettoFinestra();
    bool audioSoffre();
    void cmdImposta(int n, int midi, int arne, int volume, int muto);
    void cmdLeggiStato(int n);
    void cmdScriviStato(int n, bool ultimo, const uint8_t *p, size_t q);
    void applicaStato(Slot &s);
    void cmdUscita(int modo, uint32_t freq);
    void cmdMixer(int i, int ingresso, int uscita, int volume, int muto, int zitto, int fx);
    void smista(const std::vector<Midi> &m, const char *via);
    void comando(const std::string &tag, const Byti &d);
    void cpuAmiga(const std::string &t);             // W8: "CPUA" da VSTRack 0.27
    double tCpuLog = 0, tScesa = 0;
    std::atomic<bool> cpuCarica{false};
    void filoNote();
    void filoRegia();
    void filoLed();
    void filoServer();
    void filoDiario();
};
