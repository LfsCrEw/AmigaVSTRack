// lz4.cpp - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
// Formato: sequenze { segno (4 bit letterali, 4 bit copia-4), lunghezze lunghe a 255, letterali, distanza u16 LE }.
// Regole di fine: gli ultimi 5 byte sono sempre letterali e l'ultima copia comincia almeno 12 byte prima della fine.
#include "lz4.h"
#include <cstring>

static uint32_t quattro(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

bool comprimiLZ4(const uint8_t *src, size_t n, Byti &out) {
    constexpr int BIT = 13;
    uint32_t tab[1 << BIT];                         // posizione + 1 dell'ultima volta che si e' visto quel gruppo (0 = mai)
    memset(tab, 0, sizeof tab);
    out.clear();
    if (n == 0 || n > 0x7E000000) return false;
    size_t i = 0, lit = 0;                          // lit = primo letterale non ancora scritto
    auto lunga = [&](size_t r) { while (r >= 255) { out.push_back(255); r -= 255; } out.push_back((uint8_t)r); };
    auto sequenza = [&](size_t fineLit, size_t dist, size_t copia) {
        size_t l = fineLit - lit, c = copia ? copia - 4 : 0;
        out.push_back((uint8_t)((l < 15 ? l : 15) << 4 | (c < 15 ? c : 15)));
        if (l >= 15) lunga(l - 15);
        out.insert(out.end(), src + lit, src + fineLit);
        if (copia) {
            out.push_back((uint8_t)dist); out.push_back((uint8_t)(dist >> 8));
            if (c >= 15) lunga(c - 15);
        }
    };
    if (n >= 13) {
        size_t ultima = n - 12, fineCopia = n - 5;
        unsigned prove = 0;
        while (i <= ultima) {
            uint32_t v = quattro(src + i), k = (v * 2654435761u) >> (32 - BIT);
            size_t c = tab[k];
            tab[k] = (uint32_t)(i + 1);
            if (c == 0 || i - (c - 1) > 65535 || quattro(src + c - 1) != v) { i += 1 + (prove++ >> 6); continue; }
            c--; prove = 0;
            while (i > lit && c > 0 && src[i - 1] == src[c - 1]) { i--; c--; }       // si allunga anche all'indietro
            size_t m = 4;
            while (i + m < fineCopia && src[i + m] == src[c + m]) m++;
            sequenza(i, i - c, m);
            i += m; lit = i;
            if (out.size() >= n) return false;
        }
    }
    sequenza(n, 0, 0);
    return out.size() < n;
}
