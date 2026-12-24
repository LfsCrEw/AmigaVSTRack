// servizio.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "servizio.h"
#include "sistema.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>

using Chiave = std::lock_guard<std::recursive_mutex>;
using Blocca = std::lock_guard<std::mutex>;

static std::string minuscolo(std::string s) { for (auto &c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }
static int msBlocchi(int b) { return b * BLOCCO * 1000 / 47931; }
static std::string dove(int n) {
    return n >= EFF_BASE ? fmt(T("MIXER riga %d effetto %d", "MIXER row %d effect %d"), (n - EFF_BASE) / POSTI + 1, (n - EFF_BASE) % POSTI + 1) : fmt("slot %d", n);
}

void Impostazioni::daArgomenti(const std::vector<std::string> &a) {
    auto numero = [](const std::string &s, int min, int max, int &v) { int x = atoi(s.c_str()); if (!s.empty() && isdigit((uint8_t)s[0]) && x >= min && x <= max) v = x; };
    for (size_t i = 0; i < a.size(); i++) {
        const std::string &x = a[i];
        if (x == "--senza-limitatore") { limitatore = false; continue; }
        if (x == "--senza-compensazione") { compensa = false; continue; }
        if (i + 1 >= a.size() || x.compare(0, 2, "--") != 0) continue;
        const std::string &v = a[i + 1];
        if (x == "--server") server = v;
        else if (x == "--porta-regia") numero(v, 1, 65535, portaRegia);
        else if (x == "--porta-ag") numero(v, 1, 65535, PORTA_AG);
        else if (x == "--porta-finestra") numero(v, 1, 65535, portaFinestra);
        else if (x == "--base-suono") numero(v, 1, 65500, baseSuono);
        else if (x == "--banda-finestra") numero(v, 0, 100000, bandaFinestra);
        else if (x == "--rete-v4") numero(v, 0, 100000, reteV4);
        else if (x == "--amiga") amiga = v;
        else if (x == "--condivisa") condivisa = v;
        else continue;
        i++;
    }
}

Servizio::Servizio(const Impostazioni &i) : imp(i), serverLocale(hostLocale(i.server)) {
    for (int n = 0; n < TOT; n++) slot[(size_t)n].n = n;
    reg.stato = [this](int codice, int sec, const std::string &t) {
        Byte b; b.u8(codice); b.u32be((uint32_t)sec); b.byte(latin1(t, 200));
        invia("REGS", b.b);
        if (codice != 1) scriviLog(std::string(T("registrazione: ", "recording: ")) + (codice == 0 ? T("ferma ", "stopped ") : codice == 2 ? T("ERRORE ", "ERROR ") : T("copio sull'Amiga ", "copying to the Amiga ")) + t);
    };
    reg.avvisa = [this](const std::string &t) { avviso(t); };
    reg.percorsoAmiga = [this](const std::string &p) -> std::string {       // "Dati:Musica/Prove" -> \\amiga\AmigaCondivisa\Dati\Musica\Prove
        size_t d = p.find(':');
        if (d == std::string::npos || d == 0) return "";
        std::string base = imp.condivisa;
        if (base.empty()) { Chiave g(lk); if (ip.empty()) return ""; base = "\\\\" + ip + "\\AmigaCondivisa"; }
        std::string r = unisci(unisci(base, p.substr(0, d)), p.substr(d + 1));
#ifdef _WIN32
        std::replace(r.begin(), r.end(), '/', '\\');
#endif
        return r;
    };
    diario = apriFile(unisci(cartellaDati(), "diario_note.txt"), "wb");
}

// ---------------------------------------------------------------- invio all'Amiga
void Servizio::poi(std::function<void()> f) { { Blocca g(lkPoi); codaPoi.push_back(std::move(f)); } cvPoi.notify_one(); }
void Servizio::invia(const char *tag, const Byti &d) {
    Blocca g(lkInvio);
    if (!c) return;
    try { c->manda(messaggio(tag, d), 10); }
    catch (const Errore &) { c->chiudi(); c = nullptr; }                    // un messaggio a meta' rovina tutti quelli dopo
}
void Servizio::avviso(const std::string &t) { scriviLog(t); invia("AVVI", latin1(t, 110)); }
bool Servizio::collegato() { Blocca g(lkInvio); return c != nullptr; }
void Servizio::mandaSlot(Slot &s) {
    Byte b(128);
    {
        Chiave g(lk);
        b.u8(s.n); b.u8(s.stato); b.u8(s.midi); b.u8(s.arne); b.u8(std::min(255, s.volume)); b.u8(s.muto); b.u16be(std::min(65535, s.latenza));
        b.byte(testi({s.nome, s.marca, s.formato, s.msg, s.pid}));
    }
    invia("SLOT", b.b);
}

// ---------------------------------------------------------------- riserva automatica
// "RISE" con il bit 0x80 = automatica: a un buco cresce di 2 blocchi (~11 ms) fino a 16, al massimo una volta al secondo;
// torna alla base solo a brano fermo, cosi' mentre si suona lo spostamento resta fisso.
void Servizio::buchiVisti() {
    int o = obiettivo;
    double ora = adesso();
    if (!riservaAuto || o >= 16 || ora - tCresciuta <= 1) return;
    tCresciuta = ora;
    obiettivo = o = std::min(16, o + 2);
    poi([o] { scriviLog(fmt(T("riserva automatica: buco -> %d blocchi (~%d ms), torna giu' dopo 15 s senza buchi", "automatic reserve: gap -> %d blocks (~%d ms), goes back down after 15 s without gaps"), o, msBlocchi(o))); });
}
/// W8 (24/12/2026, "perde il tempo"): la riserva cresciuta per un buco restava alta fino a brano fermo (anche 85 ms invece
/// di 42). Ora scende anche suonando: dopo 15 s senza buchi, 2 blocchi ogni 5 s; le note seguono senza scatti.
void Servizio::riservaTornaBase() {
    double ora = adesso();
    if (!riservaAuto || obiettivo <= riservaBase) return;
    if (ora - tUltimaNota > 10 && ora - tCresciuta > 10) {
        obiettivo = riservaBase.load();
        scriviLog(fmt(T("riserva automatica: brano fermo -> di nuovo %d blocchi (~%d ms)", "automatic reserve: song stopped -> back to %d blocks (~%d ms)"), obiettivo.load(), msBlocchi(obiettivo)));
    } else if (ora - tCresciuta > 15 && ora - tScesa >= 5) {
        obiettivo = std::max(riservaBase.load(), obiettivo.load() - 2); tScesa = ora;
        scriviLog(fmt(T("riserva automatica: 15 s senza buchi -> %d blocchi (~%d ms)", "automatic reserve: 15 s without gaps -> %d blocks (~%d ms)"), obiettivo.load(), msBlocchi(obiettivo)));
    }
}

// ---------------------------------------------------------------- slot e canali
double Servizio::frequenza() { Chiave g(lk); return uscitaAHI ? (double)freqAHI : FREQ; }
FotoMotore Servizio::fotoPerMotore() {
    FotoMotore f;
    Chiave g(lk);
    for (auto &s : slot) {
        if (s.stato != 2 || !s.ag) continue;
        if (s.n < SLOT_MAX) f.strumenti.push_back({&s, s.ag, s.arne, s.volume, s.muto});
        else f.effetti[s.n] = {&s, s.ag};
    }
    f.righe = righe;
    f.ahi = uscitaAHI; f.freq = uscitaAHI ? (double)freqAHI : FREQ;
    return f;
}
/// Canali Arne che suonano: quelli degli strumenti pronti (tolti quelli zittiti da una riga) + le uscite delle righe.
std::set<int> Servizio::canaliUsati() {
    Chiave g(lk);
    std::set<int> strum, zitti, usati;
    for (int n = 0; n < SLOT_MAX; n++) if (slot[(size_t)n].stato == 2) strum.insert(slot[(size_t)n].arne);
    if (strum.empty()) return {};
    usati = strum;
    for (auto &r : righe) if (r.ingresso && r.zitto) { if (r.ingresso == 255) usati.clear(); else usati.erase(r.ingresso); }
    for (auto &r : righe) if (r.ingresso) usati.insert(r.uscita);
    return usati;
}
/// Un canale che smette di servire resta "parcheggiato" 20 s (al massimo 2): se torna subito, il RackA1 e' ancora li'.
void Servizio::rifaiCanali() {
    Blocca uno(lkCanali);
    std::set<int> veri = canaliUsati(), usati = veri, parc;
    double ora = adesso();
    for (int x : ultimiVeri) if (!veri.count(x)) parcheggiati[x] = ora;
    for (auto it = parcheggiati.begin(); it != parcheggiati.end();) it = veri.count(it->first) || ora - it->second >= 20 ? parcheggiati.erase(it) : std::next(it);
    while (parcheggiati.size() > 2)
        parcheggiati.erase(std::min_element(parcheggiati.begin(), parcheggiati.end(), [](auto &a, auto &b) { return a.second < b.second; }));
    ultimiVeri = veri;
    for (auto &x : parcheggiati) { usati.insert(x.first); parc.insert(x.first); }
    int m = 0;
    for (int x : usati) m |= 1 << x;
    std::string a; bool ahi;
    { Chiave g(lk); a = ip; ahi = uscitaAHI; }
    if (ahi) { parc.clear(); usati = usati.empty() ? std::set<int>{} : std::set<int>{0}; }
    motore.imposta(usati, a, parc);
    if (m != cana && collegato()) { cana = m; Byte b; b.u16be(m); invia("CANA", b.b); }
}
/// Chiamata anche dal filo dell'audio: cambia lo stato subito, il resto (rete, log) lo fa un altro filo.
void Servizio::erroreSlot(Slot &s, const std::shared_ptr<AudioGridder> &ag, const std::string &msg) {
    {
        Chiave g(lk);
        if (s.ag != ag || s.stato != 2) return;                             // tolto nel frattempo: l'errore non e' suo
        s.stato = 3; s.msg = accorcia(msg, 100);
    }
    Slot *p = &s;
    poi([this, p, msg] { scriviLog(dove(p->n) + ": " + msg); rifaiCanali(); mandaSlot(*p); });
}

// ---------------------------------------------------------------- elenco dei plugin
/// AudioGridder da' l'elenco ADATTO al collegamento: senza ingressi solo gli strumenti, con 2 ingressi gli effetti.
void Servizio::cmdElenco(bool effetti) {
    avviaFilo([this, effetti] {
        const char *fine = effetti ? "EFIN" : "PFIN";
        try {
            auto ag = std::make_shared<AudioGridder>(imp.server, FREQ, effetti ? 2 : 0);
            ag->collega();
            MP pl = ag->listaPlugin();
            ag->chiudi();
            auto l = pl.campo({"plugins", "list"});
            auto numero = [](const std::string &f) { std::string m = minuscolo(f); return m == "vst3" ? 0 : m == "vst" ? 1 : m == "audiounit" ? 2 : 3; };
            struct V { Voce v; int sezione; std::string k1, k2; };
            std::vector<V> lista;
            for (const MP *p : l ? l->elementi() : pl.elementi()) {
                bool strum; auto i = p->campo({"isInstrument", "instrument"});
                if (!i || !i->vero(strum)) { std::string cat = minuscolo(p->testoDi({"category", "type"})); strum = cat.find("instrument") != std::string::npos || cat.find("synth") != std::string::npos; }
                if (strum == effetti) continue;
                V v; v.v = {p->testoDi({"id"}), p->testoDi({"name"}), p->testoDi({"company", "manufacturer"}), p->testoDi({"type", "format"})};
                int f = numero(v.v.formato);
                v.sezione = f == 2 ? 0 : f == 1 ? 1 : f == 0 ? 2 : 3;      // AU, VST, VST3; dentro per marca, poi per nome
                v.k1 = minuscolo(v.v.marca); v.k2 = minuscolo(v.v.nome);
                lista.push_back(std::move(v));
            }
            std::sort(lista.begin(), lista.end(), [](const V &a, const V &b) { return std::tie(a.sezione, a.k1, a.k2) < std::tie(b.sezione, b.k1, b.k2); });
            if (lista.size() > 65535) lista.resize(65535);
            { Blocca g(lkElenco); auto &e = effetti ? elencoEff : elenco; e.clear(); for (auto &v : lista) e.push_back(v.v); }
            int n = 0;
            for (auto &v : lista) {
                Byte b(96);
                b.u16be(n++); b.u8(numero(v.v.formato)); b.u8(0); b.byte(testi({v.v.id, v.v.nome, v.v.marca}));
                invia(effetti ? "EFFE" : "PLUG", b.b);
            }
            Byte b; b.u16be(n); invia(fine, b.b);
            scriviLog(fmt(effetti ? T("elenco: %d effetti mandati all'Amiga", "list: %d effects sent to the Amiga") : T("elenco: %d strumenti mandati all'Amiga", "list: %d instruments sent to the Amiga"), n));
        } catch (const Errore &e) {
            avviso(std::string(T("Elenco dei plugin non letto: AudioGridderServer acceso? (", "Plugin list not read: is AudioGridderServer running? (")) + e.what() + ")");
            invia(fine, Byti{0, 0});
        }
    });
}

// ---------------------------------------------------------------- carica / togli
void Servizio::cmdCarica(int n, int midi, int arne, int volume, const std::string &pid, const Byti *stato) {
    Slot &s = slot[(size_t)n];
    if (n < SLOT_MAX && (arne < 4 || arne > 15)) arne = 14;                 // fuori dai canali Arne a 16 bit
    bool pieno; { Chiave g(lk); pieno = s.stato != 0; }
    if (pieno) cmdTogli(n);
    Voce v; bool c_e = false;
    {
        Blocca g(lkElenco);
        for (auto e : {&elenco, &elencoEff}) for (auto &x : *e) if (!c_e && x.id == pid) { v = x; c_e = true; }
    }
    if (!c_e) {                                     // progetto aperto prima dell'elenco: nome dall'id, "VST3-Mini V3-6d4e5733"
        size_t a = pid.find('-'), b = pid.rfind('-');
        v.nome = pid;
        if (a != std::string::npos && b > a) { v.formato = pid.substr(0, a); v.nome = pid.substr(a + 1, b - a - 1); }
    }
    int giro;
    {
        Chiave g(lk);
        s.stato = 1; s.midi = midi; s.arne = arne; s.volume = volume; s.muto = 0;
        s.nome = v.nome; s.marca = v.marca; s.formato = v.formato; s.msg = T("si carica...", "loading...");
        s.pid = pid; s.arriva.clear(); s.haStato = stato != nullptr; s.daDare = stato ? *stato : Byti();
        giro = ++s.giro;
    }
    mandaSlot(s);
    avviaFilo([this, &s, pid, giro] { carica(s, pid, giro); });
}
void Servizio::carica(Slot &s, const std::string &pid, int giro) {
    std::shared_ptr<AudioGridder> ag;
    try {
        double f = frequenza();
        ag = std::make_shared<AudioGridder>(imp.server, f, s.n >= EFF_BASE ? 2 : 0);
        ag->collega();
        ag->listaPlugin();                          // AudioGridder manda sempre prima l'elenco: va letto
        int lat = ag->caricaPlugin(pid, 240);       // certi plugin ci mettono anche minuti
        ag->misuraPosInfo();
        if (ag->grandezzaPos() != POSINFO_JUCE7)
            scriviLog(fmt(T("AudioGridder: posizione di %d byte, non la conosco: niente tempo ai plugin", "AudioGridder: %d byte position, unknown to me: no tempo to the plugins"), ag->grandezzaPos()));
        std::string riga;
        {
            Chiave g(lk);
            if (s.stato == 1 && s.giro == giro) {
                s.ag = ag; s.latenza = lat; s.stato = 2; s.msg.clear();
                riga = dove(s.n) + ": " + s.nome + " (" + s.formato + ") " + T("pronto", "ready");
                if (s.n < SLOT_MAX) riga += fmt(", MIDI %s, Arne %d", s.midi ? std::to_string(s.midi).c_str() : T("tutti", "all"), s.arne);
                if (lat > 0) riga += fmt(T(", latenza %d campioni = %d ms", ", latency %d samples = %d ms"), lat, (int)(lat * 1000.0 / f));
            }
        }
        if (riga.empty()) { ag->chiudi(); return; }                         // tolto o ricaricato intanto
        scriviLog(riga);
        rifaiCanali();
        mandaSlot(s);
        applicaStato(s);                            // progetto aperto: lo stato salvato era gia' arrivato
    } catch (const Errore &e) {
        if (ag) ag->chiudi();
        {
            Chiave g(lk);
            if (s.giro != giro || s.stato != 1) return;
            s.stato = 3; s.msg = accorcia(std::string(T("non si carica: ", "does not load: ")) + e.what(), 100);
        }
        scriviLog(dove(s.n) + ": " + e.what());
        rifaiCanali(); mandaSlot(s);
    }
}
void Servizio::cmdTogli(int n) {
    Slot &s = slot[(size_t)n];
    bool mia; { Chiave g(lk); mia = finSlot == &s; }
    if (mia) chiudiFinestra();                      // prima la finestra (serve ancora s.ag)
    std::shared_ptr<AudioGridder> ag;
    {
        Chiave g(lk);
        ag.swap(s.ag);
        s.stato = 0; s.latenza = 0; s.giro++; s.haStato = false;
        for (auto t : {&s.nome, &s.marca, &s.formato, &s.msg, &s.pid}) t->clear();
        s.arriva.clear(); s.daDare.clear();
    }
    s.svuotaNote();
    rifaiCanali();
    if (ag) avviaFilo([ag] { dormi(0.1); ag->chiudi(); });                  // il motore puo' essere a meta' di un blocco con lui
    mandaSlot(s);
}

// ---------------------------------------------------------------- finestra del plugin sull'Amiga
void Servizio::cmdGui(int n) {
    Slot &s = slot[(size_t)n];
    std::shared_ptr<AudioGridder> ag; std::string amiga, nome;
    { Chiave g(lk); if (s.stato == 2) ag = s.ag; amiga = ip; nome = s.nome; }
    if (!ag || amiga.empty()) return;
    if (serverLocale && agsAlto)                    // (l'Amiga ne mostra al massimo 110 caratteri)
        avviso(T("Niente finestra del plugin: AudioGridder e' da amministratore. Sul PC chiudilo e riaprilo normalmente", "No plugin window: AudioGridder runs as administrator. On the PC close it and open it normally"));
    chiudiFinestra();                               // una finestra alla volta
    auto f = std::make_shared<FinestraAmiga>(amiga, imp.portaFinestra, nome, imp.bandaFinestra * 1024.0, serverLocale);
    std::weak_ptr<AudioGridder> wa = ag; std::weak_ptr<FinestraAmiga> wf = f;
    f->agMouse = [wa](int t, float x, float y, bool sh, bool ct, bool al, int r) { if (auto a = wa.lock()) a->mouse(t, x, y, sh, ct, al, r); };
    f->agTasti = [wa](const std::vector<int> &k) { if (auto a = wa.lock()) a->tasti(k); };
    f->audioSoffre = [this] { return audioSoffre(); };
    f->tettoOra = [this] { return tettoFinestra(); };
    f->chiusaDaAmiga = [this, p = f.get()] { poi([this, p] { chiudiFinestra(p); }); };
    ag->suImmagine([wf](ImmagineAG &&m) { if (auto x = wf.lock()) x->daAudioGridder(std::move(m)); });
    { Chiave g(lk); fin = f; finSlot = &s; }
    avviaFilo([this, f, ag, nome, n] {
        try {
            f->collega();
            if (!f->attiva) return;
            ag->mostra();                           // la finestra vera sul PC del server
            scriviLog(dove(n) + ": " + T("finestra di ", "window of ") + nome + T(" verso RackFinestra", " to RackFinestra"));
        } catch (const Errore &e) {
            avviso(std::string(T("Finestra del plugin: ", "Plugin window: ")) + e.what());
            chiudiFinestra(f.get());
        }
    });
}
void Servizio::chiudiFinestra(const FinestraAmiga *solo) {
    std::shared_ptr<FinestraAmiga> f; std::shared_ptr<AudioGridder> ag;
    {
        Chiave g(lk);
        if (!fin || (solo && fin.get() != solo)) return;
        f.swap(fin);
        if (finSlot) ag = finSlot->ag;
        finSlot = nullptr;
    }
    f->chiudi();
    if (ag) { ag->suImmagine(nullptr); try { ag->nascondi(); } catch (const Errore &) {} }
}
/// Banda lasciata alla finestra: rete della V4 meno l'audio (~190 KB/s per canale in uso, anche se l'Amiga in questo
/// momento tace: e' proprio quando la rete e' piena che i FILL non arrivano). Minimo 40 KB/s.
double Servizio::tettoFinestra() {
    if (imp.reteV4 <= 0) return 0;
    int vivi = 0;
    for (auto &x : motore.fotografia()) if (!x.parcheggiato) vivi++;
    int kb = std::max(40, imp.reteV4 - 190 * vivi);
    if (ultimoTetto.exchange(kb) != kb)
        scriviLog(fmt(T("finestra: tetto %d KB/s (rete V4 %d meno %d canali audio)", "window: limit %d KB/s (V4 network %d minus %d audio channels)"), imp.bandaFinestra > 0 ? std::min(kb, imp.bandaFinestra) : kb, imp.reteV4, vivi));
    return std::max(20.0, kb * fattoreFin.load()) * 1024.0;
}
bool Servizio::audioSoffre() {
    int limite = std::max(2, obiettivo / 2);
    for (auto &x : motore.fotografia()) if (x.vivo && x.coda < limite) return true;
    return false;
}

void Servizio::cmdImposta(int n, int midi, int arne, int volume, int muto) {
    Slot &s = slot[(size_t)n];
    { Chiave g(lk); s.midi = midi; if (arne >= 4 && arne <= 15) s.arne = arne; s.volume = volume; s.muto = muto; }
    rifaiCanali();
    mandaSlot(s);
}

// ---------------------------------------------------------------- stato dei plugin (salva / apri progetto)
void Servizio::cmdLeggiStato(int n) {
    avviaFilo([this, n] {
        Slot &s = slot[(size_t)n];
        Blocca uno(lkStatoPlugin);
        std::shared_ptr<AudioGridder> ag; std::string nome;
        { Chiave g(lk); if (s.stato == 2) ag = s.ag; nome = s.nome; }
        try {
            if (!ag) throw Errore(T("slot non pronto", "slot not ready"));
            Byti d = ag->leggiStato();
            if (d.empty()) throw Errore(T("stato vuoto", "empty state"));
            constexpr size_t PEZZO = 32000;         // l'Amiga riceve messaggi fino a 70000 byte
            for (size_t i = 0; i < d.size();) {
                size_t f = std::min(d.size(), i + PEZZO);
                Byte b(f - i + 2); b.u8(n); b.u8(f >= d.size()); b.byte(&d[i], f - i);
                invia("SPEZ", b.b);
                i = f;
            }
            scriviLog(fmt(T("slot %d: stato di %s mandato all'Amiga (%d byte)", "slot %d: state of %s sent to the Amiga (%d bytes)"), n, nome.c_str(), (int)d.size()));
        } catch (const Errore &e) {
            scriviLog(fmt(T("slot %d: stato non letto (%s)", "slot %d: state not read (%s)"), n, e.what()));
            invia("SPEZ", Byti{(uint8_t)n, 2});
        }
    });
}
void Servizio::cmdScriviStato(int n, bool ultimo, const uint8_t *p, size_t q) {
    Slot &s = slot[(size_t)n];
    {
        Chiave g(lk);
        if (s.arriva.size() + q > (256u << 20)) { s.arriva.clear(); return; }
        s.arriva.insert(s.arriva.end(), p, p + q);
        if (!ultimo) return;
        s.daDare.swap(s.arriva); s.arriva.clear(); s.haStato = true;
    }
    avviaFilo([this, &s] { applicaStato(s); });
}
void Servizio::applicaStato(Slot &s) {
    std::shared_ptr<AudioGridder> ag; Byti d; std::string nome;
    {
        Chiave g(lk);
        if (s.stato != 2 || !s.ag || !s.haStato) return;
        ag = s.ag; d.swap(s.daDare); s.haStato = false; nome = s.nome;
    }
    try { ag->scriviStato(d); scriviLog(fmt(T("%s: stato salvato rimesso in %s (%d byte)", "%s: saved state put back into %s (%d bytes)"), dove(s.n).c_str(), nome.c_str(), (int)d.size())); }
    catch (const Errore &e) { scriviLog(dove(s.n) + T(": stato non rimesso: ", ": state not put back: ") + e.what()); }
}
/// USCI: se cambia la frequenza i plugin pronti si ricaricano col loro stato (AudioGridder lavora alla frequenza data al
/// caricamento).
void Servizio::cmdUscita(int modo, uint32_t freq) {
    int f = freq == 0 ? 48000 : (int)std::max(8000u, std::min(96000u, freq));
    double vecchia = frequenza();
    { Chiave g(lk); uscitaAHI = modo != 0; freqAHI = f; }
    scriviLog(modo ? fmt(T("uscita: AHI a %d Hz", "output: AHI at %d Hz"), f) : T("uscita: canali Arne", "output: Arne channels"));
    rifaiCanali();
    if (frequenza() == vecchia) return;
    avviaFilo([this] {
        for (auto &s : slot) {
            std::shared_ptr<AudioGridder> ag; std::string pid, nome; int midi, arne, vol, muto;
            { Chiave g(lk); if (s.stato == 2) ag = s.ag; pid = s.pid; nome = s.nome; midi = s.midi; arne = s.arne; vol = s.volume; muto = s.muto; }
            if (!ag) continue;
            Byti st; bool ok = false;
            try { st = ag->leggiStato(); ok = !st.empty(); } catch (const Errore &) {}
            scriviLog(fmt(T("%s: ricarico %s a %d Hz", "%s: reloading %s at %d Hz"), dove(s.n).c_str(), nome.c_str(), (int)frequenza()));
            cmdCarica(s.n, midi, arne, vol, pid, ok ? &st : nullptr);
            if (muto) { Chiave g(lk); s.muto = muto; }
        }
    });
}
void Servizio::cmdMixer(int i, int ingresso, int uscita, int volume, int muto, int zitto, int fx) {
    auto arne = [](int x) { return x >= 4 && x <= 15; };
    Riga prima, r;
    {
        Chiave g(lk);
        Riga &x = righe[(size_t)i];
        prima = x;
        x.ingresso = ingresso == 255 || arne(ingresso) ? ingresso : 0;
        if (arne(uscita)) x.uscita = uscita;
        x.volume = std::min(200, volume); x.muto = muto != 0; x.zitto = zitto != 0; x.fx = fx != 0;
        r = x;
    }
    if (r.ingresso || prima.ingresso)
        scriviLog(fmt(T("MIXER riga %d: ingresso %s -> uscita %d, volume %d%%%s%s%s", "MIXER row %d: input %s -> output %d, volume %d%%%s%s%s"), i + 1,
                      r.ingresso == 0 ? T("spento", "off") : r.ingresso == 255 ? T("TUTTI", "ALL") : std::to_string(r.ingresso).c_str(), r.uscita, r.volume,
                      r.muto ? " MUTE" : "", r.fx ? "" : ", FX OFF (bypass)", r.zitto ? T(", originale zitto", ", original muted") : ""));
    rifaiCanali();
}

// ---------------------------------------------------------------- note
void Servizio::smista(const std::vector<Midi> &msgs, const char *via) {
    if (msgs.empty()) return;
    double t = adesso();
    std::vector<std::pair<Slot *, int>> pronti;
    { Chiave g(lk); for (int n = 0; n < SLOT_MAX; n++) if (slot[(size_t)n].stato == 2) pronti.push_back({&slot[(size_t)n], slot[(size_t)n].midi}); }
    uint32_t bit = 0; std::string testo;
    for (auto &m : msgs) {
        if (m.b[0] >= 0xF8) { tempo.tempoReale(m.b[0], t); continue; }      // clock e Start/Stop vanno al tempo, non ai plugin
        if (m.b[0] == 0xF2) { tempo.tempoReale(0xF2, t, m.b[1], m.b[2]); continue; }
        int canale = (m.b[0] & 15) + 1;
        if (m.n == 3 && (m.b[0] & 0xF0) == 0x90 && m.b[2]) {
            testo += fmt("%.4f\t%d\t%d\t%d\t%s\n", t, canale, m.b[1], m.b[2], via);
            noteRicevute++; tUltimaNota = t;
        }
        for (auto &s : pronti) if (s.second == 0 || s.second == canale) { s.first->aggiungiNota(t, m); bit |= 1u << s.first->n; }
    }
    if (!testo.empty()) { Blocca g(lkDiario); diarioTesto += testo; }
    if (bit) { Blocca g(lkLed); led |= bit; }
}
void Servizio::filoNote() {
    alzaPrioritaAudio();                            // l'ora d'arrivo delle note e' quella a cui suonano
    for (;;) {
        try {
            UDP u(imp.portaRegia);
            uint8_t b[2048];
            for (;;) {
                if (!u.aspetta(1)) continue;
                in_addr da;
                int n = u.ricevi(b, sizeof b, &da);
                if (n <= 4 || memcmp(b, "MIDI", 4)) continue;
                std::string a; { Chiave g(lk); a = ip; }
                if (a.empty() || testoIP(da) == a) smista(dividiMIDI(b + 4, (size_t)n - 4), "udp");
            }
        } catch (const Errore &e) { scriviLog(std::string(T("note UDP: ", "UDP notes: ")) + e.what()); dormi(5); }
    }
}

// ---------------------------------------------------------------- regia
void Servizio::comando(const std::string &t, const Byti &d) {
    size_t n = d.size();
    int s = n ? d[0] : 255;
    if (t == "ELEN") cmdElenco(false);
    else if (t == "ELEF") cmdElenco(true);
    else if (t == "CARI" && n >= 4 && s < TOT) cmdCarica(s, d[1], d[2], d[3], primoTesto(&d[0] + 4, n - 4));
    else if (t == "TOGL" && s < TOT) cmdTogli(s);
    else if (t == "IMPO" && n >= 5 && s < SLOT_MAX) cmdImposta(s, d[1], d[2], d[3], d[4]);
    else if (t == "GUI " && s < TOT) cmdGui(s);
    else if (t == "LEGG" && s < TOT) cmdLeggiStato(s);
    else if (t == "SCRI" && n >= 2 && s < TOT) cmdScriviStato(s, d[1] != 0, &d[0] + 2, n - 2);
    else if (t == "MIDI") smista(dividiMIDI(d.data(), n), "tcp");
    else if (t == "USCI" && n >= 5) cmdUscita(d[0], u32be(&d[1]));
    else if (t == "RISE" && n >= 1) {
        riservaAuto = (d[0] & 0x80) != 0;
        riservaBase = std::max(4, std::min(20, d[0] & 0x7F));
        obiettivo = riservaBase.load();
        scriviLog(fmt(T("riserva audio: %d blocchi (~%d ms)%s", "audio reserve: %d blocks (~%d ms)%s"), obiettivo.load(), msBlocchi(obiettivo),
                      riservaAuto ? T(", AUTOMATICA (cresce solo se arrivano buchi)", ", AUTOMATIC (grows only when gaps happen)") : ""));
    } else if (t == "MIXR" && n >= 6 && s < RIGHE) cmdMixer(s, n >= 8 ? d[6] : d[1], d[2], d[3], d[4], d[5], n >= 8 ? d[7] : 1);
    else if (t == "REGI" && n >= 3) { if (d[0]) reg.avvia(d[1], d[2], primoTesto(d.data() + 3, n - 3, d[2] != 0), frequenza()); else reg.ferma(); }
    else if (t == "TEMP" && n >= 3) tempo.dalRack(d[0] << 8 | d[1], d[2] != 0, n >= 4 && d[3]);
    else if (t == "CMAC") avviaFilo([this] { std::string r = accorcia(scegliCartella(), 250); invia("CMAC", Byti(r.begin(), r.end())); });
    else if (t == "SERI") { if (s != 0 && n) avviso(T("Bridge Windows: il MIDI dal cavo seriale non c'e'; usa 'Attiva MED senza cavo'", "Windows Bridge: no MIDI from the serial cable; use MED without cable")); }
    else if (t == "STAT") for (auto &x : slot) mandaSlot(x);
    else if (t == "CPUA") cpuAmiga(std::string(d.begin(), d.end()));
}
/// W8 / VSTRack 0.27 (24/12/2026): la CPU vera dell'Amiga ogni 2 s, "cpu|fermo_ms|chi|fila_ms|chi|nome:perc,...".
/// I FERMI (multitasking fermo oltre 25 ms) subito nel registro, col probabile colpevole; il riepilogo ogni 30 s.
void Servizio::cpuAmiga(const std::string &t) {
    std::vector<std::string> c;
    size_t a = 0;
    for (;;) { size_t b = t.find('|', a); c.push_back(t.substr(a, b == std::string::npos ? std::string::npos : b - a)); if (b == std::string::npos) break; a = b + 1; }
    if (c.size() < 6) return;
    int perc = atoi(c[0].c_str()), fermo = atoi(c[1].c_str()), fila = atoi(c[3].c_str());
    std::string top;
    for (size_t p = 0; p < c[5].size();) {
        size_t q = c[5].find(',', p); std::string x = c[5].substr(p, q == std::string::npos ? std::string::npos : q - p);
        size_t k = x.rfind(':'); if (k != std::string::npos) x = x.substr(0, k) + " " + x.substr(k + 1) + "%";
        top += (top.empty() ? "" : ", ") + x;
        if (q == std::string::npos) break; p = q + 1;
    }
    if (fermo >= 25) scriviLog(fmt(T("AMIGA FERMA %d ms (multitasking bloccato; probabile: %s) | CPU %d%%, %s",
                                     "AMIGA STALLED %d ms (multitasking blocked; likely: %s) | CPU %d%%, %s"), fermo, c[2].c_str(), perc, top.c_str()));
    if (perc >= 85 || fermo >= 40) cpuCarica = true;  // W8: immagini rallentate al prossimo giro da 5 s (come "Amiga in ritardo")
    double ora = adesso();
    if (ora - tCpuLog >= 30) {
        tCpuLog = ora;
        std::string f = fila >= 100 ? fmt(T(" | in testa di fila per %d ms: %s", " | at the head for %d ms in a row: %s"), fila, c[4].c_str()) : "";
        scriviLog(fmt("AMIGA: CPU %d%% | %s%s", perc, top.c_str(), f.c_str()));
    }
}
void Servizio::filoRegia() {
    std::unique_ptr<Ascoltatore> ls;
    for (bool detto = false; !ls;) {
        try { ls = std::make_unique<Ascoltatore>(imp.portaRegia); }
        catch (const Errore &e) {
            if (!detto) scriviLog(fmt(T("PORTA %d OCCUPATA: c'e' gia' un Bridge acceso? Riprovo ogni 5 s (%s)", "PORT %d IN USE: is another Bridge running? Retrying every 5 s (%s)"), imp.portaRegia, e.what()));
            detto = true; dormi(5);
        }
    }
    scriviLog(fmt(T("Bridge Windows %s pronto: aspetto VSTRack dall'Amiga sulla porta %d", "Windows Bridge %s ready: waiting for VSTRack from the Amiga on port %d"), VERSIONE_BRIDGE, imp.portaRegia));
    std::shared_ptr<TCP> prossimo; std::string daProssimo;
    for (;;) {
        std::string da = daProssimo;
        auto nuovo = prossimo ? std::move(prossimo) : ls->accetta(da, 1);
        prossimo = nullptr;
        if (!nuovo) continue;
        {
            Chiave g(lk);
            std::string a = imp.amiga.empty() ? da : imp.amiga;
            if (!ip.empty() && ip != a) scriviLog(fmt(T("Amiga nuova (%s): i canali ripartono verso di lei", "New Amiga (%s): channels now go there"), da.c_str()));
            ip = a; collegatoDa = da;
        }
        { Blocca g(lkCanali); cana = -1; }
        { Blocca g(lkLed); tempoDetto.clear(); }                            // il tempo si ridice al rack nuovo
        { Blocca g(lkInvio); c = nuovo; }
        scriviLog(T("VSTRack collegato da ", "VSTRack connected from ") + da);
        rifaiCanali();
        // se il rack sparisce senza salutare (Amiga riavviata) la lettura non finirebbe mai: se la STESSA Amiga bussa di
        // nuovo, quel collegamento prende il posto del vecchio; gli altri si mandano via
        std::atomic<bool> finita{false};
        std::string motivo;
        std::thread lettore([&] {
            try {
                for (;;) {
                    Byti h = nuovo->leggi(8, PER_SEMPRE);
                    uint32_t n = u32be(h.data() + 4);
                    if (n > 65536) throw Errore(fmt(T("messaggio troppo lungo (%u)", "message too long (%u)"), n));
                    comando(std::string((const char *)h.data(), 4), nuovo->leggi(n, 30));
                }
            } catch (const std::exception &e) { motivo = e.what(); }
            finita = true;
        });
        while (!finita && !prossimo) {
            auto x = ls->accetta(daProssimo, 0.25);
            if (x && daProssimo == da) prossimo = x;
            else if (x) scriviLog(T("collegamento rifiutato, c'e' gia' un rack: ", "connection refused, a rack is already connected: ") + daProssimo);
        }
        nuovo->chiudi();
        lettore.join();
        scriviLog(T("Regia chiusa (", "Control connection closed (") + motivo + T("). I plugin restano caricati e suonano; aspetto che VSTRack torni.", "). Plugins stay loaded and keep playing; waiting for VSTRack."));
        { Blocca g(lkInvio); if (c == nuovo) c = nullptr; }
        { Chiave g(lk); collegatoDa.clear(); }
    }
}

// ---------------------------------------------------------------- fili di servizio
void Servizio::filoLed() {
    for (;;) {
        dormi(0.08);                                // LED MIDI: al massimo ~12 volte al secondo
        uint32_t m; { Blocca g(lkLed); m = led; led = 0; }
        if (m) invia("LEDM", Byti{(uint8_t)(m >> 8), (uint8_t)m});
        auto t = tempo.perRack(adesso());           // BPM e sorgente per il pannello ("TEMR"), solo se cambia
        if (!collegato()) continue;
        Byti v(t.begin(), t.end()); bool nuovo;
        { Blocca g(lkLed); nuovo = v != tempoDetto; tempoDetto = v; }
        if (nuovo) invia("TEMR", v);
    }
}
void Servizio::filoServer() {
    double tProva = -100;
    for (;;) {
        std::string v; bool acceso = agsAcceso, alto = false;
        if (serverLocale) {
            acceso = serverLocaleAcceso(v, alto);
            if (alto && !agsAlto)
                scriviLog(T("ATTENZIONE: AudioGridderServer gira da amministratore: Windows non da' al Bridge ne' l'IMMAGINE della finestra del plugin ne' clic e tasti. Il suono va lo stesso. Chiudere AudioGridderServer e riaprirlo senza \"Esegui come amministratore\".",
                            "WARNING: AudioGridderServer runs as administrator: Windows gives the Bridge neither the PICTURE of the plugin window nor clicks and keys. Sound works anyway. Close AudioGridderServer and open it again without \"Run as administrator\"."));
            agsAlto = alto;
        }
        else if (adesso() - tProva > 10) {          // su un altro PC: si vede solo collegandosi (il server chiude e basta)
            tProva = adesso();
            try { TCP::connetti(imp.server, PORTA_AG, 3)->chiudi(); acceso = true; } catch (const Errore &) { acceso = false; }
        }
        { Chiave g(lk); agsVersione = v; }
        agsAcceso = acceso;
        Byte b; b.u8(acceso); b.byte(testi({VERSIONE_BRIDGE, acceso ? accorcia(v, 15) : ""}));
        if (collegato()) invia("SERV", b.b);
        dormi(2);
    }
}
static std::string fermiA1(const Diagnosi &d) {
    return d.haA1 ? fmt(T(" | RackA1 fermo al massimo: sveglia %.1f, ricezione %.1f, invio %.1f ms", " | RackA1 longest stalls: wakeup %.1f, receive %.1f, send %.1f ms"), d.a1[0] / 1000.0, d.a1[1] / 1000.0, d.a1[2] / 1000.0) : "";
}
void Servizio::filoDiario() {
    struct Prima { bool ok = false, okP = false, okR = false; int buchi = 0; int64_t persi = 0; uint32_t pieni = 0, recup = 0; double pausa = 0; };
    std::map<int, Prima> prima;
    double fermoPrima = 0;
    for (;;) {
        dormi(5);
        std::map<int, Diagnosi> dg; double giroMax;
        motore.leggiDiagnosi(dg, giroMax);
        riservaTornaBase();
        rifaiCanali();                              // i canali parcheggiati scaduti si spengono
        int pronti = 0;
        for (auto &s : slot) {                      // latenza dei plugin: ogni cambio va nel log e all'Amiga
            std::string riga;
            {
                Chiave g(lk);
                if (s.stato != 2 || !s.ag) continue;
                pronti++;
                int l = s.ag->latenzaOra();
                if (l == s.latenza) continue;
                s.latenza = l;
                riga = fmt(T("latenza: %s %s ora %d campioni = %d ms", "latency: %s %s now %d samples = %d ms"), dove(s.n).c_str(), s.nome.c_str(), l, (int)(l * 1000.0 / frequenza()));
            }
            scriviLog(riga);
            mandaSlot(s);
        }
        std::string t; { Blocca g(lkDiario); t.swap(diarioTesto); }
        if (diario && !t.empty()) { fputs(t.c_str(), diario); fflush(diario); }
        if (pronti == 0) continue;
        auto canali = motore.fotografia();
        double medio, mx;
        motore.leggiRender(medio, mx);
        std::string r; int vivi = 0;
        for (auto &x : canali) {
            vivi += x.vivo;
            r += " | " + (x.numero ? fmt("Arne %d", x.numero) : std::string("AHI")) + fmt(T(": coda %d buchi %d volume %d%%", ": queue %d gaps %d volume %d%%"), x.coda, x.buchi, 100 * x.picco / 32767);
            if (x.limitati) r += fmt(T(" limitati %d", " limited %d"), x.limitati);
        }
        bool ahi; int fa; std::shared_ptr<FinestraAmiga> f;
        { Chiave g(lk); ahi = uscitaAHI; fa = freqAHI; f = fin; }
        if (f && f->attiva) r += fmt(T(" | finestra: %d immagini, %d KB, saltate %d", " | window: %d pictures, %d KB, skipped %d"), f->mandate.load(), (int)(f->byte / 1024), f->saltate.load());
        scriviLog(fmt(T("%d slot, rete audio ~%d KB/s, blocco medio %.2f ms max %.1f ms", "%d slots, audio network ~%d KB/s, block average %.2f ms max %.1f ms"), pronti, vivi * (ahi ? fa * 4 / 1024 : 188), medio, mx) + r);
        // DI CHI E' IL BUCO: solo quando i buchi crescono, il verdetto e i numeri che lo dicono
        double riservaMs = obiettivo * (double)BLOCCO / FREQ * 1000, fermo = std::max(mx, giroMax), fermo2 = std::max(fermo, fermoPrima);
        fermoPrima = fermo;
        bool amigaTarda = false, agitato = false;
        for (auto &x : canali) {
            Diagnosi d = dg.count(x.numero) ? dg[x.numero] : Diagnosi();
            // 1.0yW3: l'Amiga chiede suono in ritardo (e non e' il PC fermo): la finestra gli toglie rete e lavoro
            if (!x.parcheggiato && d.pausaMax >= riservaMs * 0.6 && fermo2 < d.pausaMax * 0.7) amigaTarda = true;
            // 1.0yW4: per risalire serve calma vera: niente ritardi, niente buchi nuovi, PC mai fermo
            if (!x.parcheggiato && (d.pausaMax >= riservaMs * 0.4 || x.buchi > prima[x.numero].buchi || fermo2 >= riservaMs * 0.6)) agitato = true;
            Prima &p = prima[x.numero];
            std::string chi = x.numero ? fmt("Arne %d", x.numero) : "AHI";
            double pausa2 = std::max(d.pausaMax, p.pausa);
            int64_t persiTot = (int64_t)d.persi - (d.haRecuperati ? d.recuperati : 0);
            int nuovi = p.ok ? x.buchi - p.buchi : 0;
            int persi = p.okP && d.haPersi ? (int)(persiTot - p.persi) : 0, pieni = p.okP && d.haPersi ? (int)(d.pieni - p.pieni) : 0;
            int recup = p.okR && d.haRecuperati ? (int)(d.recuperati - p.recup) : 0;
            p = {true, d.haPersi, d.haRecuperati, x.buchi, persiTot, d.pieni, d.recuperati, d.pausaMax};
            if (nuovi <= 0 && persi <= 0 && pieni <= 0) {
                if (recup > 0) scriviLog(fmt(T("RECUPERATI %s: %d pacchetti persi in rete e rimandati in tempo", "RECOVERED %s: %d packets lost on the network and sent again in time"), chi.c_str(), recup));
                // una pausa corta la riserva la copre senza accorgersene: si dice solo da 60% della riserva in su (8 blocchi: 25 ms)
                else if (d.previsti >= 4 && d.pausaMax >= riservaMs * 0.6) scriviLog(fmt(T("RICHIESTE IN RITARDO %s: pausa max %d ms, mandati %d blocchi senza aspettare (nessun buco)", "LATE REQUESTS %s: longest pause %d ms, %d blocks sent without waiting (no gap)"), chi.c_str(), (int)d.pausaMax, d.previsti) + fermiA1(d));
                continue;
            }
            std::string perche;
            if (persi > 0) perche = fmt(T("pacchetti di suono PERSI nella rete verso l'Amiga (%d)", "sound packets LOST on the network to the Amiga (%d)"), persi);
            else if (fermo2 >= riservaMs * 0.6 && fermo2 >= pausa2 * 0.7) perche = fmt(T("il PC si e' fermato %d ms (AudioGridder lento o PC molto occupato)", "the PC stalled for %d ms (slow AudioGridder or busy PC)"), (int)fermo2);
            else if (pausa2 >= riservaMs * 0.6) perche = fmt(T("l'AMIGA non ha chiesto suono per %d ms (Amiga occupata, o rete verso il PC ferma)", "the AMIGA did not ask for sound for %d ms (busy Amiga, or network to the PC stalled)"), (int)pausa2);
            else if (fermo2 >= riservaMs * 0.6) perche = fmt(T("il PC si e' fermato %d ms (blocco o Bridge)", "the PC stalled for %d ms (block or Bridge)"), (int)fermo2);
            else if (pieni > 0) perche = fmt(T("coda dell'Amiga PIENA: %d pezzi buttati", "Amiga queue FULL: %d pieces dropped"), pieni);
            else perche = T("nessuna pausa vista dal PC: suono arrivato tardi all'Amiga (rete) o Amiga che non ha suonato in tempo", "no pause seen by the PC: sound reached the Amiga late (network) or the Amiga did not play in time");
            scriviLog(fmt("%s %s +%d: ", nuovi > 0 ? T("BUCHI", "GAPS") : T("PERSI", "LOST"), chi.c_str(), nuovi > 0 ? nuovi : persi) + perche
                + fmt(T(" | pausa max %d ms (oltre 25 ms: %d), coda minima %d su %d, blocco max %.1f ms, giro max %.1f ms, persi %d, pieni %d, recuperati %d, rimandati %d, mandati senza richiesta %d",
                        " | longest pause %d ms (over 25 ms: %d), lowest queue %d of %d, block max %.1f ms, loop max %.1f ms, lost %d, full %d, recovered %d, sent again %d, sent without request %d"),
                      (int)d.pausaMax, d.pauseLunghe, d.codaMin == INT_MAX ? -1 : d.codaMin, obiettivo.load(), mx, giroMax, persi, pieni, recup, d.rimandati, d.previsti) + fermiA1(d));
        }
        // finestra aperta: meta' velocita' con l'Amiga in ritardo, MAI sotto meta' (W8: al 15% i preset arrivavano secondi dopo)
        double fa0 = fattoreFin.load(), fa1 = fa0;
        // 1.0yW4: risale (+25%) solo dopo 15 s di calma di fila (3 giri da 5 s), non subito dopo un intoppo
        if (cpuCarica.exchange(false)) amigaTarda = true;     // W8: la CPU vera dell'Amiga (VSTRack 0.27) sopra il 70% o un fermo
        calmi = amigaTarda || agitato ? 0 : calmi + 1;
        if (f && f->attiva) fa1 = amigaTarda ? std::max(0.5, fa0 * 0.5) : calmi >= 3 ? std::min(1.0, fa0 * 1.25) : fa0;
        else { fa1 = 1.0; calmi = 0; }
        if (fa1 != fa0) {
            fattoreFin = fa1;
            int kb = (int)(tettoFinestra() / 1024);
            if (f && f->attiva && fa1 < fa0) scriviLog(fmt(T("finestra: l'Amiga chiede suono in ritardo, immagini rallentate a %d KB/s", "window: the Amiga asks for sound late, pictures slowed to %d KB/s"), kb));
            else if (fa1 == 1.0 && fa0 < 1.0 && f && f->attiva) scriviLog(fmt(T("finestra: immagini di nuovo a velocita' piena (%d KB/s)", "window: pictures back to full speed (%d KB/s)"), kb));
        }
    }
}
void Servizio::avvia() {
    avviaFilo([this] {
        for (;;) {
            std::function<void()> f;
            { std::unique_lock<std::mutex> g(lkPoi); cvPoi.wait(g, [this] { return !codaPoi.empty(); }); f = std::move(codaPoi.front()); codaPoi.pop_front(); }
            f();
        }
    });
    motore.avvia();
    avviaFilo([this] { filoNote(); });
    avviaFilo([this] { filoLed(); });
    avviaFilo([this] { filoServer(); });
    avviaFilo([this] { filoDiario(); });
    avviaFilo([this] { filoRegia(); });
}
void Servizio::chiudi() {
    if (finendo.exchange(true)) return;
    chiudiFinestra();
    reg.ferma();
    for (int n = 0; n < TOT; n++) { int st; { Chiave g(lk); st = slot[(size_t)n].stato; } if (st) cmdTogli(n); }
    for (int k = 0; k < 600 && reg.occupato(); k++) dormi(0.1);             // il file della registrazione va finito (fino a 60 s)
    dormi(0.3);
}
Servizio::Foto Servizio::fotoGUI() {
    Foto f;
    {
        Chiave g(lk);
        f.collegatoDa = collegatoDa; f.agsVersione = agsVersione; f.righe = righe;
        f.ahi = uscitaAHI; f.freq = uscitaAHI ? (double)freqAHI : FREQ;
        for (auto &s : slot) if (s.stato) f.slot.push_back({s.n, s.stato, s.midi, s.arne, s.volume, s.muto, s.latenza, s.nome, s.marca, s.msg});
        if (fin && fin->attiva && finSlot) f.finestra = fmt(T("%s  -  %d immagini, %d KB, saltate %d", "%s  -  %d pictures, %d KB, skipped %d"), finSlot->nome.c_str(), fin->mandate.load(), (int)(fin->byte / 1024), fin->saltate.load())
            + (fattoreFin.load() < 1.0 ? fmt(T("  -  RALLENTATA al %d%% (Amiga in ritardo)", "  -  SLOWED to %d%% (Amiga late)"), (int)(fattoreFin.load() * 100)) : "");
    }
    f.agsAcceso = agsAcceso; f.serverLocale = serverLocale;
    if (agsAcceso && agsAlto)
        f.problema = T("AudioGridderServer gira da AMMINISTRATORE: sull'Amiga la finestra dei plugin non si vede o non risponde ai clic.\r\nChiuderlo e riaprirlo senza \"Esegui come amministratore\".",
                       "AudioGridderServer runs as ADMINISTRATOR: on the Amiga the plugin window is missing or ignores clicks.\r\nClose it and open it again without \"Run as administrator\".");
    f.tempo = tempo.testo();
    f.canali = motore.fotografia(); f.obiettivo = obiettivo; f.automatica = riservaAuto;
    motore.renderGUI(f.renderMedio, f.renderMax);
    f.registra = reg.registra(); f.secondiReg = reg.secondi; f.note = noteRicevute;
    return f;
}
