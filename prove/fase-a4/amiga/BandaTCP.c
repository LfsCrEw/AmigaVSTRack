/* BandaTCP - AmigaVSTRack Fase A4, prova 1 (06/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Misura quanti KB al secondo arrivano dal Mac in TCP (con Miami) sulla Vampire.
 * Serve a capire quanta grafica dei plugin si puo' mandare.
 * Ascolta su una porta TCP, accetta il Mac, riceve tutto quello che arriva e lo butta,
 * e stampa i KB/s ogni 2 secondi (tempi presi con l'E-clock).
 *
 * Uso: BandaTCP [PORTA=n] [BUF=n] [RCVBUF=n] [PRI=n] [TOCCA/S]
 *   BUF     byte chiesti a ogni recv() (default 32768)
 *   RCVBUF  se dato, grandezza della coda di ricezione del socket (SO_RCVBUF)
 *   TOCCA   legge davvero ogni byte ricevuto (come fara' il decompressore): misura anche la memoria
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <libraries/bsdsocket.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include "tempo.h"

static const char versione[] = "$VER: BandaTCP 0.1 (06.12.2026) AmigaVSTRack - SkIzZoLFs / LfsCrew";

struct Library *SocketBase = NULL;

/* aspetta che il socket sia pronto (o Ctrl+C). 1 = pronto, 0 = scaduto, -1 = Ctrl+C/errore */
static int aspetta(LONG s, ULONG ms)
{
    fd_set rf;
    struct timeval tv;
    ULONG sigs = SIGBREAKF_CTRL_C;
    LONG n;
    FD_ZERO(&rf); FD_SET(s, &rf);
    tv.tv_sec = ms / 1000; tv.tv_usec = (ms % 1000) * 1000;
    n = WaitSelect(s + 1, &rf, NULL, NULL, (void *)&tv, &sigs);   /* timeval o TimeVal: stessi 2 long */
    if (sigs & SIGBREAKF_CTRL_C) return -1;
    if (n < 0) return -1;
    return n > 0;
}

static void stampa_kbs(const char *cosa, unsigned long long byte, unsigned long long tic)
{
    unsigned long long kbs10;
    if (!tic) return;
    kbs10 = byte * tempo_hz() * 10ULL / 1024ULL / tic;   /* KB/s con un decimale */
    Printf("%s %ld.%ld KB/s", cosa, (LONG)(kbs10 / 10), (LONG)(kbs10 % 10));
}

int main(void)
{
    LONG arg[5] = {0, 0, 0, 0, 0};
    struct RDArgs *rd;
    ULONG porta = 9001, buf = 32768, rcvbuf = 0;
    LONG  pri = 5, pri_vecchia;
    int   tocca = 0, rc = 20;
    LONG  ls = -1, cs = -1;
    UBYTE *mem = NULL;
    struct sockaddr_in me, da;
    struct Task *io = FindTask(NULL);

    rd = ReadArgs("PORTA/N,BUF/N,RCVBUF/N,PRI/N,TOCCA/S", arg, NULL);
    if (!rd) { PrintFault(IoErr(), "BandaTCP"); return 10; }
    if (arg[0]) porta  = *(LONG *)arg[0];
    if (arg[1]) buf    = *(LONG *)arg[1];
    if (arg[2]) rcvbuf = *(LONG *)arg[2];
    if (arg[3]) pri    = *(LONG *)arg[3];
    tocca = arg[4] != 0;
    FreeArgs(rd);
    if (buf < 512) buf = 512;
    if (buf > 1024 * 1024) buf = 1024 * 1024;
    if (pri < -5) pri = -5;
    if (pri > 20) pri = 20;
    pri_vecchia = SetTaskPri(io, pri);

    if (!tempo_apri()) { PutStr("timer.device non si apre\n"); SetTaskPri(io, pri_vecchia); return 20; }
    if (!(mem = AllocMem(buf, MEMF_PUBLIC))) { PutStr("memoria insufficiente\n"); goto fine; }
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 3))) { PutStr("bsdsocket.library non c'e': rete spenta?\n"); goto fine; }

    ls = socket(AF_INET, SOCK_STREAM, 0);
    if (ls < 0) { PutStr("socket() fallito\n"); goto fine; }
    { LONG uno = 1; setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof(uno)); }
    memset(&me, 0, sizeof(me));
    me.sin_len = sizeof(me); me.sin_family = AF_INET; me.sin_port = (UWORD)porta; me.sin_addr.s_addr = INADDR_ANY;
    if (bind(ls, (struct sockaddr *)&me, sizeof(me)) < 0) { Printf("bind sulla porta %ld fallito\n", (LONG)porta); goto fine; }
    if (listen(ls, 1) < 0) { PutStr("listen() fallito\n"); goto fine; }
    Printf("BandaTCP: porta TCP %ld, recv da %ld byte, RCVBUF %ld, priorita' %ld%s\n",
           (LONG)porta, (LONG)buf, (LONG)rcvbuf, pri, tocca ? ", TOCCA" : "");
    PutStr("Aspetto il Mac... (Ctrl+C per uscire)\n");
    rc = 0;

    for (;;) {   /* un collegamento dopo l'altro, finche' Ctrl+C */
        LONG dl = sizeof(da);
        unsigned long long tot = 0, tot_finestra = 0, t0, t_fin, ora, t_ultimo;
        ULONG somma = 0, chiamate = 0;
        int r;
        while ((r = aspetta(ls, 500)) == 0) ;
        if (r < 0) break;
        cs = accept(ls, (struct sockaddr *)&da, &dl);
        if (cs < 0) { PutStr("accept() fallito\n"); continue; }
        if (rcvbuf) setsockopt(cs, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));
        Printf("Mac collegato: %ld.%ld.%ld.%ld\n",
               (LONG)((da.sin_addr.s_addr >> 24) & 255), (LONG)((da.sin_addr.s_addr >> 16) & 255),
               (LONG)((da.sin_addr.s_addr >> 8) & 255), (LONG)(da.sin_addr.s_addr & 255));
        t0 = t_fin = t_ultimo = tempo_ora();
        for (;;) {
            LONG n;
            r = aspetta(cs, 3000);
            if (r < 0) { rc = 5; break; }
            if (r == 0) { PutStr("niente dati da 3 secondi\n"); break; }
            n = recv(cs, mem, buf, 0);
            if (n <= 0) break;                      /* il Mac ha chiuso */
            chiamate++;
            tot += n; tot_finestra += n;
            t_ultimo = tempo_ora();
            if (tocca) {                            /* legge ogni long: come un decompressore che guarda tutto */
                ULONG *p = (ULONG *)mem; LONG k = n >> 2;
                while (k--) somma += *p++;
            }
            ora = t_ultimo;
            if (ora - t_fin >= (unsigned long long)tempo_hz() * 2) {
                stampa_kbs("  ultimi 2 s:", tot_finestra, ora - t_fin);
                Printf("   (totale %ld KB)\n", (LONG)(tot / 1024));
                tot_finestra = 0; t_fin = ora;
            }
        }
        CloseSocket(cs); cs = -1;
        Printf("Fine collegamento: %ld KB in %ld recv, ", (LONG)(tot / 1024), (LONG)chiamate);
        stampa_kbs("media", tot, t_ultimo - t0);
        Printf("%s\n", tocca && somma == 0x12345678UL ? " " : "");
        if (rc) break;
    }

fine:
    if (cs >= 0) CloseSocket(cs);
    if (ls >= 0) CloseSocket(ls);
    if (SocketBase) CloseLibrary(SocketBase);
    if (mem) FreeMem(mem, buf);
    tempo_chiudi();
    SetTaskPri(io, pri_vecchia);
    if (versione[0] == 0) PutStr(versione);
    return rc;
}
