// finestra.h - la finestra ORIGINALE del plugin sull'Amiga (RackFinestra, TCP 9002) - SkIzZoLFs / LfsCrew - GPL v3
// Si fotografa solo la finestra del plugin, si confronta con l'ultima mandata a quadretti 32x32 e i quadretti cambiati
// partono come rettangoli RGB24 compressi LZ4, dosati perche' la V4 non perda pacchetti audio.
// PROTOCOLLO (big endian): etichetta 4 byte + lunghezza u32 + contenuto.
//   Bridge -> Amiga  "WIND" u16 w, h, titolo | "RECT" u16 x,y,w,h, u8 tipo (0 crudo, 1 LZ4, 2 LZ4 del XOR), u8 0, u16 0, dati
//                    "QFIN" immagine finita: l'Amiga la mostra ora | "FINE"
//   Amiga -> Bridge  "MOUS" u8 tipo, u8 tasti, u16 x, y, s16 rotella | "TAST" u8 tipo, valore, mod | "SIZE" u16 w,h | "CAPA" | "CHIU"
#pragma once
#include "rete.h"
#include <condition_variable>

struct Quadro { int w = 0, h = 0; Byti px; };       // BGRA, righe di w*4 byte, dall'alto in basso

/// La finestra del plugin su QUESTO computer: foto, mouse e tasti veri. Su Windows la fa plugin_win.cpp.
class PluginLocale {
public:
    virtual ~PluginLocale() = default;
    virtual bool foto(Quadro &q) = 0;               // false = finestra non (ancora) trovata
    virtual void mouse(int tipo, double x, double y, int tasti, int rotella) = 0;   // x, y in punti della foto
    virtual void tasto(int tipo, int valore, int mod) = 0;
};
std::shared_ptr<PluginLocale> creaPluginLocale(const std::string &titolo, std::function<void(int &, int &)> misuraAG);
/// WebP (se Windows ha il lettore), PNG, JPEG -> BGRA
bool decodificaImmagine(const Byti &dati, Quadro &q);
/// I codici di AudioGridder per un tasto dell'Amiga (server su un altro PC). Vuoto = non si sa fare.
std::vector<int> codiciTastoAG(int tipo, int valore, int mod);

Quadro rimpicciolisci(const Quadro &q, int w, int h);

struct ImmagineAG;
class FinestraAmiga : public std::enable_shared_from_this<FinestraAmiga> {
public:
    FinestraAmiga(const std::string &ip, int porta, const std::string &titolo, double banda, bool locale)
        : ip(ip), porta(porta), titolo(titolo), banda(banda), locale(locale) {}
    std::function<void(int, float, float, bool, bool, bool, int)> agMouse;
    std::function<void(const std::vector<int> &)> agTasti;
    std::function<bool()> audioSoffre;
    std::function<double()> tettoOra;               // byte/s che l'audio lascia liberi (0 = nessun tetto in piu')
    std::function<void()> chiusaDaAmiga;
    void collega();
    void chiudi();
    void daAudioGridder(ImmagineAG &&m);
    /// quadretti cambiati -> messaggi RECT + QFIN (vecchia vuota = tutto). Statica per poterla provare da sola.
    static Byti cambi(const Byti &vecchia, const Byti &nuova, int w, int h, bool xorOk);
    static Byti inRGB(const Quadro &q);
    std::atomic<bool> attiva{false};
    std::atomic<int> mandate{0}, saltate{0};
    std::atomic<uint64_t> byte{0};
    bool eLocale() const { return locale; }
private:
    const std::string ip; const int porta; const std::string titolo; const double banda; const bool locale;
    std::shared_ptr<TCP> s;
    std::shared_ptr<PluginLocale> plugin;
    std::mutex lk; std::condition_variable cv;
    std::timed_mutex lkInvio;
    std::atomic<bool> finito{false};
    bool haUltima = false, rifai = false, dettoNonLetta = false;
    Quadro ultima, ultimaFatta, sommaAG;
    int spazioW = 0, spazioH = 0, inviataW = 0, inviataH = 0, capa = 0, agW = 0, agH = 0;
    double fattX = 1, fattY = 1;
    double credito = 32768, tCredito = 0;
    bool metti(Quadro &&q);                         // false = scartata, l'audio ha la precedenza
    void filoFoto();
    void filoManda();
    void filoAscolta();
    void spedisci(const Byti &b, bool dosato);
};
