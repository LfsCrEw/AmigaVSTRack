// unita.cpp - prove delle parti portabili (senza rete): byte, testi, MIDI, msgpack, LZ4, tempo, previsione, ritardo, AIFF/WAV, quadretti.
#include "../Sorgenti/servizio.h"
#include "../Sorgenti/sistema.h"
#include "../Sorgenti/lz4.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
bool serverLocaleAcceso(std::string &, bool &) { return false; }
std::string scegliCartella() { return ""; }
std::shared_ptr<PluginLocale> creaPluginLocale(const std::string &, std::function<void(int &, int &)>) { return nullptr; }
bool decodificaImmagine(const Byti &, Quadro &) { return false; }
static int male = 0, fatte = 0;
#define OK(x) do { fatte++; if (!(x)) { male++; printf("NO  riga %d: %s\n", __LINE__, #x); } } while (0)

static Byti sciogli(const Byti &z, size_t massimo) {                       // decompressore con i controlli di confine
    Byti o; size_t i = 0;
    auto pezzo = [&](size_t n) { while (true) { uint8_t b = z.at(i++); n += b; if (b != 255) return n; } };
    while (i < z.size()) {
        uint8_t s = z.at(i++); size_t l = s >> 4, c = s & 15;
        if (l == 15) l = pezzo(15);
        for (size_t k = 0; k < l; k++) o.push_back(z.at(i++));
        if (i == z.size()) break;
        size_t d = z.at(i) | z.at(i + 1) << 8; i += 2;
        if (c == 15) c = pezzo(15);
        if (d == 0 || d > o.size()) throw std::runtime_error("distanza");
        for (size_t k = 0; k < c + 4; k++) o.push_back(o[o.size() - d]);
        if (o.size() > massimo) throw std::runtime_error("troppo lungo");
    }
    return o;
}
static double f64(const Byti &b, size_t k) { uint64_t v = u64le(&b[k]); double d; memcpy(&d, &v, 8); return d; }
/// applica i RECT a un'immagine, come fa RackFinestra
static void applica(const Byti &m, Byti &img, int w) {
    size_t i = 0;
    while (i < m.size()) {
        uint32_t n = u32be(&m[i + 4]);
        if (!memcmp(&m[i], "RECT", 4)) {
            const uint8_t *p = &m[i + 8];
            int x = u16be(p), y = u16be(p + 2), rw = u16be(p + 4), rh = u16be(p + 6), t = p[8];
            Byti d(p + 12, p + n);
            if (t) d = sciogli(d, (size_t)rw * rh * 3);
            OK(d.size() == (size_t)rw * rh * 3);
            for (int r = 0; r < rh; r++) for (int k = 0; k < rw * 3; k++) {
                uint8_t &q = img[(size_t)((y + r) * w + x) * 3 + k], v = d[(size_t)(r * rw * 3 + k)];
                q = t == 2 ? q ^ v : v;
            }
        } else OK(!memcmp(&m[i], "QFIN", 4) && i + 8 == m.size());
        i += 8 + n;
    }
}
int main() {
    std::mt19937 g(7);
    // byte e messaggi
    Byti m = messaggio("CANA", {0x40, 0x10});
    OK((m == Byti{'C', 'A', 'N', 'A', 0, 0, 0, 2, 0x40, 0x10}));
    Byte b; b.u16be(0x1234); b.u32be(0x89ABCDEF); b.i32le(-2); b.f64le(1.0);
    OK(u16be(&b.b[0]) == 0x1234 && u32be(&b.b[2]) == 0x89ABCDEF && i32le(&b.b[6]) == -2 && f64(b.b, 10) == 1.0);
    OK((testi({"a", "", "b"}) == Byti{'a', 0, 0, 'b'}));
    OK((latin1("perch\xC3\xA9", 79) == Byti{'p', 'e', 'r', 'c', 'h', 0xE9}));
    uint8_t lat[] = {'c', 0xE8}; OK(daLatin1(lat, 2) == "c\xC3\xA8");
    OK(accorcia("ab\xC3\xA9", 3) == "ab");
    uint8_t pt[] = {'i', 'd', 0, 'x'}; OK(primoTesto(pt, 4) == "id" && primoTesto(pt, 2) == "id");
    // MIDI
    uint8_t mm[] = {0x90, 60, 100, 0xF8, 0x91, 61, 0, 0xC0, 5, 0xF2, 1, 2, 0x80, 60};
    auto v = dividiMIDI(mm, sizeof mm);
    OK(v.size() == 5 && v[0].n == 3 && v[1].n == 1 && v[2].b[0] == 0x91 && v[3].n == 2 && v[4].b[2] == 2);
    // msgpack: {"plugins":[{"name":"Mini","isInstrument":true,"n":-3}]}
    Byti mp = {0x81, 0xA7, 'p', 'l', 'u', 'g', 'i', 'n', 's', 0x91, 0x83, 0xA4, 'n', 'a', 'm', 'e', 0xA4, 'M', 'i', 'n', 'i',
               0xAC, 'i', 's', 'I', 'n', 's', 't', 'r', 'u', 'm', 'e', 'n', 't', 0xC3, 0xA1, 'n', 0xFD};
    MP r = leggiMP(mp.data(), mp.size()); bool si = false;
    auto l = r.campo({"plugins"}); OK(l && l->elementi().size() == 1 && l->elementi()[0]->testoDi({"x", "name"}) == "Mini");
    OK(l->elementi()[0]->campo({"isInstrument"})->vero(si) && si && l->elementi()[0]->campo({"n"})->i == -3);
    for (size_t n = 0; n < mp.size(); n++) { Byti corto(mp.begin(), mp.begin() + (long)n); try { leggiMP(corto.data(), n); OK(n == mp.size()); } catch (const std::exception &) {} }
    for (int k = 0; k < 20000; k++) { Byti x(g() % 40); for (auto &c : x) c = (uint8_t)g(); try { leggiMP(x.data(), x.size()); } catch (const std::exception &) {} }
    Byti fondo(100000, 0x91); try { leggiMP(fondo.data(), fondo.size()); } catch (const std::exception &) {}        // liste una dentro l'altra
    // LZ4
    for (int k = 0; k < 3000; k++) {
        size_t n = k < 40 ? (size_t)k : g() % 4000; Byti x(n), z;
        int tipo = (int)(g() % 4);
        for (size_t i = 0; i < n; i++) x[i] = tipo == 0 ? (uint8_t)g() : tipo == 1 ? 7 : tipo == 2 ? (uint8_t)(i / 9) : (uint8_t)(g() % 3);
        if (comprimiLZ4(x.data(), n, z)) { bool u = false; try { u = sciogli(z, n) == x; } catch (const std::exception &) {} OK(u); OK(z.size() < n); }
    }
    { Byti x(300000), z; for (size_t i = 0; i < x.size(); i++) x[i] = (uint8_t)(i % 70000 < 300 ? g() : i / 1000); OK(comprimiLZ4(x.data(), x.size(), z) && sciogli(z, x.size()) == x); }
    // quadretti: immagini a caso che cambiano poco, con e senza XOR
    for (int k = 0; k < 60; k++) {
        int w = 33 + (int)(g() % 90), h = 1 + (int)(g() % 80);
        Byti a((size_t)w * h * 3, 9), visto((size_t)w * h * 3, 0), prima;
        for (int giro = 0; giro < 4; giro++) {
            for (int j = 0; j < giro * 5; j++) a[g() % a.size()] = (uint8_t)g();
            applica(FinestraAmiga::cambi(prima, a, w, h, k & 1), visto, w);
            OK(visto == a); prima = a;
        }
        OK(FinestraAmiga::cambi(prima, a, w, h, true).empty());
    }
    { Quadro q; q.w = 8; q.h = 4; q.px.assign(128, 200); auto p = rimpicciolisci(q, 3, 2); OK(p.w == 3 && p.h == 2 && p.px[0] == 200 && p.px[20] == 200); }
    // tempo: dal rack, poi 24 clock a 125 BPM
    Tempo t; double ora = adesso();
    t.dalRack(1285, false, true);
    Byti p = t.posizione(ora + 0.1, FREQ, POSINFO_JUCE7);
    OK(p.size() == 104 && i32le(&p[0]) == 4 && std::fabs(f64(p, 64) - 128.5) < 1e-9 && (u64le(&p[96]) & 2048));
    OK(t.posizione(ora, FREQ, 96).empty());
    double passo = 60.0 / 125 / 24, inizio = ora + 1;
    t.tempoReale(0xFA, inizio);
    for (int k = 0; k < 24 * 8; k++) t.tempoReale(0xF8, inizio + k * passo + (g() % 100) * 1e-5);
    for (double x = inizio; x < inizio + 3.8; x += BLOCCO / FREQ) p = t.posizione(x, FREQ, POSINFO_JUCE7);
    OK(std::fabs(f64(p, 64) - 125) < 1e-9); double q0 = f64(p, 48);
    OK(std::fabs(q0 - 3.8 * 125 / 60) < 0.05); if (male) printf("bpm %.3f quarti %.3f attesi %.3f\n", f64(p, 64), q0, 3.8 * 125 / 60);
    // previsione: Arne va a passo fisso, il FILL smette
    Previsione pr; double P = BLOCCO / FREQ;
    OK(pr.finiti(5) == 0);
    for (uint32_t k = 1; k < 100; k++) pr.fill(k, 0, 10 + k * P + 0.001);
    OK(pr.finiti(10 + 99 * P + 0.001) <= 0); int fi = pr.finiti(10 + 109 * P + 0.0015); OK(fi == 10);
    // ritardo
    Ritardo rt; std::vector<float> o;
    for (int k = 0; k < 10; k++) { Stereo s{}; if (k == 1) s[10] = 1; rt.passa(s, 700); o.insert(o.end(), s.begin(), s.end()); }
    size_t dov = 0; for (size_t i = 0; i < o.size(); i++) if (o[i] != 0) { OK(dov == 0); dov = i; }
    OK(dov == (256 + 5 + 700) * 2);
    // limitatore
    Canale c(13, sockaddr_in{}); Stereo s;
    for (int k = 0; k < 20; k++) { s.fill(k == 5 ? NAN : 3.f); Motore::limita(c, s); for (float x : s) OK(std::fabs(x) <= 1.f); }
    Canale c2(13, sockaddr_in{}); s.fill(0.5f); Motore::limita(c2, s); OK(s[0] == 0.5f && s[511] == 0.5f);
    // testate
    Byti wa = testaAudio(0, FREQ, 1000), ai = testaAudio(1, FREQ, 1000);
    OK(wa.size() == 44 && i32le(&wa[24]) == 47931 && i32le(&wa[40]) == 6000 && ai.size() == 54 && u32be(&ai[22]) == 1000 && u16be(&ai[28]) == 0x400E);
    printf("%d controlli, %d sbagliati\n", fatte, male);
    return male != 0;
}
