// motore.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "motore.h"
#include "servizio.h"
#include <algorithm>
#include <cmath>
#include <cstring>

/// Ogni nota suona a t + anticipo (ritardo FISSO): va nel campione giusto di questo blocco o aspetta il suo.
std::vector<AudioGridder::NotaBlocco> Slot::prendiNote(double inizio, double anticipo, double freq) {
    std::lock_guard<std::mutex> g(lkNote);
    std::vector<AudioGridder::NotaBlocco> out;
    size_t tenute = 0;
    for (auto &x : note) {
        double off = std::round((x.first + anticipo - inizio) * freq);
        if (off >= BLOCCO && off < freq) note[tenute++] = x;                // (piu' di 1 s avanti = subito)
        else out.push_back({(int)std::max(0.0, std::min(BLOCCO - 1.0, off)), x.second});
    }
    note.resize(tenute);
    return out;
}

void Previsione::fill(uint32_t s, uint32_t b, double ora) {
    double e = ora - (double)s * passo;
    if (ok && s >= s0 && b >= b0 && ora - tUltimo < 5) base = std::min(e, base + (double)(b - b0) * passo + (ora - tUltimo) * 0.0005);
    else base = e;                                  // primo FILL, o RackA1 ripartito
    ok = true; s0 = s; b0 = b; tUltimo = ora;
}
int Previsione::finiti(double ora) const {
    if (!ok || s0 == 0) return 0;
    double f = std::floor((ora - base) / passo) - (double)s0;
    return f <= 0 ? 0 : f > 100000 ? 100000 : (int)f;
}

void Ritardo::passa(Stereo &x, int d0) {
    int d = std::max(0, std::min(CAP - BLOCCO - 1, d0));
    for (int i = 0; i < BLOCCO; i++) {
        int wi = (w + i) & (CAP - 1), ri = (w + i - d + CAP) & (CAP - 1);
        b[2 * (size_t)wi] = x[2 * (size_t)i]; b[2 * (size_t)wi + 1] = x[2 * (size_t)i + 1];
        x[2 * (size_t)i] = b[2 * (size_t)ri]; x[2 * (size_t)i + 1] = b[2 * (size_t)ri + 1];
    }
    w = (w + BLOCCO) & (CAP - 1);
}

Canale::Canale(int numero, const sockaddr_in &dest) : numero(numero), dest(dest) {
    for (auto &m : mandati) m.fill(0);
    mandatiSeq.fill(-1);
}
static std::string nomeCanale(int n) { return n == 0 ? "AHI" : fmt("Arne %d", n); }

// ---------------------------------------------------------------- letture dagli altri fili
void Motore::imposta(const std::set<int> &c, const std::string &ip, const std::set<int> &p) {
    std::lock_guard<std::mutex> g(lkVoluti);
    if (voluti != c || ipVoluto != ip || parcVoluti != p) { voluti = c; ipVoluto = ip; parcVoluti = p; cambiati = true; }
}
std::vector<StatoCanale> Motore::fotografia() { std::lock_guard<std::mutex> g(lkStato); return stato; }
void Motore::leggiDiagnosi(std::map<int, Diagnosi> &d, double &gm) {
    std::lock_guard<std::mutex> g(lkStato);
    d = diag; gm = giroMax; giroMax = 0;
    for (auto &x : diag) { auto &y = x.second; y.pausaMax = 0; y.pauseLunghe = 0; y.codaMin = INT_MAX; y.previsti = 0; y.haA1 = false; }
}
void Motore::leggiRender(double &medio, double &mx) { std::lock_guard<std::mutex> g(lkStato); medio = renderMedio; mx = renderMax; renderMax = 0; }
void Motore::renderGUI(double &medio, double &mx) { std::lock_guard<std::mutex> g(lkStato); medio = renderMedio; mx = renderMaxFin; }

// ---------------------------------------------------------------- il filo dell'audio
void Motore::avvia() { avviaFilo([this] { filo(); }); }

void Motore::filo() {
    alzaPrioritaAudio();
    uint8_t buf[256];
    std::vector<Presa> prese; std::vector<uint8_t> pronta; std::vector<Canale *> ordine;
    double ultimaFoto = 0;
    for (;;) {
        sincronizza();
        ordine.clear(); prese.clear();
        bool inCorsa = false;
        for (auto &x : canali) { ordine.push_back(x.second.get()); prese.push_back(x.second->u.presa()); inCorsa |= x.second->contaBuchi && !x.second->parcheggiato; }
        aspettaUna(prese, pronta, ordine.empty() ? 0.1 : tagliato ? 0 : inCorsa ? 0.005 : 0.2);   // suono lasciato a meta': subito
        double ora = adesso();
        tGiro = ora; tagliato = false;
        for (size_t k = 0; k < ordine.size(); k++) {
            if (!pronta[k]) continue;
            for (int giri = 0; giri < 256; giri++) {
                int n = ordine[k]->u.ricevi(buf, sizeof buf);
                if (n < 0) break;
                if (n >= 16 && !memcmp(buf, "FILL", 4)) fill(*ordine[k], buf, n, ora);
                else if (n >= 8 && !memcmp(buf, "RIMA", 4)) rimanda(*ordine[k], u16be(buf + 4), u16be(buf + 6));
            }
        }
        for (auto c : ordine) prevedi(*c, adesso());
        for (auto c : ordine)
            if (ora - c->ultimoFill > 1.0 && !c->parcheggiato) { manda(*c, sv.obiettivo, true); c->ultimoFill = ora; }   // RackA1 zitto: si riparte piano
        if (ora - ultimaFoto > 0.25) {
            ultimaFoto = ora;
            std::vector<StatoCanale> f;
            for (auto c : ordine) {
                f.push_back({c->numero, c->stCoda, c->stBuchi, c->stPicco, c->limitati, ora - c->fillVero < 1 && !c->parcheggiato, c->parcheggiato});
                c->stPicco = 0;
            }
            std::lock_guard<std::mutex> g(lkStato); stato.swap(f);
        }
        if (!ordine.empty()) {                      // quanto e' durato questo giro (lavoro + eventuali fermi del PC)
            double ms = (adesso() - ora) * 1000;
            std::lock_guard<std::mutex> g(lkStato); giroMax = std::max(giroMax, ms);
        }
    }
}

/// FILL: u16 ultimo seq suonato, u16 coda, u32 buchi totali, u32 suonati [0.7: persi, pieni, recuperati] [0.8: 3 fermi in us]
void Motore::fill(Canale &c, const uint8_t *p, int n, double ora) {
    int ultimo = u16be(p + 4), coda = u16be(p + 6);
    uint32_t buchiTot = u32be(p + 8);
    double pausa = c.fillVero > 0 && ora - c.fillVero < 1 ? (ora - c.fillVero) * 1000 : 0;
    {
        std::lock_guard<std::mutex> g(lkStato);
        auto &d = diag[c.numero];
        d.pausaMax = std::max(d.pausaMax, pausa);
        if (pausa > 25) d.pauseLunghe++;
        d.codaMin = std::min(d.codaMin, coda);
        if (n >= 24) { d.haPersi = true; d.persi = u32be(p + 16); d.pieni = u32be(p + 20); }
        if (n >= 28) { d.haRecuperati = true; d.recuperati = u32be(p + 24); }
        if (n >= 40) for (size_t k = 0; k < 3; k++) { uint32_t v = u32be(p + 28 + 4 * k); d.a1[k] = d.haA1 ? std::max(d.a1[k], v) : v; }
        if (n >= 40) d.haA1 = true;
    }
    c.prev.fill(u32be(p + 12), buchiTot, ora);
    c.ultimoSeq = ultimo;
    c.stCoda = coda; c.ultimoFill = ora; c.fillVero = ora;
    if (c.parcheggiato) return;                     // niente suono, niente conti
    int obiettivo = sv.obiettivo;
    if (c.contaBuchi && buchiTot < c.buchiBase) c.contaBuchi = false;       // RackA1 ripartito: si ricomincia a contare
    if (!c.contaBuchi && coda >= obiettivo - 2) { c.contaBuchi = true; c.buchiBase = buchiTot; }
    if (c.contaBuchi) {
        int b = (int)(buchiTot - c.buchiBase);
        if (b > c.stBuchi) sv.buchiVisti();         // riserva automatica: puo' crescere
        c.stBuchi = b;
    }
    int inVolo = (c.seq - ultimo) & 0xFFFF;
    if (inVolo > 1000) inVolo = 0;
    manda(c, obiettivo - coda - inVolo, false);
}
/// Il FILL non arriva da piu' di 12 ms (di norma ogni 5,3): si continua al passo di Arne, al massimo per 0,4 s. Solo
/// canali Arne (AHI prende il suono a pezzi suoi) gia' in corsa.
void Motore::prevedi(Canale &c, double ora) {
    double ritardo = ora - c.fillVero;
    if (c.numero == 0 || c.parcheggiato || !c.contaBuchi || ritardo <= 0.012 || ritardo >= 0.4) return;
    int inVolo = (c.seq - c.ultimoSeq) & 0xFFFF;
    if (inVolo >= 1000) return;
    int serve = sv.obiettivo - std::max(0, c.stCoda + inVolo - c.prev.finiti(ora));
    if (serve <= 0) return;
    int fatti = manda(c, serve, false);
    std::lock_guard<std::mutex> g(lkStato); diag[c.numero].previsti += fatti;
}
/// RackA1 chiede di nuovo i pacchetti persi: si rimandano subito, se sono ancora fra gli ultimi 64.
void Motore::rimanda(Canale &c, int primo, int quanti) {
    int fatti = 0;
    for (int i = 0; i < std::min(quanti, 16); i++) {
        int q = (primo + i) & 0xFFFF;
        size_t k = (size_t)q & 63;
        if (c.mandatiSeq[k] != q) continue;
        c.u.manda(c.mandati[k].data(), Canale::LUNGO, c.dest);
        fatti++;
    }
    std::lock_guard<std::mutex> g(lkStato); diag[c.numero].rimandati += fatti;
}
int Motore::manda(Canale &c, int n, bool zitto) {
    int giro = 0;
    for (; giro < n; giro++) {
        Stereo x; bool suono = false; int picco = 0;
        if (!zitto) {
            // 1.0yW5: questo giro ha gia' fatto abbastanza suono nuovo: il resto lo chiede il prossimo FILL (o la previsione)
            if (c.coda.empty() && giro > 0 && adesso() - tGiro > GIRO_MAX) { tagliato = true; return giro; }
            if (c.coda.empty()) rendi();
            if (!c.coda.empty()) { x = c.coda.front(); c.coda.pop_front(); suono = true; }
        }
        if (suono) {
            if (sv.imp.limitatore) picco = limita(c, x);
            else for (auto &v : x) if (!(std::fabs(v) < 1e6f)) v = 0;       // NaN da un plugin: silenzio
        }
        c.seq = (c.seq + 1) & 0xFFFF;
        size_t k = (size_t)c.seq & 63;
        auto &p = c.mandati[k];                     // si scrive direttamente dove resta per un eventuale "RIMA"
        memcpy(p.data(), "ARNE", 4);
        p[4] = (uint8_t)(c.seq >> 8); p[5] = (uint8_t)c.seq; p[6] = (uint8_t)(BLOCCO >> 8); p[7] = (uint8_t)(BLOCCO & 255);
        if (suono) {
            size_t j = 8;
            for (float v : x) {
                int s = (int)std::lround(std::max(-32768.f, std::min(32767.f, v * 32767)));
                picco = std::max(picco, std::abs(s));
                p[j] = (uint8_t)(s >> 8); p[j + 1] = (uint8_t)s; j += 2;
            }
        } else std::fill(p.begin() + 8, p.end(), (uint8_t)0);
        c.stPicco = std::max(c.stPicco, picco);
        c.mandatiSeq[k] = c.seq;
        c.u.manda(p.data(), p.size(), c.dest);
    }
    return giro;
}
/// Limitatore per canale: sotto -1 dB non tocca niente; sopra, il guadagno scende in 64 campioni e risale piano (~0,5 s);
/// cio' che passa ancora la soglia viene arrotondato, mai tagliato netto.
int Motore::limita(Canale &c, Stereo &x) {
    constexpr float soglia = 0.89f;
    float p = 0;
    for (auto &v : x) { float a = std::fabs(v); if (!(a < 1e6f)) v = 0; else if (a > p) p = a; }    // NaN/infinito: silenzio
    float voluto = p > soglia ? soglia / p : 1, g0 = c.guad;
    float g1 = voluto < g0 ? voluto : g0 + (voluto - g0) * 0.01f;
    if (g1 > 0.999f) g1 = 1;
    if (voluto < 1) c.limitati++;
    c.guad = g1;
    if (g0 == 1 && g1 == 1 && p <= soglia) return (int)(p * 32767);
    constexpr int rampa = 64;
    for (int f = 0; f < BLOCCO; f++) {
        float g = f < rampa ? g0 + (g1 - g0) * (float)f / rampa : g1;
        for (int k = 0; k < 2; k++) {
            float &v = x[(size_t)(2 * f + k)];
            v *= g;
            float a = std::fabs(v);
            if (a > soglia) v = (v < 0 ? -1.f : 1.f) * (soglia + (1 - soglia) * std::tanh((a - soglia) / (1 - soglia)));
        }
    }
    return (int)(std::min(2.f, p) * 32767);
}

/// Prende i canali voluti dalla regia: i nuovi partono con la riserva di SILENZIO (se la chiedessero al motore, gli
/// altri canali si troverebbero con piu' blocchi in coda e suonerebbero in ritardo).
void Motore::sincronizza() {
    std::set<int> v, pv; std::string ip;
    {
        std::lock_guard<std::mutex> g(lkVoluti);
        if (!cambiati) return;
        v = voluti; ip = ipVoluto; pv = parcVoluti; cambiati = false;
    }
    for (auto it = canali.begin(); it != canali.end();) {
        int n = it->first; Canale &c = *it->second;
        if (!v.count(n) || ip.empty()) { scriviLog(fmt(T("canale %s: fermo", "channel %s: stopped"), nomeCanale(n).c_str())); it = canali.erase(it); continue; }
        bool p = pv.count(n) != 0;
        if (c.parcheggiato && !p) { c.contaBuchi = false; c.coda.clear(); scriviLog(fmt(T("canale %s: di nuovo in uso", "channel %s: in use again"), nomeCanale(n).c_str())); }
        if (!c.parcheggiato && p) scriviLog(fmt(T("canale %s: parcheggiato (RackA1 tenuto acceso, niente suono in rete)", "channel %s: parked (RackA1 kept running, no sound on the network)"), nomeCanale(n).c_str()));
        c.parcheggiato = p;
        ++it;
    }
    if (ip.empty()) return;
    for (int n : v) {
        sockaddr_in d;
        if (!indirizzo(ip, sv.imp.baseSuono + n, d)) continue;
        auto it = canali.find(n);
        if (it != canali.end()) { it->second->dest = d; continue; }
        try {
            auto c = std::make_unique<Canale>(n, d);
            c->parcheggiato = pv.count(n) != 0;
            c->ultimoFill = adesso();
            manda(*c, sv.obiettivo, true);
            canali[n] = std::move(c);
            scriviLog(fmt(T("canale %s: suono verso %s:%d", "channel %s: sound to %s:%d"), nomeCanale(n).c_str(), ip.c_str(), sv.imp.baseSuono + n));
        } catch (const Errore &e) { scriviLog(nomeCanale(n) + ": " + e.what()); }
    }
}

// ---------------------------------------------------------------- un blocco per tutti
/// Inizio del blocco e anticipo da dare alle note: segue il MASSIMO recente (cala piano, 2 ms al secondo), cosi' una nota
/// non trova mai il suo blocco gia' preparato. Dopo una pausa lunga si riallinea subito.
void Motore::orologio(double freq, double &inizio, double &ant) {
    inizio = (double)pos / freq;
    double avanti = inizio - adesso();
    if (haAnticipo && avanti <= anticipo && avanti >= anticipo - 0.25) anticipo -= 0.002 * BLOCCO / freq;
    else anticipo = avanti;
    haAnticipo = true;
    pos += BLOCCO;
    ant = anticipo;
}
std::map<int, Stereo> Motore::giro(std::vector<Lavoro> &lavori) {
    std::vector<Lavoro *> mandati;
    float planare[BLOCCO * 2];
    for (auto &l : lavori) {
        try {
            if (l.x) for (size_t i = 0; i < BLOCCO; i++) { planare[i] = (*l.x)[2 * i]; planare[BLOCCO + i] = (*l.x)[2 * i + 1]; }
            l.ag->mandaRichiesta(l.midi, l.x ? planare : nullptr, posBlocco);
            mandati.push_back(&l);
        } catch (const Errore &e) { sv.erroreSlot(*l.s, l.ag, std::string("AudioGridder: ") + e.what()); }
    }
    std::map<int, Stereo> ris;
    for (auto l : mandati) {
        try {
            int ch, ns;
            l->ag->leggiRisposta(l->s->uscita, ch, ns);
            if (ch < 1 || ns != BLOCCO) continue;
            const float *s = l->s->uscita.data(), *d = ch == 1 ? s : s + BLOCCO;
            Stereo &y = ris[l->s->n];
            for (size_t i = 0; i < BLOCCO; i++) { y[2 * i] = s[i]; y[2 * i + 1] = d[i]; }
        } catch (const Errore &e) { sv.erroreSlot(*l->s, l->ag, std::string("AudioGridder: ") + e.what()); }
    }
    return ris;
}
void Motore::ritarda(std::map<int, Ritardo> &tab, int k, Stereo &x, int d) { if (sv.imp.compensa) tab[k].passa(x, d); }

static void somma(Stereo &a, const Stereo &b) { for (size_t i = 0; i < a.size(); i++) a[i] += b[i]; }
/// VOLUME e MUTE non saltano di colpo, scivolano lungo un blocco (~5 ms).
static void sommaRampa(Stereo &a, const Stereo &b, float da, float fino) {
    float passo = (fino - da) / (float)a.size();
    for (size_t i = 0; i < a.size(); i++) a[i] += b[i] * (da + passo * (float)(i & ~(size_t)1));
}
static Stereo &azzerato(std::map<int, Stereo> &m, int k) {
    auto r = m.emplace(k, Stereo{});
    return r.first->second;
}
static float guadagno(std::map<int, float> &tab, int k, float g) { auto r = tab.emplace(k, g); float prima = r.first->second; r.first->second = g; return prima; }

void Motore::rendi() {
    double t0 = adesso();
    FotoMotore f = sv.fotoPerMotore();
    const bool comp = sv.imp.compensa;
    // 1) strumenti: suono secco per canale Arne
    double inizio, ant;
    orologio(f.freq, inizio, ant);
    posBlocco = sv.tempo.posizione(inizio - ant, f.freq, f.strumenti.empty() ? POSINFO_JUCE7 : f.strumenti[0].ag->grandezzaPos());
    std::vector<Lavoro> lavori;
    for (auto &s : f.strumenti) lavori.push_back({s.slot, s.ag, s.slot->prendiNote(inizio, ant, f.freq), nullptr});
    auto r = giro(lavori);
    std::map<int, Stereo> secco;
    int latS = 0;
    for (auto &s : f.strumenti) latS = std::max(latS, s.ag->latenzaOra());
    for (auto &s : f.strumenti) {
        float g = s.muto ? 0.f : (float)s.volume / 100, g0 = guadagno(guadSlot, s.slot->n, g);
        auto it = r.find(s.slot->n);
        if (it == r.end() || (g <= 0 && g0 <= 0)) continue;
        ritarda(ritS, s.slot->n, it->second, latS - s.ag->latenzaOra());    // strumenti allineati fra loro
        sommaRampa(azzerato(secco, s.arne), it->second, g0, g);
    }
    // 2) righe del MIXER: ingresso secco -> effetti in fila (un posto alla volta, tutte le righe insieme)
    std::map<int, Stereo> buf;
    std::set<int> zitti;
    for (int i = 0; i < RIGHE; i++) {
        const Riga &rg = f.righe[(size_t)i];
        if (rg.ingresso == 0) continue;
        Stereo &b = azzerato(buf, i);
        if (rg.ingresso == 255) { for (auto &x : secco) { somma(b, x.second); if (rg.zitto) zitti.insert(x.first); } }
        else {
            auto it = secco.find(rg.ingresso);
            if (it != secco.end()) b = it->second;
            if (rg.zitto) zitti.insert(rg.ingresso);
        }
    }
    for (int p = 0; p < POSTI; p++) {
        lavori.clear();
        for (auto &x : buf) {
            const Riga &rg = f.righe[(size_t)x.first];
            auto gr = guadRiga.find(x.first);
            bool muta = (rg.muto || rg.volume == 0) && gr != guadRiga.end() && gr->second == 0;     // finita la discesa: niente lavoro inutile
            auto e = f.effetti.find(EFF_BASE + x.first * POSTI + p);
            if (rg.fx && !muta && e != f.effetti.end()) lavori.push_back({e->second.first, e->second.second, {}, &x.second});
        }
        if (lavori.empty()) continue;
        auto rr = giro(lavori);
        for (auto &y : rr) buf[(y.first - EFF_BASE) / POSTI] = y.second;
    }
    // ritardo di ogni riga accesa = somma dei suoi effetti (anche con FX OFF: il bypass tiene il ritardo); la piu' lenta comanda
    std::array<int, RIGHE> latR{};
    int latMax = 0;
    for (int i = 0; i < RIGHE && comp; i++) {
        if (f.righe[(size_t)i].ingresso == 0) continue;
        for (int p = 0; p < POSTI; p++) { auto e = f.effetti.find(EFF_BASE + i * POSTI + p); if (e != f.effetti.end()) latR[(size_t)i] += e->second.second->latenzaOra(); }
        latMax = std::max(latMax, latR[(size_t)i]);
    }
    if (latMax != compensazione) {
        scriviLog(latMax > 0 ? fmt(T("compensazione: tutto il VST ritardato di %d ms per stare insieme all'effetto piu' lento", "compensation: all VST sound delayed by %d ms to stay with the slowest effect"), (int)(latMax * 1000.0 / f.freq))
                             : T("compensazione: nessun effetto in ritardo", "compensation: no delayed effect"));
        compensazione = latMax;
    }
    // 3) uscite: il secco che non e' zitto + le righe sul loro canale
    std::map<int, Stereo> out;
    for (auto &x : secco) if (!zitti.count(x.first)) { ritarda(ritD, x.first, x.second, latMax); out.emplace(x.first, x.second); }
    for (int i = 0; i < RIGHE; i++) {
        const Riga &rg = f.righe[(size_t)i];
        float g = rg.muto ? 0.f : (float)rg.volume / 100, g0 = guadagno(guadRiga, i, g);
        auto it = buf.find(i);
        if (it == buf.end() || (g <= 0 && g0 <= 0)) continue;
        ritarda(ritR, i, it->second, latMax - (rg.fx ? latR[(size_t)i] : 0));   // FX OFF: il pulito aspetta tutto
        sommaRampa(azzerato(out, rg.uscita), it->second, g0, g);
    }
    Stereo tot{};
    if (f.ahi) { for (auto &x : out) somma(tot, x.second); out.clear(); out.emplace(0, tot); }
    else for (auto &x : out) if (canali.count(x.first)) somma(tot, x.second);
    for (auto &x : canali) {
        Canale &c = *x.second;
        if (c.parcheggiato) continue;
        auto it = out.find(x.first);
        c.coda.push_back(it == out.end() ? Stereo{} : it->second);
        while (c.coda.size() > CODA_MAX) c.coda.pop_front();
    }
    sv.reg.metti(tot.data(), tot.size());           // registrazione: tutto quello che esce (se accesa)
    double ms = (adesso() - t0) * 1000;
    std::lock_guard<std::mutex> g(lkStato);
    renderMax = std::max(renderMax, ms);
    if (t0 - tRenderMax > 5) { renderMaxFin = 0; tRenderMax = t0; }
    renderMaxFin = std::max(renderMaxFin, ms);
    renderMedio = renderMedio * 0.98 + ms * 0.02;
}
