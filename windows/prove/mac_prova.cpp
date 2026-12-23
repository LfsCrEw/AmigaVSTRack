// mac_prova.cpp - il cuore del Bridge Windows compilato sul Mac per le prove: finestra del plugin finta, niente Win32.
#include "../Sorgenti/servizio.h"
#include "../Sorgenti/sistema.h"
#include <csignal>
#include <unistd.h>
bool serverLocaleAcceso(std::string &v, bool &alto) { v = "prova"; alto = getenv("ALTO") != nullptr; return true; }
std::string scegliCartella() { return "/tmp/cartella scelta"; }
struct Finto : PluginLocale {
    int k = 0;
    bool foto(Quadro &q) override {                 // sfondo fisso + un quadrato che si muove
        q.w = 400; q.h = 300; q.px.resize(400 * 300 * 4); k++;
        for (int y = 0; y < 300; y++) for (int x = 0; x < 400; x++) {
            uint8_t *p = &q.px[(size_t)(y * 400 + x) * 4];
            bool d = x >= k % 350 && x < k % 350 + 20 && y >= 100 && y < 120;
            p[0] = d ? 10 : (uint8_t)(x / 2); p[1] = d ? 20 : (uint8_t)y; p[2] = d ? 250 : (uint8_t)(x ^ y); p[3] = 255;
        }
        return true;
    }
    void mouse(int t, double x, double y, int m, int r) override { scriviLog(fmt("PROVA mouse %d %.0f %.0f %d %d", t, x, y, m, r)); }
    void tasto(int t, int v, int m) override { scriviLog(fmt("PROVA tasto %d %d %d", t, v, m)); }
};
std::shared_ptr<PluginLocale> creaPluginLocale(const std::string &, std::function<void(int &, int &)>) { return std::make_shared<Finto>(); }
bool decodificaImmagine(const Byti &, Quadro &) { return false; }
int main(int n, char **v) {
    signal(SIGPIPE, SIG_IGN);
    avviaRete(); logApri();
    Impostazioni i; i.daArgomenti(std::vector<std::string>(v + 1, v + n));
    auto s = new Servizio(i);
    s->avvia();
    sigset_t w; sigemptyset(&w); sigaddset(&w, SIGTERM); sigaddset(&w, SIGINT);
    pthread_sigmask(SIG_BLOCK, &w, nullptr);
    int x; sigwait(&w, &x);
    s->chiudi();
    _exit(0);
}
