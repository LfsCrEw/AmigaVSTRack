// tempo.h - tempo, battuta e play ai plugin - SkIzZoLFs / LfsCrew - GPL v3
// Stesse regole di Tempo.swift del Bridge Mac 1.0y (li' c'e' la storia di ogni scelta). In breve:
//  - il tempo viene dal clock MIDI (F8, FA/FB/FC, F2) se arriva, se no dal BPM del rack ("TEMP"); si puo' imporre il rack;
//  - ogni colpo vale per il blocco audio della sua ora, come le note;
//  - BPM = retta ai minimi quadrati sugli ultimi 13..193 colpi, la finestra piu' lunga che resta dritta; dalla 1.0yW3
//    l'errore ammesso cresce con il ballo misurato dei colpi (Amiga occupata), cosi' il rumore non cambia il BPM;
//  - clock fermato: si resta ESTERNI col suo ultimo BPM finche' non si tocca il rack (o chi lo mandava sparisce);
//  - Stop seguito subito da Continua (giro di loop) non ferma il plugin.
#pragma once
#include "base.h"
#include <array>
#include <deque>

constexpr int POSINFO_JUCE7 = 104;                  // grandezza della PositionInfo di JUCE che sappiamo riempire

class Tempo {
public:
    void dalRack(int decimi, bool soloRack, bool aMano);
    void tempoReale(uint8_t x, double t, uint8_t d1 = 0, uint8_t d2 = 0);
    std::array<uint8_t, 3> perRack(double ora);     // BPM in decimi (2 byte), bit 0 esterno, 1 in play, 2 il clock arriva
    Byti posizione(double t, double freq, int grandezza);   // vuota se il formato non e' quello conosciuto
    std::string testo();                            // l'ultima riga "tempo ai plugin: ..." (per la finestra del PC)
private:
    struct Evento { uint8_t x, d1, d2; double t; };
    std::mutex lk;
    std::deque<Evento> coda;
    double bpmRack = 120;
    bool soloRack = false;
    std::vector<double> colpi;
    double bpmClock = 0, candidato = 0;
    int conferme = 0, lente = 0;
    double tColpo = 0;
    int conta = 0;                                  // posizione (in 1/24 di quarto) del PROSSIMO clock
    bool aggancia = false, suonaMED = false, tenuto = false, batteFermo = false, perso = false;
    double tFermo = 0, tPartito = 0, tStop = -1;
    double q0 = 0, t0 = adesso(), bpmModello = 120;
    std::string ultimoDetto;
    int chiaveDetta = -1;
    bool dopoStop = false, salto = false;
    int scarta = 0;                                 // colpi da non misurare dopo una ripartenza (1.0yW6)

    double grazia() const;
    void avanza(double t);
    void fermaSeOra(double t);
    void applica(const Evento &e);
    void parti(double t);
    void retta(size_t n, double &passo, double &curva, double &scarto) const;
    void misura(double t);
    bool clockVivo(double t) const { return !soloRack && bpmClock > 0 && t - tColpo < 1.0; }
    bool esterno(double t) const { return clockVivo(t) || (tenuto && !soloRack && bpmClock > 0); }
    double quarti(double t) const;
    void ribasa(double t) { q0 = quarti(t); t0 = t; }
    void dillo(double t);
};
