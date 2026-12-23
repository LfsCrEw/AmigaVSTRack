// registratore.h - registrazione WAV/AIFF a 24 bit di tutto quello che esce dal rack - SkIzZoLFs / LfsCrew - GPL v3
// Mentre si registra i blocchi vanno cosi' come sono (float) in un file grezzo; dopo lo stop si fa il file vero,
// abbassato SOLO se la somma dei canali supera il massimo.
#pragma once
#include "base.h"
#include <condition_variable>

class Registratore {
public:
    std::function<void(int, int, const std::string &)> stato;               // 0 fermo, 1 registra, 2 errore, 3 copia
    std::function<void(const std::string &)> avvisa;
    std::function<std::string(const std::string &)> percorsoAmiga;          // "Dati:Musica" -> cartella di rete ("" = no)
    void avvia(int formato, int dove, const std::string &cartella, double freq);
    void ferma();
    void metti(const float *x, size_t n);                                   // dal filo dell'audio: copia e basta
    bool registra() { std::lock_guard<std::mutex> g(lk); return attivo; }
    bool occupato() const { return lavora; }                                // anche mentre scrive il file finale
    std::atomic<int> secondi{0};
private:
    std::mutex lk;
    std::condition_variable cv;
    bool attivo = false;
    std::atomic<bool> lavora{false};
    std::vector<float> coda;
    int persi = 0;
    void scrivi(std::string lavoro, std::string nome, int formato, int dove, std::string dest, double freq);
};
Byti testaAudio(int formato, double freq, uint32_t frame);                  // intestazione WAV (0) o AIFF (1)
