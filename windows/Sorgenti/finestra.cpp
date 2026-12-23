// finestra.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "finestra.h"
#include "audiogridder.h"
#include "lz4.h"
#include <algorithm>
#include <cmath>
#include <cstring>

constexpr int QUADRO = 32;
constexpr double SCORTA = 32768;                    // byte che possono partire di colpo (cambi piccoli subito)

// ---------------------------------------------------------------- collegamento
void FinestraAmiga::collega() {
    std::string ultimo;
    std::shared_ptr<TCP> c;
    for (int k = 0; k < 10 && !c; k++) {
        if (finito) return;
        try { c = TCP::connetti(ip, porta, 3); } catch (const Errore &e) { ultimo = e.what(); dormi(1); }
    }
    if (!c) throw Errore(fmt(T("RackFinestra non risponde su %s:%d", "RackFinestra does not answer on %s:%d"), ip.c_str(), porta) + " (" + ultimo + ")");
    { std::lock_guard<std::mutex> g(lk); s = c; }
    if (banda > 0) s->invioCorto(32768);
    tCredito = adesso();
    s->manda(messaggio("QFIN"));                    // RackFinestra 0.9: aspetta le immagini intere
    if (finito) { s->chiudi(); return; }
    attiva = true;
    auto io = shared_from_this();
    if (locale) {
        plugin = creaPluginLocale(titolo, [w = std::weak_ptr<FinestraAmiga>(io)](int &mw, int &mh) {
            if (auto f = w.lock()) { std::lock_guard<std::mutex> g(f->lk); mw = f->agW; mh = f->agH; }
        });
        avviaFilo([io] { io->filoFoto(); });
    } else scriviLog(T("finestra: server su un altro computer -> immagini, mouse e tasti passano da AudioGridder", "window: server on another computer -> pictures, mouse and keys go through AudioGridder"));
    avviaFilo([io] { io->filoManda(); io->attiva = false; });
    avviaFilo([io] { io->filoAscolta(); io->attiva = false; });
}
void FinestraAmiga::chiudi() {
    finito = true; attiva = false;
    cv.notify_all();
    std::shared_ptr<TCP> c;
    { std::lock_guard<std::mutex> g(lk); c = s; }
    if (!c) return;
    if (lkInvio.try_lock_for(std::chrono::seconds(1))) {
        try { c->manda(messaggio("FINE"), 1); } catch (const Errore &) {}
        lkInvio.unlock();
    }
    c->chiudi();
}

// ---------------------------------------------------------------- immagini
/// Dal filo dello schermo di AudioGridder. Server locale: serve solo la misura. Server lontano: e' l'immagine da mandare.
void FinestraAmiga::daAudioGridder(ImmagineAG &&m) {
    if (finito || m.w <= 0 || m.h <= 0) return;
    double sc = m.scala > 0.1 ? m.scala : 1;
    { std::lock_guard<std::mutex> g(lk); agW = (int)std::lround(m.w / sc); agH = (int)std::lround(m.h / sc); }
    if (locale || !attiva || m.dati.empty()) return;
    Quadro q;
    if (!decodificaImmagine(m.dati, q)) {
        if (!dettoNonLetta) {
            dettoNonLetta = true;
            scriviLog(T("finestra: Windows non sa leggere le immagini WebP di AudioGridder. Serve l'estensione \"Estensioni immagini WebP\" del Microsoft Store (Windows 10/11)",
                        "window: Windows cannot read AudioGridder's WebP pictures. The \"WebP Image Extensions\" from the Microsoft Store are needed (Windows 10/11)"));
        }
        return;
    }
    // il server manda anche bordi aggiunti per l'allineamento: si tiene solo il plugin
    int w = std::min(q.w, m.w), h = std::min(q.h, m.h);
    // PNG "a differenze": i punti trasparenti non sono cambiati
    if (sommaAG.w != w || sommaAG.h != h) { sommaAG.w = w; sommaAG.h = h; sommaAG.px.assign((size_t)w * (size_t)h * 4, 0); }
    for (int y = 0; y < h; y++) {
        const uint8_t *a = q.px.data() + (size_t)y * (size_t)q.w * 4; uint8_t *b = sommaAG.px.data() + (size_t)y * (size_t)w * 4;
        for (int x = 0; x < w; x++, a += 4, b += 4) if (a[3]) memcpy(b, a, 4);
    }
    metti(Quadro(sommaAG));
}
bool FinestraAmiga::metti(Quadro &&q) {
    if (q.w <= 0 || q.h <= 0 || q.w > 8000 || q.h > 8000) return true;
    if (audioSoffre && audioSoffre()) { saltate++; return false; }                // l'audio ha la precedenza
    {
        std::lock_guard<std::mutex> g(lk);
        if (haUltima) saltate++;
        ultima = std::move(q); haUltima = true;
    }
    cv.notify_all();
    return true;
}
void FinestraAmiga::filoFoto() {
    double ferma = adesso(); Byti prima; bool vista = false;
    while (!finito && attiva) {
        double t0 = adesso();
        Quadro q;
        if (plugin->foto(q)) {
            if (!vista) { vista = true; scriviLog(fmt(T("finestra: plugin fotografato, %dx%d punti", "window: plugin captured, %dx%d pixels"), q.w, q.h)); }
            if (q.px != prima) { Byti px = q.px; ferma = t0; if (metti(std::move(q))) prima.swap(px); }
        }
        // al massimo 20 foto al secondo, 8 se il plugin e' fermo da un po'; su un PC lento mai piu' di un terzo del tempo
        double pausa = std::max(adesso() - ferma > 1 ? 0.125 : 0.05, 3 * (adesso() - t0));
        dormi(std::min(0.5, pausa) - (adesso() - t0));
    }
}

/// Media delle aree, prima in orizzontale e poi in verticale: i punti sottili non spariscono.
Quadro rimpicciolisci(const Quadro &q, int w, int h) {
    auto pesi = [](int da, int a) {
        std::vector<std::vector<std::pair<int, float>>> r((size_t)a);
        double k = (double)da / a;
        for (int i = 0; i < a; i++) {
            double x0 = i * k, x1 = std::min((double)da, (i + 1) * k);
            for (int j = (int)x0; j < da && j < x1; j++) {
                double p = (std::min(x1, j + 1.0) - std::max(x0, (double)j)) / (x1 - x0);
                if (p > 1e-6) r[(size_t)i].push_back({j, (float)p});
            }
        }
        return r;
    };
    auto px = pesi(q.w, w), py = pesi(q.h, h);
    std::vector<float> m((size_t)w * (size_t)q.h * 3);
    for (int y = 0; y < q.h; y++)
        for (int x = 0; x < w; x++) {
            float *o = &m[((size_t)y * (size_t)w + (size_t)x) * 3];
            for (auto &p : px[(size_t)x]) { const uint8_t *s = &q.px[((size_t)y * (size_t)q.w + (size_t)p.first) * 4]; for (int c = 0; c < 3; c++) o[c] += s[c] * p.second; }
        }
    Quadro r; r.w = w; r.h = h; r.px.assign((size_t)w * (size_t)h * 4, 255);
    std::vector<float> riga((size_t)w * 3);
    for (int y = 0; y < h; y++) {
        std::fill(riga.begin(), riga.end(), 0.f);
        for (auto &p : py[(size_t)y]) { const float *s = &m[(size_t)p.first * (size_t)w * 3]; for (size_t i = 0; i < riga.size(); i++) riga[i] += s[i] * p.second; }
        uint8_t *o = &r.px[(size_t)y * (size_t)w * 4];
        for (size_t x = 0; x < (size_t)w; x++) for (size_t c = 0; c < 3; c++) o[x * 4 + c] = (uint8_t)std::min(255.f, riga[x * 3 + c] + 0.5f);
    }
    return r;
}
Byti FinestraAmiga::inRGB(const Quadro &q) {
    size_t n = (size_t)q.w * (size_t)q.h;
    Byti o(n * 3);
    const uint8_t *s = q.px.data(); uint8_t *d = o.data();
    for (size_t i = 0; i < n; i++, s += 4, d += 3) { d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; }
    return o;
}

// ---------------------------------------------------------------- invio
Byti FinestraAmiga::cambi(const Byti &vecchia, const Byti &nuova, int iw, int ih, bool xorOk) {
    Byte tutto(65536);
    Byti crudo, z;
    const bool primo = vecchia.size() != nuova.size();
    const size_t riga = (size_t)iw * 3;
    int qx = (iw + QUADRO - 1) / QUADRO;
    std::vector<uint8_t> camb((size_t)qx);
    for (int py = 0; py < ih; py += QUADRO) {
        int ph = std::min(QUADRO, ih - py);
        for (int t = 0; t < qx; t++) {
            size_t o = (size_t)t * QUADRO * 3, l = (size_t)std::min(QUADRO, iw - t * QUADRO) * 3;
            bool c = primo;
            for (int y = py; y < py + ph && !c; y++) c = memcmp(&nuova[(size_t)y * riga + o], &vecchia[(size_t)y * riga + o], l) != 0;
            camb[(size_t)t] = c;
        }
        for (int t = 0; t < qx;) {
            if (!camb[(size_t)t]) { t++; continue; }
            int da = t;
            while (t < qx && camb[(size_t)t]) t++;
            int px = da * QUADRO, pw = std::min(t * QUADRO, iw) - px;
            bool x = xorOk && !primo;
            size_t l = (size_t)pw * 3;
            auto copia = [&](bool conXor) {
                crudo.resize(l * (size_t)ph);
                for (int y = 0; y < ph; y++) {
                    size_t k = (size_t)(py + y) * riga + (size_t)px * 3; uint8_t *d = &crudo[(size_t)y * l];
                    memcpy(d, &nuova[k], l);
                    if (conXor) for (size_t j = 0; j < l; j++) d[j] ^= vecchia[k + j];
                }
            };
            copia(x);
            bool lz = comprimiLZ4(crudo.data(), crudo.size(), z);
            if (!lz && x) copia(false);             // XOR non compresso non serve: allora il nuovo crudo
            const Byti &corpo = lz ? z : crudo;
            tutto.byte("RECT", 4); tutto.u32be((uint32_t)(12 + corpo.size()));
            tutto.u16be(px); tutto.u16be(py); tutto.u16be(pw); tutto.u16be(ph); tutto.u8(lz ? (x ? 2 : 1) : 0); tutto.u8(0); tutto.u16be(0);
            tutto.byte(corpo);
        }
    }
    if (!tutto.b.empty()) tutto.byte(messaggio("QFIN"));
    return std::move(tutto.b);
}
/// "Secchiello": i cambi piccoli (un tasto, una manopola) partono SUBITO, solo le immagini grandi vengono dosate.
void FinestraAmiga::spedisci(const Byti &b, bool dosato) {
    double t = tettoOra ? tettoOra() : 0, ritmo = banda <= 0 ? t : t > 0 ? std::min(banda, t) : banda;
    for (size_t i = 0; i < b.size();) {
        if (finito) throw Errore("");
        size_t n = std::min<size_t>(8192, b.size() - i);
        if (dosato && ritmo > 0) {
            auto ricarica = [&] { double ora = adesso(); credito = std::min(SCORTA, credito + (ora - tCredito) * ritmo); tCredito = ora; };
            ricarica();
            if (credito < (double)n) { dormi(((double)n - credito) / ritmo); ricarica(); }
            credito -= (double)n;
        }
        std::lock_guard<std::timed_mutex> g(lkInvio);
        s->manda(b.data() + i, n);
        i += n;
    }
}
void FinestraAmiga::filoManda() {
    Byti vecchia; int vw = 0, vh = 0;
    try {
        while (!finito && attiva) {
            Quadro q; int sw, sh, mw, mh; bool xorOk;
            {
                std::unique_lock<std::mutex> g(lk);
                cv.wait_for(g, std::chrono::milliseconds(500), [this] { return haUltima || finito; });
                if (!haUltima || finito) continue;
                q = std::move(ultima); haUltima = false; ultimaFatta = q;
                if (rifai) { rifai = false; vecchia.clear(); }
                sw = spazioW; sh = spazioH; mw = agW; mh = agH; xorOk = capa & 1;
            }
            double t0 = adesso();
            int w0 = q.w, h0 = q.h;
            double k = std::min(1.0, std::min(2000.0 / q.w, 2000.0 / q.h));  // RackFinestra non accetta di piu'
            if (sw > 0) k = std::min(k, std::min((double)sw / q.w, (double)sh / q.h));
            if (k < 1) q = rimpicciolisci(q, std::max(1, (int)(q.w * k)), std::max(1, (int)(q.h * k)));
            Byti rgb = inRGB(q);
            {
                std::lock_guard<std::mutex> g(lk);
                // pixel mandati -> punti della foto (plugin locale) o del plugin secondo AudioGridder (server lontano)
                fattX = (double)(locale || mw <= 0 ? w0 : mw) / q.w; fattY = (double)(locale || mh <= 0 ? h0 : mh) / q.h;
                inviataW = q.w; inviataH = q.h;
            }
            if (vecchia.empty() || vw != q.w || vh != q.h) {
                Byte b; b.u16be(q.w); b.u16be(q.h); b.byte(latin1(titolo, 79));
                spedisci(messaggio("WIND", b.b), false);
                vecchia.clear();
            }
            Byti c = cambi(vecchia, rgb, q.w, q.h, xorOk);
            if (!c.empty()) { spedisci(c, true); byte += c.size(); mandate++; }
            vecchia = std::move(rgb); vw = q.w; vh = q.h;
            dormi(0.05 - (adesso() - t0));
        }
    } catch (const Errore &) {}
}

// ---------------------------------------------------------------- dall'Amiga
void FinestraAmiga::filoAscolta() {
    try {
        while (!finito) {
            Byti h = s->leggi(8, PER_SEMPRE);
            uint32_t n = u32be(h.data() + 4);
            if (n > 65536) return;
            Byti d = s->leggi(n, 10);
            auto e = [&](const char *t) { return !memcmp(h.data(), t, 4); };
            if (e("MOUS") && n >= 8) {
                double fx, fy; { std::lock_guard<std::mutex> g(lk); fx = fattX; fy = fattY; }
                double x = u16be(&d[2]) * fx, y = u16be(&d[4]) * fy;
                int rot = (int16_t)u16be(&d[6]);
                if (locale) plugin->mouse(d[0], x, y, d[1], rot);
                else if (agMouse) agMouse(d[0], (float)x, (float)y, d[1] & 1, d[1] & 2, d[1] & 4, rot);
            } else if (e("TAST") && n >= 3) {
                if (locale) plugin->tasto(d[0], d[1], d[2]);
                else { auto c = codiciTastoAG(d[0], d[1], d[2]); if (!c.empty() && agTasti) agTasti(c); }
            } else if (e("SIZE") && n >= 4) {
                int mw = u16be(&d[0]), mh = u16be(&d[2]);
                if (mw < 32 || mh < 32) continue;
                {
                    std::lock_guard<std::mutex> g(lk);
                    // finestra solo adattata alla misura gia' mandata: se no finestra e immagine si inseguirebbero
                    if (!(std::abs(mw - inviataW) <= 3 && std::abs(mh - inviataH) <= 3)) { spazioW = mw; spazioH = mh; }
                    rifai = true;
                    if (!haUltima && ultimaFatta.w > 0) { ultima = ultimaFatta; haUltima = true; }       // plugin fermo: si rifa' l'ultima
                }
                cv.notify_all();
            } else if (e("CAPA") && n >= 1) {
                std::lock_guard<std::mutex> g(lk); capa = d[0]; rifai = true;
            } else if (e("CHIU")) {
                attiva = false;
                if (chiusaDaAmiga) chiusaDaAmiga();
                return;
            }
        }
    } catch (const Errore &) {}
    // collegamento caduto (RackFinestra chiuso di colpo): si chiude anche la finestra del plugin sul PC
    if (!finito && chiusaDaAmiga) { attiva = false; chiusaDaAmiga(); }
}
