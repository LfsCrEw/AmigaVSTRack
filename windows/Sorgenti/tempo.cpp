// tempo.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "tempo.h"
#include "rete.h"
#include <algorithm>
#include <cmath>

// La DAW riparte su un sedicesimo: fra FC e FB puo' passare fino a un sedicesimo, con colpi in mezzo.
double Tempo::grazia() const {
    double bpm = bpmClock > 0 ? bpmClock : 120;
    return dopoStop ? 15 / bpm + 0.06 : std::max(0.06, 1.5 * 2.5 / bpm);
}
void Tempo::dalRack(int decimi, bool sr, bool aMano) {
    {
        std::lock_guard<std::mutex> g(lk);
        bpmRack = std::max(20.0, std::min(300.0, decimi / 10.0));
        if (soloRack && !sr) aggancia = true;
        soloRack = sr;
        if (aMano) tenuto = false;
    }
    dillo(adesso());
}
void Tempo::tempoReale(uint8_t x, double t, uint8_t d1, uint8_t d2) {
    std::lock_guard<std::mutex> g(lk);
    coda.push_back({x, d1, d2, t});
}
void Tempo::avanza(double t) {
    while (!coda.empty() && coda.front().t <= t) {
        Evento e = coda.front(); coda.pop_front();
        fermaSeOra(e.t); applica(e);
    }
    fermaSeOra(t);
    if (suonaMED && t - std::max(tColpo, tPartito) >= 1.0) {                // clock sparito senza Stop
        ribasa(t); suonaMED = false; aggancia = false; perso = tStop < 0; tStop = -1; tFermo = t;
    }
    // clock spento o DAW chiusa: il rack torna al suo tempo. Chi da fermo tace sempre (DAW fino alla 0.35) tiene il BPM.
    if (tenuto && batteFermo && t - tColpo >= 2.0) { ribasa(t); tenuto = false; batteFermo = false; perso = false; }
}
void Tempo::fermaSeOra(double t) {
    if (tStop < 0 || t - tStop < grazia()) return;
    if (!soloRack) { q0 = conta / 24.0; t0 = t; }
    suonaMED = false; tStop = -1; tFermo = t;
}
void Tempo::applica(const Evento &e) {
    double t = e.t;
    switch (e.x) {
    case 0xF8: {
        misura(t);
        tColpo = t; tenuto = true;
        if (perso) parti(t);
        if (tStop >= 0) dopoStop = true;
        if (!suonaMED && t - tFermo > 0.5) batteFermo = true;
        if (!suonaMED || tStop >= 0) return;                                // fermo: il clock da' solo il BPM
        double q = conta / 24.0;
        conta++;
        if (soloRack) return;
        double err = q - quarti(t);
        if (aggancia || std::fabs(err) > 1) { q0 = q; t0 = t; aggancia = false; }
        else q0 += err * (std::fabs(err) > 0.08 ? 0.2 : 0.05);              // piano: il ballo della rete non deve passare
        break;
    }
    case 0xF2:
        conta = ((e.d1 & 127) | (e.d2 & 127) << 7) * 6;
        aggancia = true; salto = true;
        if (!suonaMED && !soloRack) { q0 = conta / 24.0; t0 = t; }
        break;
    case 0xFA: conta = 0; parti(t); break;
    case 0xFB: parti(t); break;
    case 0xFC:
        perso = false; salto = true;
        if (suonaMED && tStop < 0) { tStop = t; dopoStop = false; }
        break;
    default: break;
    }
}
void Tempo::parti(double t) { suonaMED = true; perso = false; tPartito = t; tStop = -1; aggancia = true; salto = true; scarta = 24; }

/// retta sugli ultimi n colpi: secondi per colpo, quanto e' curva (estremi contro centro, in secondi) e quanto ballano
/// i colpi attorno alla retta (scarto, secondi): 1.0yW3, l'Amiga occupata li manda con decine di ms di ritardo.
void Tempo::retta(size_t n, double &passo, double &curva, double &scarto) const {
    const double *c = colpi.data() + (colpi.size() - n);
    double m = (double)(n - 1) / 2, sy = 0, sxy = 0, sxx = 0;
    for (size_t i = 0; i < n; i++) { double x = (double)i - m, y = c[i] - c[0]; sy += y; sxy += x * y; sxx += x * x; }
    double p = sxy / sxx, my = sy / (double)n, fuori = 0, dentro = 0, q = 0;
    size_t terzo = n / 3;
    for (size_t i = 0; i < n; i++) {
        double r = c[i] - c[0] - my - p * ((double)i - m);
        (i < terzo || i >= n - terzo ? fuori : dentro) += r;
        q += r * r;
    }
    curva = fuori / (double)(2 * terzo) - dentro / (double)(n - 2 * terzo);
    scarto = std::sqrt(q / (double)(n - 2));
    // un colpo puo' solo arrivare TARDI: la retta giusta passa dai colpi puntuali. Si rifa' con quelli non in ritardo
    // (scarto sotto meta' del ballo); servono almeno un terzo dei colpi, se no resta la prima.
    double s2 = 0, sx = 0, sxy2 = 0, sxx2 = 0; size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        double x = (double)i - m, y = c[i] - c[0];
        if (y - my - p * x > scarto / 2) continue;
        s2 += y; sx += x; sxy2 += x * y; sxx2 += x * x; k++;
    }
    double den = (double)k * sxx2 - sx * sx;
    passo = k >= n / 3 && k >= 8 && den > 0 ? ((double)k * sxy2 - sx * s2) / den : p;
}
void Tempo::misura(double t) {
    // 1.0yW6: dopo Play/Continua il primo quarto (24 colpi) non si misura: alla ripartenza i primi colpi arrivano
    // storti e il BPM lampeggiava per un secondo (82-90 invece di 102). Il tempo resta quello di prima intanto.
    if (scarta > 0) { scarta--; return; }
    if (!colpi.empty()) {
        double u = colpi.back(), passo = bpmClock > 0 ? 2.5 / bpmClock : 0.02;
        if (t - u > 0.5 || (salto && std::fabs(t - u - passo) > passo * 0.4)) colpi.clear();
    }
    salto = false;
    colpi.push_back(t);
    if (colpi.size() > 193) colpi.erase(colpi.begin(), colpi.end() - 193);
    for (size_t n : {193, 145, 97, 73, 49, 33, 25, 13}) {
        if (n > colpi.size()) continue;
        double p, curva, scarto;
        retta(n, p, curva, scarto);
        if (!(p > 0.005 && p < 0.15)) continue;                             // 17..500 BPM
        // tempo cambiato qui dentro: finestra piu' corta. Il ballo dei colpi sposta anche la curva: la soglia cresce con lui
        if (n > 13 && std::fabs(curva) > std::max(0.005, 4 * scarto * std::sqrt(3.0 / (double)n))) continue;
        // errore possibile (relativo) del BPM: quello di sempre, o 3 volte quello che il ballo misurato da' alla pendenza
        double errore = std::max({0.0025, 0.062 / (std::pow((double)n, 1.5) * p), 3 * scarto * std::sqrt(12.0 / ((double)n * n * n)) / p});
        double b = 2.5 / p, intero = std::round(b);
        double nuovo = n < 73 || std::fabs(b - intero) < std::max(0.35, b * errore) ? intero : std::round(b * 10) / 10;
        if (bpmClock == 0) { if (n >= 25) bpmClock = nuovo; return; }
        double diff = std::fabs(nuovo - bpmClock);
        if (diff / bpmClock > errore) {
            if (std::fabs(nuovo - candidato) / nuovo < errore) conferme++; else { candidato = nuovo; conferme = 1; }
            lente = 0;
            if (conferme >= 8) {
                bpmClock = nuovo; conferme = 0;
                if (colpi.size() > n) colpi.erase(colpi.begin(), colpi.end() - (ptrdiff_t)n);
            }
        } else {
            conferme = 0;
            lente = diff > std::max(0.15, bpmClock * errore / 2) && n >= 73 ? lente + 1 : 0;
            if (lente >= 24) { bpmClock = nuovo; lente = 0; }
        }
        return;
    }
}
double Tempo::quarti(double t) const {
    if (esterno(t)) {
        if (!suonaMED) return q0;
        if (aggancia && tStop < 0) return conta / 24.0;                     // partito: si aspetta il primo colpo
    }
    return q0 + (t - t0) * bpmModello / 60;
}
std::array<uint8_t, 3> Tempo::perRack(double ora) {
    std::lock_guard<std::mutex> g(lk);
    double t = ora - 0.6;                                                   // senza strumenti l'audio non chiede: si avanza da qui
    avanza(t);
    bool est = esterno(t);
    int d = (int)std::lround((est ? bpmClock : bpmRack) * 10);
    return {(uint8_t)(d >> 8), (uint8_t)d, (uint8_t)((est ? 1 : 0) | (!est || suonaMED ? 2 : 0) | (clockVivo(t) ? 4 : 0))};
}
/// PositionInfo di JUCE 7 (AudioGridder 1.2.0), 104 byte little endian:
///   0 numeratore i32, 4 denominatore i32, 8 loop inizio f64, 16 loop fine f64, 24 frame rate, 32 secondi f64,
///   40 inizio battuta (quarti) f64, 48 posizione (quarti) f64, 56 origine f64, 64 BPM f64, 72 campioni i64,
///   80 battute i64, 88 ora dell'host ns u64, 96 bandierine i64.
Byti Tempo::posizione(double t, double freq, int grandezza) {
    if (grandezza != POSINFO_JUCE7) return {};
    double bpm, q; bool suona, cambiato;
    {
        std::lock_guard<std::mutex> g(lk);
        avanza(t);
        bool vivo = esterno(t);
        bpm = vivo ? bpmClock : bpmRack;
        if (bpm != bpmModello) { ribasa(t); bpmModello = bpm; }             // cambio di tempo: niente salto
        q = std::max(0.0, quarti(t));
        suona = vivo ? suonaMED : true;
        int chiave = (vivo ? 1000 : 0) + (suona ? 2000 : 0) + (int)(bpm * 10) * 4000;
        cambiato = chiave != chiaveDetta;
        chiaveDetta = chiave;
    }
    double sec = q * 60 / bpm;
    Byte p(POSINFO_JUCE7);
    p.i32le(4); p.i32le(4); p.zeri(24);
    p.f64le(sec); p.f64le(std::floor(q / 4) * 4); p.f64le(q); p.f64le(0); p.f64le(bpm);
    p.u64le((uint64_t)(sec * freq)); p.u64le((uint64_t)(q / 4)); p.u64le(0);
    // bandierine: battuta 1, secondi 8, inizio battuta 16, posizione 32, tempo 128, campioni 256, battute 512, suona 2048
    p.u64le((uint64_t)(1 | 8 | 16 | 32 | 128 | 256 | 512 | (suona ? 2048 : 0)));
    if (cambiato) dillo(t);
    return std::move(p.b);
}
std::string Tempo::testo() { std::lock_guard<std::mutex> g(lk); return ultimoDetto; }
void Tempo::dillo(double t) {
    std::string s;
    {
        std::lock_guard<std::mutex> g(lk);
        bool vivo = esterno(t);
        double b = vivo ? bpmClock : bpmRack;
        std::string n = b == std::round(b) ? fmt("%d", (int)b) : fmt("%.1f", b);
        s = vivo ? fmt(T("tempo ai plugin: %s BPM dal clock MIDI, %s", "tempo to plugins: %s BPM from MIDI clock, %s"), n.c_str(),
                       suonaMED ? T("in play", "playing") : T("fermo", "stopped"))
                 : fmt(T("tempo ai plugin: %s BPM dal rack%s", "tempo to plugins: %s BPM from the rack%s"), n.c_str(),
                       soloRack ? T(" (sempre dal rack)", " (always from the rack)") : "");
        if (s == ultimoDetto) return;
        ultimoDetto = s;
    }
    scriviLog(s);
}
