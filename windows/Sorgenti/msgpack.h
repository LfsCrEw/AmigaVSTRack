// msgpack.h - lettore msgpack minimo (solo lettura), scritto dalla specifica pubblica - SkIzZoLFs / LfsCrew - GPL v3
#pragma once
#include "base.h"
#include <memory>
#include <utility>

struct MP {
    enum Tipo { NIENTE, VERO, INTERO, DECIMALE, TESTO, BINARIO, LISTA, MAPPA } tipo = NIENTE;
    int64_t i = 0;
    double d = 0;
    std::string s;                                  // TESTO e BINARIO
    std::vector<MP> e;                              // LISTA: elementi; MAPPA: chiave, valore, chiave, valore...

    std::string testo() const;
    bool vero(bool &v) const;
    const MP *campo(std::initializer_list<const char *> nomi) const;   // il primo che c'e'
    std::string testoDi(std::initializer_list<const char *> nomi) const;
    std::vector<const MP *> elementi() const;
};
MP leggiMP(const uint8_t *p, size_t n);             // errore (Errore) se i dati sono monchi
