// base.h - Amiga VST Rack, Bridge per Windows - SkIzZoLFs / LfsCrew - GPL v3
// Orologio, cartelle, log, lingua: le poche cose che cambiano fra Windows e Mac (il Mac serve solo per le prove).
#pragma once
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#define VERSIONE_BRIDGE "1.0yW8"                    // "W" = Windows (il rack la mostra accanto al LED del Bridge)

using Byti = std::vector<uint8_t>;

constexpr double FREQ = 3546895.0 / 74.0;           // Arne: 47931 Hz
constexpr int BLOCCO = 256;
constexpr int SLOT_MAX = 16;                        // strumenti: slot 0..15
constexpr int EFF_BASE = 16, RIGHE = 4, POSTI = 3;  // MIXER: effetti negli slot 16..27
constexpr int TOT = EFF_BASE + RIGHE * POSTI;
constexpr size_t CODA_MAX = 16;                     // blocchi al massimo in attesa per un canale

double adesso();                                    // orologio che va solo avanti (secondi)
void dormi(double secondi);
void alzaPrioritaAudio();                           // dal filo dell'audio
std::string oraTesto(const char *formato);          // strftime sull'ora locale
void avviaFilo(std::function<void()> f);            // filo staccato; un'eccezione finisce nel log, non chiude il programma

// cartelle e file: percorsi in UTF-8
std::string cartellaDati();                         // log e impostazioni
std::string cartellaMusica();                       // registrazioni
std::string unisci(const std::string &a, const std::string &b);
std::string genitore(const std::string &p);
bool creaCartelle(const std::string &p);
bool esisteCartella(const std::string &p);
bool cancellaFile(const std::string &p);
bool spostaFile(const std::string &da, const std::string &a);   // sostituisce la destinazione
bool copiaFile(const std::string &da, const std::string &a);
FILE *apriFile(const std::string &p, const char *modo);

// lingua: italiano se il sistema e' italiano, se no inglese; si puo' forzare (--lingua, impostazioni)
extern std::atomic<bool> italiano;
inline const char *T(const char *it, const char *en) { return italiano ? it : en; }

std::string fmt(const char *f, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

// log: finestrella + file bridge.log (quello della volta prima resta come bridge_prima.log)
void logApri();
void scriviLog(const std::string &t);
std::vector<std::string> logCopia();
bool logNuove(uint64_t &visto, std::vector<std::string> &righe, bool &daCapo);  // righe arrivate dopo 'visto'
void logSvuota();
