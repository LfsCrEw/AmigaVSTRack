// audiogridder.h - cliente del protocollo 13 di AudioGridder 1.2.0 - SkIzZoLFs / LfsCrew - GPL v3
// Riscritto dai messaggi (AudioGridder e' MIT, Andreas Pohl); nessun codice copiato. Il server per Windows e' solo a 64 bit:
// le strutture sul filo sono le stesse del Mac (little endian, allineamento naturale, size_t di 8 byte) e qui si scrivono
// byte per byte, quindi anche il Bridge a 32 bit manda e legge le stesse cose.
#pragma once
#include "msgpack.h"
#include "rete.h"

enum TipoAG : int32_t {
    AG_QUIT = 1, AG_LISTA = 10, AG_CARICA = 20, AG_CARICATO = 21, AG_MOSTRA = 60, AG_NASCONDI = 61, AG_SCHERMO = 64,
    AG_MOUSE = 66, AG_TASTO = 67, AG_LEGGI_STATO = 70, AG_SCRIVI_STATO = 71, AG_STATO = 72
};
extern int PORTA_AG;                                // 55056; cambia solo nelle prove (--porta-ag)

struct ImmagineAG { int w = 0, h = 0; double scala = 1; Byti dati; };       // dati compressi: WebP, PNG o JPEG

class AudioGridder : public std::enable_shared_from_this<AudioGridder> {
public:
    AudioGridder(const std::string &host, double frequenza, int canaliIn) : host(host), frequenza(frequenza), canaliIn(canaliIn) {}
    ~AudioGridder();
    void collega();
    void chiudi();
    MP listaPlugin();
    int caricaPlugin(const std::string &pid, double attesa);               // -> latenza in campioni
    void misuraPosInfo(int massimo = 512);
    int grandezzaPos() const { return posInfo; }
    int latenzaOra() const { return latenza; }                              // cambia col preset: arriva con ogni blocco
    void mostra();
    void nascondi();
    void mouse(int tipo, float x, float y, bool shift, bool ctrl, bool alt, int rotella);
    void tasti(const std::vector<int> &codici);
    Byti leggiStato(double attesa = 60);
    void scriviStato(const Byti &d);
    // audio: il motore manda a tutti e POI legge le risposte (i plugin lavorano in parallelo)
    struct NotaBlocco { int campione; Midi m; };
    void mandaRichiesta(const std::vector<NotaBlocco> &midi, const float *ingressoPlanare, const Byti &posizione);
    void leggiRisposta(std::vector<float> &uscita, int &canali, int &campioni, double attesa = 1.5);
    void suImmagine(std::function<void(ImmagineAG &&)> f);
private:
    const std::string host; const double frequenza; const int canaliIn;
    static constexpr int canaliOut = 2;
    std::shared_ptr<TCP> cmd, cmdSrv, audio, schermo;
    std::mutex lkCmd, lkImg, lkLeggi;
    std::function<void(ImmagineAG &&)> img;
    std::atomic<int> latenza{0}, posInfo{0};
    Byte richiesta{8192};
    void testa(int nIn, int nMidi);
    void manda(int32_t tipo, const Byti &dati);
    int32_t ricevi(Byti &d, double attesa);
    static void leggiSchermo(std::weak_ptr<AudioGridder> io, std::shared_ptr<TCP> c);
};
