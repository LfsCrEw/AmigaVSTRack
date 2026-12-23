// audiogridder.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "audiogridder.h"
#include <algorithm>
#include <cstring>
#include <random>

int PORTA_AG = 55056;
constexpr int32_t MESSAGGIO_MAX = 256 << 20;

static void aCaso(uint8_t *p, size_t n) {
    static thread_local std::mt19937_64 g([] { std::random_device r; return (uint64_t)r() << 32 ^ r() ^ (uint64_t)(adesso() * 1e9); }());
    for (size_t i = 0; i < n; i++) p[i] = (uint8_t)(g() >> 24);
}
/// BinaryPayload: int lunghezza + byte
static std::pair<const uint8_t *, size_t> binario(const Byti &d) {
    if (d.size() < 4) return {d.data(), 0};
    int64_t n = std::max<int64_t>(0, std::min<int64_t>(i32le(d.data()), (int64_t)d.size() - 4));
    return {d.data() + 4, (size_t)n};
}
static std::string inJSON(const std::string &s) {
    std::string r = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') { r += '\\'; r += c; }
        else if ((uint8_t)c < 0x20) r += fmt("\\u%04x", c);
        else r += c;
    }
    return r + "\"";
}
/// Il valore di "chiave" al primo livello di un oggetto JSON piatto (basta per la risposta di AddPlugin).
static std::string daJSON(const std::string &j, const std::string &chiave) {
    size_t i = 0; int livello = 0;
    auto testo = [&](std::string &o) {                                      // j[i] == '"'
        o.clear(); i++;
        while (i < j.size() && j[i] != '"') {
            if (j[i] == '\\' && i + 1 < j.size()) { i++; o += j[i] == 'n' ? ' ' : j[i]; i++; }
            else o += j[i++];
        }
        i++;
    };
    std::string t;
    while (i < j.size()) {
        char c = j[i];
        if (c == '{' || c == '[') { livello++; i++; }
        else if (c == '}' || c == ']') { livello--; i++; }
        else if (c == '"') {
            testo(t);
            size_t k = i;
            while (k < j.size() && isspace((uint8_t)j[k])) k++;
            if (livello == 1 && k < j.size() && j[k] == ':' && t == chiave) {
                i = k + 1;
                while (i < j.size() && isspace((uint8_t)j[i])) i++;
                if (i < j.size() && j[i] == '"') { testo(t); return t; }
                size_t f = j.find_first_of(",}] \r\n", i);
                return j.substr(i, f == std::string::npos ? f : f - i);
            }
        } else i++;
    }
    return "";
}

AudioGridder::~AudioGridder() { for (auto &c : {cmd, cmdSrv, audio, schermo}) if (c) c->chiudi(); }

void AudioGridder::collega() {
    Byti h;
    {
        auto s = TCP::connetti(host, PORTA_AG, 5);
        uint8_t id[8]; aCaso(id, 8);
        Byte r(64);
        r.i32le(13); r.i32le(canaliIn); r.i32le(canaliOut); r.i32le(0);     // protocollo, ingressi, uscite, sidechain
        r.f64le(frequenza); r.i32le(BLOCCO); r.u8(0); r.zeri(3);            // frequenza, campioni, double = no
        r.byte(id, 8); r.zeri(8); r.u64le(canaliIn == 0 ? (1u << canaliOut) - 1 : ~0ull); r.zeri(8);
        s->manda(r.b);
        h = s->leggi(36, 40);                       // il server avvia un processo a parte per noi: su un PC lento ci vuole
    }
    int porta = i32le(h.data() + 8);
    if (porta <= 0 || porta > 65535) throw Errore(fmt(T("AudioGridder: porta strana (%d)", "AudioGridder: strange port (%d)"), porta));
    std::shared_ptr<TCP> c[4];
    for (auto &x : c) { x = TCP::connetti(host, porta, 10); dormi(0.05); }  // il server li accetta uno alla volta, in quest'ordine
    { std::lock_guard<std::mutex> g(lkCmd); cmd = c[0]; }
    cmdSrv = c[1]; audio = c[2]; schermo = c[3];
    // il server manda messaggi suoi e immagini: vanno letti SEMPRE, se no i suoi buffer si riempiono e si ferma
    avviaFilo([s = c[1]] { try { for (;;) s->salta(1, PER_SEMPRE); } catch (const Errore &) {} });
    std::weak_ptr<AudioGridder> io = shared_from_this();
    avviaFilo([io, s = c[3]] { leggiSchermo(io, s); });
}
void AudioGridder::suImmagine(std::function<void(ImmagineAG &&)> f) { std::lock_guard<std::mutex> g(lkImg); img = std::move(f); }

/// ScreenCapture: {int w, h, wPadded, hPadded; double scala; size_t n} 32 byte + immagine compressa.
void AudioGridder::leggiSchermo(std::weak_ptr<AudioGridder> io, std::shared_ptr<TCP> c) {
    try {
        for (;;) {
            Byti h = c->leggi(8, PER_SEMPRE);
            int32_t tipo = i32le(h.data()), n = i32le(h.data() + 4);
            if (n < 0 || n > MESSAGGIO_MAX) return;
            Byti d = c->leggi((size_t)n, 30);
            if (tipo != AG_SCHERMO || n < 32) continue;
            auto a = io.lock();
            if (!a) return;
            std::function<void(ImmagineAG &&)> f;
            { std::lock_guard<std::mutex> g(a->lkImg); f = a->img; }
            if (!f) continue;
            ImmagineAG m;
            m.w = i32le(d.data()); m.h = i32le(d.data() + 4);
            uint64_t s = u64le(d.data() + 16); memcpy(&m.scala, &s, 8);
            size_t nb = (size_t)std::min<uint64_t>(u64le(d.data() + 24), d.size() - 32);
            m.dati.assign(d.begin() + 32, d.begin() + 32 + (ptrdiff_t)nb);
            f(std::move(m));
        }
    } catch (const Errore &) {}
}
void AudioGridder::chiudi() {
    suImmagine(nullptr);
    try { nascondi(); manda(AG_QUIT, {}); } catch (const Errore &) {}
    for (auto &c : {cmd, cmdSrv, audio, schermo}) if (c) c->chiudi();
}

// ---------------------------------------------------------------- messaggi
void AudioGridder::manda(int32_t tipo, const Byti &dati) {
    Byte m(8 + dati.size());
    m.i32le(tipo); m.i32le((int32_t)dati.size()); m.byte(dati);
    std::lock_guard<std::mutex> g(lkCmd);
    if (!cmd) throw Errore(T("non collegato", "not connected"));
    cmd->manda(m.b);
}
int32_t AudioGridder::ricevi(Byti &d, double attesa) {
    std::shared_ptr<TCP> c;
    { std::lock_guard<std::mutex> g(lkCmd); c = cmd; }
    if (!c) throw Errore(T("non collegato", "not connected"));
    Byti h = c->leggi(8, attesa);
    int32_t n = i32le(h.data() + 4);
    if (n < 0 || n > MESSAGGIO_MAX) throw Errore(T("AudioGridder: messaggio strano", "AudioGridder: strange message"));
    d = c->leggi((size_t)n, attesa);
    return i32le(h.data());
}
MP AudioGridder::listaPlugin() {
    Byti d;
    int32_t t = ricevi(d, 30);
    if (t != AG_LISTA) throw Errore(fmt(T("aspettavo l'elenco dei plugin, arrivato il tipo %d", "expected the plugin list, got type %d"), (int)t));
    auto b = binario(d);
    return leggiMP(b.first, b.second);
}
int AudioGridder::caricaPlugin(const std::string &pid, double attesa) {
    std::string j = "{\"id\":" + inJSON(pid) + ",\"settings\":\"\",\"layout\":\"\",\"monoChannels\":0}";
    Byte p(j.size() + 4); p.i32le((int32_t)j.size()); p.testo(j);
    manda(AG_CARICA, p.b);
    Byti d;
    int32_t t = ricevi(d, attesa);
    if (t != AG_CARICATO) throw Errore(fmt(T("aspettavo il risultato del caricamento, arrivato il tipo %d", "expected the load result, got type %d"), (int)t));
    auto b = binario(d);
    std::string ris((const char *)b.first, b.second);
    if (daJSON(ris, "success") != "true") {
        std::string e = daJSON(ris, "err");
        throw Errore(T("il server non ha caricato il plugin: ", "the server did not load the plugin: ") + (e.empty() ? "?" : e));
    }
    for (int k = 0; k < 2; k++) ricevi(d, attesa);                           // poi arrivano preset e parametri: si leggono
    int l = atoi(daJSON(ris, "latency").c_str());
    latenza = std::max(0, l);
    return latenza;
}
void AudioGridder::mostra() { manda(AG_MOSTRA, Byti(16, 0)); }
void AudioGridder::nascondi() { manda(AG_NASCONDI, Byti(4, 0)); }
void AudioGridder::mouse(int tipo, float x, float y, bool shift, bool ctrl, bool alt, int rotella) {
    Byte p(28);
    p.u8(tipo); p.zeri(3); p.f32le(x); p.f32le(y); p.u8(shift); p.u8(ctrl); p.u8(alt); p.zeri(1);
    p.f32le(0); p.f32le((float)rotella / 120); p.u8(0); p.zeri(3);
    manda(AG_MOUSE, p.b);
}
void AudioGridder::tasti(const std::vector<int> &codici) {
    Byte p; p.i32le((int32_t)codici.size() * 2);
    for (int c : codici) p.u16le(c);
    manda(AG_TASTO, p.b);
}

// ---------------------------------------------------------------- stato del plugin
Byti AudioGridder::leggiStato(double attesa) {
    std::lock_guard<std::mutex> uno(lkLeggi);
    manda(AG_LEGGI_STATO, Byti(4, 0));
    double fine = adesso() + attesa;
    Byti d;
    for (;;) {
        int32_t t = ricevi(d, std::max(1.0, fine - adesso()));
        if (t == AG_STATO) { auto b = binario(d); return Byti(b.first, b.first + b.second); }
        if (adesso() > fine) throw Errore(T("il server non ha mandato lo stato del plugin", "the server did not send the plugin state"));
    }
}
/// SetPluginSettings SUBITO seguito da PluginSettings: partono insieme, in mezzo non entra niente.
void AudioGridder::scriviStato(const Byti &d) {
    Byte m(24 + d.size());
    m.i32le(AG_SCRIVI_STATO); m.i32le(4); m.i32le(0);
    m.i32le(AG_STATO); m.i32le((int32_t)d.size() + 4); m.i32le((int32_t)d.size()); m.byte(d);
    std::lock_guard<std::mutex> g(lkCmd);
    if (!cmd) throw Errore(T("non collegato", "not connected"));
    cmd->manda(m.b);
}

// ---------------------------------------------------------------- audio
void AudioGridder::testa(int nIn, int nMidi) {
    uint8_t id[16]; aCaso(id, 16);
    richiesta.b.clear();
    richiesta.i32le(nIn); richiesta.i32le(nIn > 0 ? BLOCCO : 0); richiesta.i32le(canaliOut); richiesta.i32le(BLOCCO); richiesta.i32le(nMidi);
    richiesta.u8(0); richiesta.byte(id, 16); richiesta.zeri(3);             // 40 byte
}
void AudioGridder::mandaRichiesta(const std::vector<NotaBlocco> &midi, const float *x, const Byti &pos) {
    if (!audio) throw Errore(T("non collegato", "not connected"));
    int nIn = x ? canaliIn : 0;
    testa(nIn, (int)midi.size());
    if (nIn > 0) richiesta.byte(x, (size_t)nIn * BLOCCO * sizeof(float));   // x86, x64 e ARM64 sono little endian
    for (auto &e : midi) { richiesta.i32le(e.campione); richiesta.i32le(e.m.n); richiesta.byte(e.m.b, e.m.n); }
    if ((int)pos.size() == posInfo) richiesta.byte(pos); else richiesta.zeri((size_t)posInfo);
    audio->manda(richiesta.b);
}
void AudioGridder::leggiRisposta(std::vector<float> &uscita, int &canali, int &campioni, double attesa) {
    if (!audio) throw Errore(T("non collegato", "not connected"));
    uint8_t h[16];
    audio->leggi(h, 16, attesa);
    canali = i32le(h); campioni = i32le(h + 4);
    int nMidi = i32le(h + 8);
    latenza = std::max(0, i32le(h + 12));
    if (canali < 0 || canali > 64 || campioni < 0 || campioni > 65536 || nMidi < 0 || nMidi > 100000)
        throw Errore(T("risposta audio strana", "strange audio reply"));
    size_t n = (size_t)canali * (size_t)campioni;
    if (uscita.size() < n) uscita.resize(n);
    if (n) audio->leggi(uscita.data(), n * 4, attesa);
    for (int k = 0; k < nMidi; k++) {
        uint8_t e[8];
        audio->leggi(e, 8, attesa);
        int32_t l = i32le(e + 4);
        if (l < 0 || l > MESSAGGIO_MAX) throw Errore(T("risposta audio strana", "strange audio reply"));
        audio->salta((size_t)l, attesa);
    }
}
/// La grandezza della PositionInfo di JUCE non e' scritta da nessuna parte: si misura. Si manda l'intestazione (solo
/// MIDI) e poi zeri a gruppi di 8 byte finche' il server risponde.
void AudioGridder::misuraPosInfo(int massimo) {
    if (!audio) throw Errore(T("non collegato", "not connected"));
    testa(0, 0);
    audio->manda(richiesta.b);
    for (int mandati = 8; mandati <= massimo; mandati += 8) {
        audio->manda(Byti(8, 0));
        if (!audio->aspetta(0.15)) continue;
        posInfo = mandati;
        std::vector<float> scarto; int ch, ns;
        leggiRisposta(scarto, ch, ns, 5);
        return;
    }
    throw Errore(fmt(T("il server non risponde: PositionInfo piu' grande di %d byte?", "no answer from the server: PositionInfo larger than %d bytes?"), massimo));
}
