// msgpack.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
#include "msgpack.h"
#include "rete.h"
#include <cstring>

std::string MP::testo() const { return tipo == TESTO || tipo == BINARIO ? s : tipo == INTERO ? std::to_string(i) : ""; }
bool MP::vero(bool &v) const { if (tipo != VERO && tipo != INTERO) return false; v = i != 0; return true; }
const MP *MP::campo(std::initializer_list<const char *> nomi) const {
    if (tipo != MAPPA) return nullptr;
    for (auto n : nomi) for (size_t k = 0; k + 1 < e.size(); k += 2) if (e[k].testo() == n) return &e[k + 1];
    return nullptr;
}
std::string MP::testoDi(std::initializer_list<const char *> nomi) const { auto c = campo(nomi); return c ? c->testo() : ""; }
std::vector<const MP *> MP::elementi() const {
    std::vector<const MP *> r;
    if (tipo == LISTA) for (auto &x : e) r.push_back(&x);
    if (tipo == MAPPA) for (size_t k = 1; k < e.size(); k += 2) r.push_back(&e[k]);
    return r;
}

namespace {
struct Lettore {
    const uint8_t *b; size_t n, i = 0;
    void ci(size_t k) const { if (k > n - i) throw Errore("msgpack: dati finiti"); }
    uint8_t u8() { ci(1); return b[i++]; }
    uint64_t be(int k) { ci((size_t)k); uint64_t v = 0; while (k--) v = v << 8 | b[i++]; return v; }
    std::string pezzo(size_t k) { ci(k); std::string s((const char *)b + i, k); i += k; return s; }
    static MP num(int64_t v) { MP m; m.tipo = MP::INTERO; m.i = v; return m; }
    static MP dec(double v) { MP m; m.tipo = MP::DECIMALE; m.d = v; return m; }
    MP str(MP::Tipo t, size_t k) { MP m; m.tipo = t; m.s = pezzo(k); return m; }
    MP gruppo(MP::Tipo t, size_t quanti, int livello) {
        ci(quanti);                                 // ogni elemento occupa almeno un byte: un conto assurdo si ferma qui
        MP m; m.tipo = t; m.e.reserve(quanti < 100000 ? quanti : 100000);
        for (size_t k = 0; k < quanti; k++) m.e.push_back(valore(livello + 1));
        return m;
    }
    MP valore(int livello) {
        if (livello > 64) throw Errore("msgpack: troppi livelli");
        uint8_t t = u8();
        if (t < 0x80) return num(t);
        if (t < 0x90) return gruppo(MP::MAPPA, 2u * (t & 15), livello);
        if (t < 0xA0) return gruppo(MP::LISTA, t & 15, livello);
        if (t < 0xC0) return str(MP::TESTO, t & 31);
        if (t >= 0xE0) return num((int8_t)t);
        switch (t) {
        case 0xC0: return MP();
        case 0xC2: case 0xC3: { MP m; m.tipo = MP::VERO; m.i = t & 1; return m; }
        case 0xC4: case 0xC5: case 0xC6: return str(MP::BINARIO, (size_t)be(1 << (t - 0xC4)));
        case 0xC7: case 0xC8: case 0xC9: { size_t k = (size_t)be(1 << (t - 0xC7)); u8(); return str(MP::BINARIO, k); }
        case 0xCA: { uint32_t v = (uint32_t)be(4); float f; memcpy(&f, &v, 4); return dec(f); }
        case 0xCB: { uint64_t v = be(8); double f; memcpy(&f, &v, 8); return dec(f); }
        case 0xCC: case 0xCD: case 0xCE: case 0xCF: return num((int64_t)be(1 << (t - 0xCC)));
        case 0xD0: return num((int8_t)be(1));
        case 0xD1: return num((int16_t)be(2));
        case 0xD2: return num((int32_t)be(4));
        case 0xD3: return num((int64_t)be(8));
        case 0xD4: case 0xD5: case 0xD6: case 0xD7: case 0xD8: u8(); return str(MP::BINARIO, (size_t)1 << (t - 0xD4));
        case 0xD9: case 0xDA: case 0xDB: return str(MP::TESTO, (size_t)be(1 << (t - 0xD9)));
        case 0xDC: return gruppo(MP::LISTA, (size_t)be(2), livello);
        case 0xDD: return gruppo(MP::LISTA, (size_t)be(4), livello);
        case 0xDE: return gruppo(MP::MAPPA, 2 * (size_t)be(2), livello);
        case 0xDF: { uint64_t k = be(4); if (k > n) throw Errore("msgpack: dati finiti"); return gruppo(MP::MAPPA, 2 * (size_t)k, livello); }
        default: throw Errore("msgpack: tipo sconosciuto");
        }
    }
};
}
MP leggiMP(const uint8_t *p, size_t n) { Lettore l{p, n}; return l.valore(0); }
