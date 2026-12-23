// tasti_ag.cpp - tasti dell'Amiga -> codici del messaggio Key di AudioGridder (server su un altro PC) - SkIzZoLFs / LfsCrew - GPL v3
// AudioGridder usa i codici dei tasti del Mac per NOME, con la tastiera americana; copia/incolla/taglia/tutto hanno codici loro.
#include "finestra.h"
#include <cstring>

std::vector<int> codiciTastoAG(int tipo, int valore, int mod) {
    std::vector<int> c;
    if (tipo == 1) {
        // 1 Return, 2 Enter, 3 Backspace, 4 Del, 5 Tab, 6 Esc, 7 su, 8 giu', 9 destra, 10 sinistra, 11 Home, 12 End
        static const int sp[13] = {-1, 0x24, 0x24, 0x33, 0x75, 0x30, 0x35, 0x7E, 0x7D, 0x7C, 0x7B, 0x73, 0x77};
        if (valore < 1 || valore > 12) return c;
        if (mod & 1) c.push_back(0x38);
        if (mod & 4) c.push_back(0x3A);
        if (mod & 2) c.push_back(0x3B);
        c.push_back(sp[valore]);
        return c;
    }
    int v = valore & 255, min = v >= 'A' && v <= 'Z' ? v + 32 : v;
    if (mod & 8) {                                  // Amiga + C/V/X/A
        int s = min == 'c' ? 0xF0 : min == 'v' ? 0xF1 : min == 'x' ? 0xF2 : min == 'a' ? 0xF3 : 0;
        if (s) c.push_back(s);
        return c;
    }
    static const char piano[] = "asdfhgzxcv\0bqweryt123465=97-80]ou[ip\0lj'k;\\,/nm.\0 `";             // indice = codice del Mac
    static const char con[]   = "ASDFHGZXCV\0BQWERYT!@#$^%+(&_*)}OU{IP\0LJ\"K:|<?NM>\0 ~";
    if (!v) return c;
    for (int k = 0; k < (int)sizeof piano - 1; k++) {
        if (piano[k] != v && con[k] != v) continue;
        if (con[k] == v && piano[k] != v) c.push_back(0x38);
        else if (mod & 1 && mod & 2) c.push_back(0x38);
        if (mod & 2) c.push_back(0x3B);
        c.push_back(k);
        return c;
    }
    return c;
}
