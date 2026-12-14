/* RackAHI - Amiga VST Rack (06/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Gemello di RackA1 per chi NON ha Arne: riceve l'audio dal Mac in UDP e lo suona con ahi.device
 * (qualunque scheda o modo AHI: Paula, Toccata, Prelude, AmiGUS, Arne via AHI...).
 * Stesso protocollo di RackA1, cosi' il Bridge non cambia modo di mandare:
 *   Mac -> Amiga  "ARNE" | seq u16 | frame u16 | PCM 16 bit stereo big endian (frame*4 byte)
 *   Amiga -> Mac  "FILL" | ultimo seq u16 | in coda u16 | buchi u32 | suonati u32      (16 byte)
 * L'orologio e' quello di AHI: ogni blocco e' un "suono" dinamico di AHI; quando AHI comincia a suonarne uno
 * chiama il nostro SoundFunc, che mette in fila il blocco DOPO (come l'interrupt di Arne in RackA1).
 *
 * Uso: RackAHI [PORTA=n] [FREQ=n] [MODO=id esadecimale, 0 = modo di serie di AHI] [FRAME=n] [CODA=n] [PARTI=n] [PRI=n]
 * Il task si chiama "RackAHI": VSTRack lo trova (FindTask) e lo ferma con Ctrl+C.
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/io.h>
#include <utility/hooks.h>
#include <dos/dos.h>
#include <devices/ahi.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <libraries/bsdsocket.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/filio.h>
#include <netinet/in.h>
#include <string.h>
#include <stdio.h>
#include "tempo.h"

static const char versione[] = "$VER: RackAHI 0.1 (06.12.2026) Amiga VST Rack - SkIzZoLFs / LfsCrew";

#define MAXSLOT 64

/* ---------------- ahi.device: chiamate dirette (vbcc), offset da ahi_lib.fd (bias 42) ---------------- */
struct Library *AHIBase = NULL;
struct Library *SocketBase = NULL;

struct AHIAudioCtrl *__AHI_AllocAudioA(__reg("a6") struct Library *b, __reg("a1") struct TagItem *t) = "\tjsr\t-42(a6)";
void  __AHI_FreeAudio(__reg("a6") struct Library *b, __reg("a2") struct AHIAudioCtrl *c) = "\tjsr\t-48(a6)";
ULONG __AHI_ControlAudioA(__reg("a6") struct Library *b, __reg("a2") struct AHIAudioCtrl *c, __reg("a1") struct TagItem *t) = "\tjsr\t-60(a6)";
void  __AHI_SetVol(__reg("a6") struct Library *b, __reg("d0") UWORD ch, __reg("d1") LONG vol, __reg("d2") LONG pan,
                   __reg("a2") struct AHIAudioCtrl *c, __reg("d3") ULONG fl) = "\tjsr\t-66(a6)";
void  __AHI_SetFreq(__reg("a6") struct Library *b, __reg("d0") UWORD ch, __reg("d1") ULONG f,
                    __reg("a2") struct AHIAudioCtrl *c, __reg("d2") ULONG fl) = "\tjsr\t-72(a6)";
void  __AHI_SetSound(__reg("a6") struct Library *b, __reg("d0") UWORD ch, __reg("d1") UWORD snd, __reg("d2") ULONG off,
                     __reg("d3") LONG len, __reg("a2") struct AHIAudioCtrl *c, __reg("d4") ULONG fl) = "\tjsr\t-78(a6)";
ULONG __AHI_LoadSound(__reg("a6") struct Library *b, __reg("d0") UWORD snd, __reg("d1") ULONG tipo,
                      __reg("a0") APTR info, __reg("a2") struct AHIAudioCtrl *c) = "\tjsr\t-90(a6)";
void  __AHI_UnloadSound(__reg("a6") struct Library *b, __reg("d0") UWORD snd, __reg("a2") struct AHIAudioCtrl *c) = "\tjsr\t-96(a6)";

/* ---------------- stato condiviso con SoundFunc (gira dentro AHI, anche da interrupt) ---------------- */
static struct {
    ULONG   nslot, frame, freq;
    UBYTE  *slot[MAXSLOT];
    UBYTE  *silenzio;                 /* suono numero nslot */
    volatile ULONG wr, pr, rd;        /* wr scritti (main), pr messi in fila e rd liberati (SoundFunc); rd <= pr <= wr */
    volatile LONG  suona, prossimo;   /* numero del blocco o -1 = silenzio */
    volatile ULONG suonati, silenzi, buchi, eventi;
    volatile UBYTE avviato;
    volatile unsigned long long t_primo, t_ultimo;
    volatile ULONG ev_misurati;
    struct AHIAudioCtrl *ctrl;
    struct Task *task;
    ULONG   sigmask;
} M;

static struct Hook gancio;

/* il blocco DOPO quello che AHI ha appena cominciato */
static void in_fila_dopo(void)
{
    UWORD snd;
    if (M.pr < M.wr) { snd = (UWORD)(M.pr % M.nslot); M.prossimo = (LONG)M.pr; M.pr++; }
    else             { snd = (UWORD)M.nslot;          M.prossimo = -1; }
    __AHI_SetSound(AHIBase, 0, snd, 0, 0, M.ctrl, AHISF_NONE);     /* senza IMM: parte quando finisce l'attuale */
}

/* SoundFunc: AHI ha cominciato il suono "prossimo"; quello di prima e' finito */
static ULONG suono_partito(__reg("a0") struct Hook *h, __reg("a2") struct AHIAudioCtrl *c, __reg("a1") struct AHISoundMessage *m)
{
    LONG fin = M.suona;
    unsigned long long t = tempo_ora();
    if (h || c || m) {}
    M.suona = M.prossimo;
    if (fin >= 0) M.rd = (ULONG)fin + 1;
    if (M.suona >= 0) M.suonati++;
    else { M.silenzi++; if (M.avviato) M.buchi++; }
    if (M.ev_misurati == 0) M.t_primo = t;
    M.t_ultimo = t;
    M.ev_misurati++;
    M.eventi++;
    in_fila_dopo();
    Signal(M.task, M.sigmask);
    return 0;
}

/* ---------------- rete ---------------- */
static UWORD be16(const UBYTE *p) { return (UWORD)((p[0] << 8) | p[1]); }
static void  put16(UBYTE *p, UWORD v) { p[0] = (UBYTE)(v >> 8); p[1] = (UBYTE)v; }
static void  put32(UBYTE *p, ULONG v) { p[0] = (UBYTE)(v >> 24); p[1] = (UBYTE)(v >> 16); p[2] = (UBYTE)(v >> 8); p[3] = (UBYTE)v; }

static void manda_fill(LONG s, struct sockaddr_in *mac, UWORD ultimo_seq)
{
    UBYTE p[16];
    ULONG coda = M.wr - M.rd;
    p[0] = 'F'; p[1] = 'I'; p[2] = 'L'; p[3] = 'L';
    put16(p + 4, ultimo_seq);
    put16(p + 6, (UWORD)coda);
    put32(p + 8, M.buchi);
    put32(p + 12, M.suonati);
    sendto(s, p, 16, 0, (struct sockaddr *)mac, sizeof(*mac));
}

static ULONG esadecimale(const char *t)
{
    ULONG v = 0;
    if (t[0] == '$') t++;
    else if (t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) t += 2;
    for (; *t; t++) {
        int c = *t;
        if (c >= '0' && c <= '9') v = v * 16 + (c - '0');
        else if (c >= 'a' && c <= 'f') v = v * 16 + (c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v = v * 16 + (c - 'A' + 10);
        else break;
    }
    return v;
}

/* ---------------- main ---------------- */
static char  nome_task[] = "RackAHI";
static char *nome_vecchio = NULL;

int main(void)
{
    LONG arg[7] = {0, 0, 0, 0, 0, 0, 0};
    struct RDArgs *rd;
    ULONG porta = 9100, frame = 256, coda = 24, parti = 5, freq = 48000, modo = AHI_DEFAULT_ID;
    LONG  pri = 21, pri_vecchia = 0;
    LONG  s = -1;
    int   sig = -1, i, rc = 20, caricati = 0;
    struct MsgPort *ahiporta = NULL;
    struct AHIRequest *ahireq = NULL;
    int   device_aperto = 0;
    UBYTE *pkt = NULL;
    struct sockaddr_in me, mac, da;
    int   mac_noto = 0;
    UWORD ultimo_seq = 0; int seq_noto = 0;
    ULONG vecchi_di_fila = 0, ripartenze = 0;
    ULONG pacchetti = 0, persi = 0, vecchi = 0, scartati = 0, pieni = 0;
    unsigned long long t_stampa;

    rd = ReadArgs("PORTA/N,FREQ/N,MODO/K,FRAME/N,CODA/N,PARTI/N,PRI/N", arg, NULL);
    if (!rd) { PrintFault(IoErr(), "RackAHI"); return 10; }
    if (arg[0]) porta = *(LONG *)arg[0];
    if (arg[1]) freq  = *(LONG *)arg[1];
    if (arg[2]) modo  = esadecimale((const char *)arg[2]);
    if (arg[3]) frame = *(LONG *)arg[3];
    if (arg[4]) coda  = *(LONG *)arg[4];
    if (arg[5]) parti = *(LONG *)arg[5];
    if (arg[6]) pri   = *(LONG *)arg[6];
    FreeArgs(rd);
    frame &= ~1UL;
    if (frame < 32 || frame > 2048) { PutStr("FRAME deve essere fra 32 e 2048\n"); return 10; }
    if (coda < 2 || coda > MAXSLOT) { PutStr("CODA deve essere fra 2 e 64\n"); return 10; }
    if (freq < 8000 || freq > 96000) { PutStr("FREQ deve essere fra 8000 e 96000\n"); return 10; }
    if (parti < 1 || parti > coda) parti = coda / 2;
    if (pri < -5) pri = -5;
    if (pri > 21) pri = 21;

    memset(&M, 0, sizeof(M));
    M.suona = M.prossimo = -1;
    M.frame = frame; M.nslot = coda; M.freq = freq;
    M.task = FindTask(NULL);
    pri_vecchia = SetTaskPri(M.task, pri);
    nome_vecchio = M.task->tc_Node.ln_Name;
    M.task->tc_Node.ln_Name = nome_task;

    if (!tempo_apri()) { PutStr("timer.device non si apre\n"); goto fine; }
    if ((sig = AllocSignal(-1)) < 0) { PutStr("niente segnali liberi\n"); goto fine; }
    M.sigmask = 1UL << sig;
    for (i = 0; i < (int)coda; i++)
        if (!(M.slot[i] = AllocMem(frame * 4, MEMF_PUBLIC | MEMF_CLEAR))) { PutStr("memoria insufficiente\n"); goto fine; }
    if (!(M.silenzio = AllocMem(frame * 4, MEMF_PUBLIC | MEMF_CLEAR))) { PutStr("memoria insufficiente\n"); goto fine; }
    if (!(pkt = AllocMem(8 + frame * 4 + 64, MEMF_PUBLIC))) { PutStr("memoria insufficiente\n"); goto fine; }

    /* AHI */
    if (!(ahiporta = CreateMsgPort())) goto fine;
    if (!(ahireq = (struct AHIRequest *)CreateIORequest(ahiporta, sizeof(struct AHIRequest)))) goto fine;
    ahireq->ahir_Version = 4;
    if (OpenDevice((STRPTR)AHINAME, AHI_NO_UNIT, (struct IORequest *)ahireq, 0)) {
        PutStr("ahi.device (versione 4 o piu') non si apre: AHI e' installato?\n"); goto fine;
    }
    device_aperto = 1;
    AHIBase = (struct Library *)ahireq->ahir_Std.io_Device;
    gancio.h_Entry = (HOOKFUNC)suono_partito;
    {
        struct TagItem t[] = {
            {AHIA_AudioID, 0}, {AHIA_MixFreq, 0}, {AHIA_Channels, 1}, {AHIA_Sounds, 0},
            {AHIA_SoundFunc, 0}, {TAG_DONE, 0}};
        t[0].ti_Data = modo; t[1].ti_Data = freq; t[3].ti_Data = coda + 1; t[4].ti_Data = (ULONG)&gancio;
        M.ctrl = __AHI_AllocAudioA(AHIBase, t);
    }
    if (!M.ctrl) { PutStr("AHI: il modo audio scelto non si apre (occupato da un altro programma?)\n"); goto fine; }
    for (i = 0; i <= (int)coda; i++) {
        struct AHISampleInfo si;
        si.ahisi_Type = AHIST_S16S;
        si.ahisi_Address = i < (int)coda ? M.slot[i] : M.silenzio;
        si.ahisi_Length = frame;
        if (__AHI_LoadSound(AHIBase, (UWORD)i, AHIST_DYNAMICSAMPLE, &si, M.ctrl) != AHIE_OK) {
            PutStr("AHI: non accetta i blocchi audio (16 bit stereo)\n"); goto fine;
        }
        caricati = i + 1;
    }

    /* rete */
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 3))) { PutStr("bsdsocket.library non c'e': rete spenta?\n"); goto fine; }
    s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) { PutStr("socket() fallito\n"); goto fine; }
    memset(&me, 0, sizeof(me));
    me.sin_len = sizeof(me); me.sin_family = AF_INET; me.sin_port = (UWORD)porta; me.sin_addr.s_addr = INADDR_ANY;
    if (bind(s, (struct sockaddr *)&me, sizeof(me)) < 0) { Printf("bind sulla porta %ld fallito\n", (LONG)porta); goto fine; }
    { LONG uno = 1; IoctlSocket(s, FIONBIO, (char *)&uno); }

    Printf("RackAHI: modo AHI $%08lx, %ld Hz, porta UDP %ld, blocchi da %ld frame, coda %ld, parte dopo %ld, priorita' %ld\n",
           modo, (LONG)freq, (LONG)porta, (LONG)frame, (LONG)coda, (LONG)parti, pri);
    PutStr("Aspetto il Mac... (Ctrl+C per uscire)\n");
    rc = 0;
    t_stampa = tempo_ora();

    for (;;) {
        fd_set rf;
        struct timeval tv;
        ULONG sigs = M.sigmask | SIGBREAKF_CTRL_C;
        LONG n;
        FD_ZERO(&rf); FD_SET(s, &rf);
        tv.tv_sec = 0; tv.tv_usec = 100000;
        n = WaitSelect(s + 1, &rf, NULL, NULL, (void *)&tv, &sigs);
        if (sigs & SIGBREAKF_CTRL_C) break;
        if (n < 0) { PutStr("WaitSelect: errore\n"); break; }

        for (;;) {
            LONG dl = sizeof(da);
            LONG len = recvfrom(s, pkt, 8 + frame * 4 + 64, 0, (struct sockaddr *)&da, &dl);
            UWORD seq, nfr;
            if (len < 0) break;
            if (len < 8 || pkt[0] != 'A' || pkt[1] != 'R' || pkt[2] != 'N' || pkt[3] != 'E') { scartati++; continue; }
            seq = be16(pkt + 4); nfr = be16(pkt + 6);
            if (nfr != frame || len != (LONG)(8 + nfr * 4)) { scartati++; continue; }
            if (!mac_noto || mac.sin_addr.s_addr != da.sin_addr.s_addr || mac.sin_port != da.sin_port) {
                if (mac_noto) ripartenze++;
                mac = da; mac_noto = 1; seq_noto = 0; vecchi_di_fila = 0;
                PutStr("Mac collegato.\n");
            }
            pacchetti++;
            if (seq_noto) {
                UWORD diff = (UWORD)(seq - (UWORD)(ultimo_seq + 1));
                if (diff >= 0x8000U) {
                    vecchi++;
                    if (++vecchi_di_fila < 16) continue;
                    ripartenze++;
                    diff = 0;
                }
                vecchi_di_fila = 0;
                persi += diff;
            }
            ultimo_seq = seq; seq_noto = 1;
            if (M.wr - M.rd >= M.nslot) { pieni++; continue; }
            CopyMem(pkt + 8, M.slot[M.wr % M.nslot], frame * 4);
            M.wr++;                                          /* dopo la copia: SoundFunc lo vede pronto */
        }

        /* partenza: quando ci sono abbastanza blocchi */
        if (!M.avviato && M.wr - M.pr >= parti) {
            struct TagItem t[] = {{AHIC_Play, TRUE}, {TAG_DONE, 0}};
            ULONG e;
            M.suona = -1; M.prossimo = (LONG)M.pr;
            M.pr++;
            M.avviato = 1;
            e = __AHI_ControlAudioA(AHIBase, M.ctrl, t);       /* prima si accende, poi si danno frequenza, volume e suono */
            __AHI_SetFreq(AHIBase, 0, freq, M.ctrl, AHISF_IMM);
            __AHI_SetVol(AHIBase, 0, 0x10000, 0x8000, M.ctrl, AHISF_IMM);
            __AHI_SetSound(AHIBase, 0, (UWORD)(M.prossimo % M.nslot), 0, 0, M.ctrl, AHISF_IMM);
            Printf("Suono partito (AHI risponde %ld).\n", (LONG)e);
        }

        if (mac_noto) manda_fill(s, &mac, ultimo_seq);

        {
            unsigned long long ora = tempo_ora();
            if (ora - t_stampa >= (unsigned long long)tempo_hz() * 5) {
                t_stampa = ora;
                Printf("pacchetti %ld  persi %ld  vecchi %ld  pieni %ld  | suonati %ld  buchi %ld  eventi %ld | coda %ld\n",
                       (LONG)pacchetti, (LONG)persi, (LONG)vecchi, (LONG)pieni,
                       (LONG)M.suonati, (LONG)M.buchi, (LONG)M.eventi, (LONG)(M.wr - M.rd));
            }
        }
    }

fine:
    if (M.ctrl) {
        struct TagItem t[] = {{AHIC_Play, FALSE}, {TAG_DONE, 0}};
        if (M.avviato) __AHI_ControlAudioA(AHIBase, M.ctrl, t);
        for (i = 0; i < caricati; i++) __AHI_UnloadSound(AHIBase, (UWORD)i, M.ctrl);
        __AHI_FreeAudio(AHIBase, M.ctrl);
        M.ctrl = NULL;
    }
    if (M.avviato) {
        unsigned long long dt = M.t_ultimo - M.t_primo;
        Printf("\nFine. Pacchetti %ld, persi %ld, vecchi %ld, scartati %ld, coda piena %ld, ripartenze del Mac %ld\n",
               (LONG)pacchetti, (LONG)persi, (LONG)vecchi, (LONG)scartati, (LONG)pieni, (LONG)ripartenze);
        Printf("Blocchi suonati %ld, silenzi %ld, BUCHI %ld\n", (LONG)M.suonati, (LONG)M.silenzi, (LONG)M.buchi);
        if (M.ev_misurati > 10 && dt > 0) {
            unsigned long long hz100 = (unsigned long long)(M.ev_misurati - 1) * M.frame * tempo_hz() * 100ULL / dt;
            Printf("Frequenza misurata: %ld.%02ld Hz (chiesta %ld)\n", (LONG)(hz100 / 100), (LONG)(hz100 % 100), (LONG)freq);
        }
    }
    if (device_aperto) CloseDevice((struct IORequest *)ahireq);
    if (ahireq) DeleteIORequest((struct IORequest *)ahireq);
    if (ahiporta) DeleteMsgPort(ahiporta);
    if (s >= 0) CloseSocket(s);
    if (SocketBase) CloseLibrary(SocketBase);
    if (pkt) FreeMem(pkt, 8 + frame * 4 + 64);
    for (i = 0; i < MAXSLOT; i++) if (M.slot[i]) FreeMem(M.slot[i], frame * 4);
    if (M.silenzio) FreeMem(M.silenzio, frame * 4);
    if (sig >= 0) FreeSignal(sig);
    tempo_chiudi();
    if (nome_vecchio) M.task->tc_Node.ln_Name = nome_vecchio;
    SetTaskPri(M.task, pri_vecchia);
    (void)versione;
    return rc;
}
