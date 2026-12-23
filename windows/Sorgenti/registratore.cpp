// registratore.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "registratore.h"
#include "rete.h"
#include <algorithm>
#include <cmath>

void Registratore::avvia(int formato, int dove, const std::string &cartella, double freq) {
    if (lavora.exchange(true)) { stato(2, 0, T("Sto ancora scrivendo la registrazione di prima", "Still writing the previous recording")); return; }
    std::string dest = dove == 1 ? percorsoAmiga(cartella) : cartella.empty() ? cartellaMusica() : cartella;
    if (dove == 1 && (dest.empty() || !esisteCartella(dest))) {
        lavora = false;
        stato(2, 0, T("Cartella Amiga non raggiungibile dal PC: ", "Amiga folder not reachable from the PC: ") + cartella); return;
    }
    if (dove != 1 && !creaCartelle(dest)) { lavora = false; stato(2, 0, T("Cartella del PC non valida: ", "Invalid PC folder: ") + dest); return; }
    std::string nome = "AmigaVSTRack_" + oraTesto("%Y%m%d_%H%M%S") + (formato == 1 ? ".aiff" : ".wav");
    creaCartelle(cartellaMusica());
    std::string lavoro = unisci(dove == 1 ? cartellaMusica() : dest, nome);
    { std::lock_guard<std::mutex> g(lk); coda.clear(); persi = 0; attivo = true; }
    secondi = 0;
    avviaFilo([=] { try { scrivi(lavoro, nome, formato, dove, dest, freq); } catch (...) { std::lock_guard<std::mutex> g(lk); attivo = false; } lavora = false; });
}
void Registratore::ferma() { { std::lock_guard<std::mutex> g(lk); attivo = false; } cv.notify_all(); }
void Registratore::metti(const float *x, size_t n) {
    std::lock_guard<std::mutex> g(lk);
    if (!attivo) return;
    if (coda.size() < 48000u * 2 * 20) coda.insert(coda.end(), x, x + n); else persi++;     // ~20 s di margine
}

void Registratore::scrivi(std::string lavoro, std::string nome, int formato, int dove, std::string dest, double freq) {
    const std::string grezzo = lavoro + ".grezzo";
    stato(1, 0, nome);
    FILE *g = apriFile(grezzo, "wb");
    if (!g) { ferma(); stato(2, 0, T("Non riesco a creare il file in ", "Cannot create the file in ") + genitore(lavoro)); return; }
    uint64_t frame = 0; float picco = 0; int detto = -1; bool pieno = false;
    std::vector<float> pezzo;
    for (bool finito = false; !finito;) {
        {
            std::unique_lock<std::mutex> l(lk);
            cv.wait_for(l, std::chrono::milliseconds(250), [this] { return !attivo; });
            pezzo.swap(coda);
            // 4 GB e' il massimo di WAV e AIFF: ci si ferma prima (~4 ore)
            if (pieno || frame * 6 > 0xF0000000ull) attivo = false;
            finito = !attivo;
        }
        for (float v : pezzo) { float a = std::fabs(v); if (a > picco) picco = a; }          // un NaN non passa mai il confronto
        if (!pezzo.empty() && fwrite(pezzo.data(), 4, pezzo.size(), g) != pezzo.size()) pieno = true;
        else frame += pezzo.size() / 2;
        pezzo.clear();
        int sec = (int)((double)frame / freq);
        if (sec != detto) { detto = sec; secondi = sec; stato(1, sec, nome); }
    }
    if (fclose(g) != 0) pieno = true;
    // ---- il file vero, a 24 bit ----
    float guadagno = picco <= 0.999f ? 1 : 0.999f / picco, k = guadagno * 8388607;
    FILE *r = apriFile(grezzo, "rb"), *f = r ? apriFile(lavoro, "wb") : nullptr;
    bool ok = f != nullptr;
    if (f) {
        Byti t = testaAudio(formato, freq, (uint32_t)frame);
        ok = fwrite(t.data(), 1, t.size(), f) == t.size();
        std::vector<float> x(65536); Byti o;
        size_t n; uint64_t resta = frame * 2;
        while (ok && resta > 0 && (n = fread(x.data(), 4, (size_t)std::min<uint64_t>(resta, x.size()), r)) > 0) {
            o.clear(); resta -= n;
            for (size_t i = 0; i < n; i++) {
                float v = x[i];
                int32_t s = v != v ? 0 : (int32_t)std::lround(std::max(-8388608.f, std::min(8388607.f, v * k)));
                uint32_t u = (uint32_t)s;
                uint8_t b[3] = {(uint8_t)u, (uint8_t)(u >> 8), (uint8_t)(u >> 16)};
                if (formato == 1) std::swap(b[0], b[2]);
                o.insert(o.end(), b, b + 3);
            }
            ok = fwrite(o.data(), 1, o.size(), f) == o.size();
        }
        if (fclose(f) != 0) ok = false;
    }
    if (r) fclose(r);
    if (!ok) { stato(2, 0, T("Registrazione interrotta (disco pieno?), resta il file ", "Recording interrupted (disk full?), kept file ") + grezzo); return; }
    cancellaFile(grezzo);
    int sec = (int)((double)frame / freq);
    std::string nota;
    if (guadagno < 1) nota += fmt(T(", abbassato %.1f dB", ", lowered by %.1f dB"), -20 * std::log10((double)guadagno));
    if (pieno) nota += T(", fermata: disco pieno", ", stopped: disk full");
    int p; { std::lock_guard<std::mutex> l(lk); p = persi; }
    if (p > 0) nota += fmt(T(", %d blocchi persi", ", %d blocks lost"), p);
    scriviLog(fmt(T("registrazione: %s %d s, picco %.3f%s", "recording: %s %d s, peak %.3f%s"), nome.c_str(), sec, (double)picco, nota.c_str()));
    if (dove != 1) { stato(0, sec, lavoro); avvisa(fmt(T("Registrato %s (%d s)%s", "Recorded %s (%d s)%s"), nome.c_str(), sec, nota.c_str())); return; }
    stato(3, sec, nome);                            // copia verso l'Amiga, DOPO lo stop
    if (!copiaFile(lavoro, unisci(dest, nome))) { stato(2, sec, T("Copia sull'Amiga non riuscita: il file resta sul PC in ", "Copy to the Amiga failed: the file stays on the PC in ") + lavoro); return; }
    cancellaFile(lavoro);
    stato(0, sec, nome);
    avvisa(fmt(T("Registrato sull'Amiga %s (%d s)%s", "Recorded on the Amiga %s (%d s)%s"), nome.c_str(), sec, nota.c_str()));
}

Byti testaAudio(int formato, double freq, uint32_t frame) {
    uint32_t dati = frame * 6;
    Byte b;
    if (formato == 1) {                             // AIFF, big endian; la frequenza e' un numero a 80 bit
        b.testo("FORM"); b.u32be(4 + 8 + 18 + 8 + 8 + dati); b.testo("AIFF");
        b.testo("COMM"); b.u32be(18); b.u16be(2); b.u32be(frame); b.u16be(24);
        int e = (int)std::floor(std::log2(freq));
        uint64_t m = (uint64_t)std::ldexp(freq, 63 - e);
        b.u16be(e + 16383); b.u32be((uint32_t)(m >> 32)); b.u32be((uint32_t)m);
        b.testo("SSND"); b.u32be(8 + dati); b.u32be(0); b.u32be(0);
    } else {
        int r = (int)std::lround(freq);
        b.testo("RIFF"); b.i32le((int32_t)(36 + dati)); b.testo("WAVE");
        b.testo("fmt "); b.i32le(16); b.u16le(1); b.u16le(2); b.i32le(r); b.i32le(r * 6); b.u16le(6); b.u16le(24);
        b.testo("data"); b.i32le((int32_t)dati);
    }
    return std::move(b.b);
}
