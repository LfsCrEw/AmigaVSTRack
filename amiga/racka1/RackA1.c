/* RackA1 - AmigaVSTRack Fase A1 (06/12/2026, 0.10 del 24/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Riceve audio dal Mac in UDP e lo suona su un canale Arne (16 bit stereo, DMA, interrupt).
 * La Vampire fa da orologio: dopo ogni blocco suonato manda al Mac un pacchetto FILL
 * (quanti blocchi ha in coda), il Mac manda solo quello che serve.
 *
 * Pacchetti (Big Endian):
 *   Mac -> Amiga  "ARNE" | seq u16 | frame u16 | PCM 16 bit stereo (frame*4 byte)
 *   Amiga -> Mac  "FILL" | ultimo seq u16 | in coda u16 | buchi u32 | suonati u32      (16 byte)
 *                 0.7: + persi u32 | pieni u32 | recuperati u32 (28 byte; chi legge solo i primi 16 non se ne accorge)
 *                 0.8: + sveglia u32 | ricezione u32 | invio u32 (40 byte): fermi piu' lunghi di questo task, in us
 *   Amiga -> Mac  "RIMA" | primo seq u16 | quanti u16                                   (8 byte, 0.7)
 *   0.9: Mac -> Amiga "ARNE" | seq | frame SENZA PCM (8 byte) = un blocco di SILENZIO; FILL di 44 byte: + capacita' u32
 *        (bit 0 = capisce il silenzio corto). Il Bridge lo usa solo se lo legge nel FILL: un RackA1 vecchio non lo riceve.
 *   0.10: Mac -> Amiga "ARNE" | seq | frame | quanti u16 (10 byte) = "quanti" blocchi di silenzio, numeri seq..seq+quanti-1;
 *        capacita' bit 1 = lo capisce. Da quando ne arriva uno (= Bridge nuovo) i FILL diventano RADI: uno ogni 4 blocchi
 *        suonati se arriva silenzio, ogni 2 se arriva suono; subito se la coda scende a 3; comunque ogni 50 ms.
 *
 * Arne (Scoperte-Amiga/audio-arne.md, codice di The Arniex):
 *   canale n a $DFF400+n*$10: PTR, LEN (coppie = 2 frame), VOL, CTRL 5 = 16 bit stereo continuo, PER.
 *   Quando il canale prende PTR/LEN accende il suo bit in INTREQ2R: si scrive allora il blocco DOPO.
 *   Interrupt: vettore 20 (VBR+$50), livello 4, uno per i canali 4..15 -> il nostro gestore conta e
 *   chiede un livello 2 (PORTS), dove lavora c_server. Canale prenotato nel semaforo "ArneCanali".
 *   Solo SCRITTURE sui registri dei canali. Niente Forbid/Disable lunghi (V4net).
 *
 * 0.5: il task si chiama "RackA1 canale N": VSTRack lo trova (FindTask) per fermarlo con Ctrl+C.
 * 0.7 (08/12/2026): il FILL dice anche i pacchetti PERSI in rete e quelli buttati a coda PIENA, cosi' il Bridge
 *      sa di chi e' ogni buco (prima li stampava solo qui, e lanciato dal rack l'uscita e' NIL:).
 *      PACCHETTI PERSI RIMANDATI (misura dell'utente: con la finestra del plugin aperta la V4 perde 1-2 pacchetti
 *      ogni 5 s = 5 ms di suono che mancano, un "tic"): quando arriva un numero piu' avanti del previsto, al posto
 *      dei mancanti si mettono in coda dei POSTI VUOTI (silenzio) e si chiede "RIMA" al Mac. Il pezzo rimandato
 *      arriva dopo 1-2 ms e va nel suo posto, se Arne non l'ha ancora preso (la riserva da' 40 ms e piu').
 * 0.8 (19/12/2026): misura dove resta fermo. Quando l'Amiga manda dati al Mac i FILL arrivano tardi (fino a 200 ms): e' la
 *      fila della rete o siamo fermi noi? "sveglia" = da quando Arne ha finito un blocco a quando il task riparte,
 *      "ricezione" = svuotare la porta, "invio" = il sendto del FILL. Il massimo degli ultimi 2-4 secondi.
 * 0.9 (24/12/2026): SILENZIO CORTO. Misura dell'utente: Amiga al 98% "facendo nulla" (Miami 32%, v4net 20%, tre RackA1
 *      33%) con tre canali a volume 0: ognuno riceveva 188 pacchetti da 1 KB al secondo di zeri. Ora il silenzio arriva in
 *      8 byte e qui si copia dal blocco di silenzio: la rete porta ~1/100 dei byte e la scheda di rete lavora meno.
 * 0.10 (24/12/2026): PACCHETTI RADI. Con 0.9 l'Amiga restava al 77-81% in silenzio: v4net 51%, Miami 24%. Costa il NUMERO
 *      di pacchetti, non la grandezza: 188 dal Mac + 188 FILL (anzi di piu': un FILL anche a ogni pacchetto arrivato) al
 *      secondo per canale. Ora in silenzio ~47 + ~47, suonando 188 + ~94.
 * 0.6: PRI fino a 21 (VSTRack lo lancia con PRI=21): trascinando le finestre input.device (pri 20) non lo blocca piu'.
 *
 * Uso: RackA1 [PORTA=n] [CANALE=n] [FRAME=n] [CODA=n] [PARTI=n] [VOL=n] [PER=n] [PRI=n]
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/interrupts.h>
#include <exec/semaphores.h>
#include <exec/execbase.h>
#include <hardware/intbits.h>
#include <dos/dos.h>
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

static const char versione[] = "$VER: RackA1 0.10 (24.12.2026) AmigaVSTRack Fase A1 - SkIzZoLFs / LfsCrew";

/* ---------------- hardware ---------------- */
#define REG16(a)   (*(volatile UWORD *)(a))
#define REG32(a)   (*(volatile ULONG *)(a))
#define DMACON     REG16(0x00DFF096UL)
#define DMACON2    REG16(0x00DFF296UL)
#define DMACON2R   REG16(0x00DFF202UL)
#define INTENA2    REG16(0x00DFF29AUL)
#define INTREQ2    REG16(0x00DFF29CUL)
#define CH(n,o)    (0x00DFF400UL + (ULONG)(n) * 0x10UL + (o))
#define CIAAPRA    (*(volatile UBYTE *)0x00BFE001UL)

#define CLOCK_PAL  3546895UL
#define MAXSLOT    64
#define NOME_CANALE "AmigaVSTRack"

/* dal file assembler */
extern void  stub_inizio(void);
extern void  stub_fine(void);
extern ULONG stub_old;
extern ULONG stub_eventi;
extern UWORD stub_bit;
extern void  server_asm(void);
extern ULONG leggivbr(void);

/* registro comune dei canali (uguale a TheArniex/Sorgenti/arniex.h) */
#define ARNE_CANALI_NOME "ArneCanali"
struct ArneCanali {
    struct SignalSemaphore ac_Sem;
    UWORD  ac_Versione;
    UWORD  ac_Pad;
    char   ac_Chi[16][24];
};

struct Library *SocketBase = NULL;

/* ---------------- stato condiviso con l'interrupt ---------------- */
static struct {
    int     canale;
    UWORD   bit;              /* bit del canale in DMACON2/INTENA2/INTREQ2 (canale-4) */
    UWORD   per;
    UWORD   vol;
    ULONG   nslot;            /* blocchi in coda al massimo */
    ULONG   frame;            /* frame per blocco (pari) */
    UBYTE  *slot[MAXSLOT];
    UWORD   slot_seq[MAXSLOT];       /* 0.7: numero del pacchetto in quel posto */
    UBYTE   slot_vuoto[MAXSLOT];     /* 0.7: 1 = posto tenuto per un pacchetto perso (c'e' silenzio) */
    UBYTE  *silenzio;
    /* contatori: wr scritti (main), pr programmati e rd liberati (interrupt); rd <= pr <= wr */
    volatile ULONG wr, pr, rd;
    volatile LONG  suona, prossimo;    /* numero del blocco (contatore) o -1 = silenzio */
    volatile ULONG suonati, silenzi, buchi, eventi;
    volatile UBYTE avviato;
    /* misura della frequenza vera */
    volatile unsigned long long t_primo, t_ultimo;
    volatile ULONG ev_misurati;
    volatile unsigned long long t_chiama;   /* 0.8: ora del primo evento non ancora servito dal task (0 = nessuno) */
    /* interrupt */
    ULONG   ev_visti;
    volatile ULONG *p_eventi; /* dentro il blocco copiato del gestore */
    struct Task *task;
    ULONG   sigmask;
} M;

static UBYTE *stub_mem = NULL;   /* copia del gestore del vettore 20 */
static ULONG  stub_size = 0;
static ULONG  vbr = 0;
static int    vettore_messo = 0, server_messo = 0;
static struct Interrupt srv;

/* ---------------- canali Arne: registro comune ---------------- */
static int uguale(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static struct ArneCanali *registro(void)
{
    struct ArneCanali *ac;
    Forbid();
    ac = (struct ArneCanali *)FindSemaphore((STRPTR)ARNE_CANALI_NOME);
    if (!ac) {
        /* come The Arniex: resta in memoria anche dopo di noi, il nome va dentro il blocco */
        ac = AllocMem(sizeof(struct ArneCanali) + 16, MEMF_PUBLIC | MEMF_CLEAR);
        if (ac) {
            char *nm = (char *)(ac + 1);
            strcpy(nm, ARNE_CANALI_NOME);
            ac->ac_Sem.ss_Link.ln_Name = nm;
            ac->ac_Versione = 1;
            AddSemaphore(&ac->ac_Sem);
        }
    }
    Permit();
    return ac;
}

static int prenota_canale(int voluto)
{
    struct ArneCanali *ac = registro();
    UWORD d2 = DMACON2R;
    int c, scelto = -1;
    if (!ac) return -1;
    ObtainSemaphore(&ac->ac_Sem);
    if (voluto >= 4 && voluto <= 15) {
        if (!(d2 & (1U << (voluto - 4))) && !ac->ac_Chi[voluto][0]) scelto = voluto;
    } else {
        /* The Arniex prende dal 15 in giu': noi dal 14 in giu', fino al 5 (il 4 e' di ApolloPlay) */
        for (c = 14; c >= 5; c--) {
            if (d2 & (1U << (c - 4))) continue;
            if (ac->ac_Chi[c][0]) continue;
            scelto = c; break;
        }
    }
    if (scelto >= 0) strcpy(ac->ac_Chi[scelto], NOME_CANALE);
    ReleaseSemaphore(&ac->ac_Sem);
    return scelto;
}

static void libera_canale(int c)
{
    struct ArneCanali *ac;
    if (c < 0) return;
    Forbid();
    ac = (struct ArneCanali *)FindSemaphore((STRPTR)ARNE_CANALI_NOME);
    Permit();
    if (!ac) return;
    ObtainSemaphore(&ac->ac_Sem);
    if (uguale(ac->ac_Chi[c], NOME_CANALE)) ac->ac_Chi[c][0] = 0;
    ReleaseSemaphore(&ac->ac_Sem);
}

/* ---------------- hardware del canale ---------------- */
static void pausa(int n) { int i; for (i = 0; i < n; i++) (void)CIAAPRA; }

static void hw_blocco(UBYTE *buf)
{
    REG32(CH(M.canale, 0x0)) = (ULONG)buf;
    REG32(CH(M.canale, 0x4)) = M.frame / 2;          /* LEN in coppie = 2 frame stereo */
}

static void hw_avvia(void)                           /* PTR/LEN del primo blocco gia' scritti */
{
    DMACON2 = M.bit;
    pausa(20);
    INTREQ2 = M.bit;
    REG16(CH(M.canale, 0x8)) = M.vol;
    REG16(CH(M.canale, 0xA)) = 5;                    /* 16 bit stereo, continuo */
    REG16(CH(M.canale, 0xC)) = M.per;
    M.ev_visti = *M.p_eventi;
    INTENA2 = (UWORD)(0x8000U | M.bit);
    DMACON2 = (UWORD)(0x8000U | M.bit);
    DMACON  = 0x8200;
}

static void hw_ferma(void)
{
    INTENA2 = M.bit;
    DMACON2 = M.bit;
    REG16(CH(M.canale, 0x8)) = 0;
    INTREQ2 = M.bit;
}

/* ---------------- interrupt (livello 2) ---------------- */
/* Programma il blocco DOPO quello che Arne ha appena preso. */
static void programma_dopo(void)
{
    if (M.pr < M.wr) {
        hw_blocco(M.slot[M.pr % M.nslot]);
        M.prossimo = (LONG)M.pr;
        M.pr++;
    } else {
        hw_blocco(M.silenzio);
        M.prossimo = -1;
    }
}

/* Un evento = Arne ha preso il blocco "prossimo"; quello di prima e' finito. */
static void evento(void)
{
    LONG fin = M.suona;
    unsigned long long t = tempo_ora();
    M.suona = M.prossimo;
    if (fin >= 0) M.rd = (ULONG)fin + 1;             /* il blocco finito torna libero */
    if (M.suona >= 0) M.suonati++;
    else { M.silenzi++; if (M.avviato) M.buchi++; }
    if (M.ev_misurati == 0) M.t_primo = t;
    M.t_ultimo = t;
    M.ev_misurati++;
    if (!M.t_chiama) M.t_chiama = t;
    programma_dopo();
    Signal(M.task, M.sigmask);
}

ULONG c_server(APTR dati)
{
    ULONG e, n;
    if (dati) {}
    e = *M.p_eventi;
    n = e - M.ev_visti;
    if (!n) return 0;
    M.ev_visti = e;
    M.eventi += n;
    if (n > 4) n = 4;
    while (n--) evento();
    return 0;
}

static int metti_interrupt(void)
{
    volatile ULONG *vt;
    ULONG off_old, off_ev, off_bit;
    stub_size = (ULONG)((UBYTE *)stub_fine - (UBYTE *)stub_inizio);
    off_old = (ULONG)((UBYTE *)&stub_old - (UBYTE *)stub_inizio);
    off_ev  = (ULONG)((UBYTE *)&stub_eventi - (UBYTE *)stub_inizio);
    off_bit = (ULONG)((UBYTE *)&stub_bit - (UBYTE *)stub_inizio);
    stub_mem = AllocMem(stub_size, MEMF_PUBLIC | MEMF_CLEAR);
    if (!stub_mem) return 0;
    CopyMem((APTR)stub_inizio, stub_mem, stub_size);
    M.p_eventi = (volatile ULONG *)(stub_mem + off_ev);
    *M.p_eventi = 0;
    M.ev_visti = 0;
    CacheClearU();

    srv.is_Node.ln_Type = NT_INTERRUPT;
    srv.is_Node.ln_Pri  = 10;
    srv.is_Node.ln_Name = (char *)"AmigaVSTRack A1";
    srv.is_Data = &M;
    srv.is_Code = (void (*)())server_asm;
    AddIntServer(INTB_PORTS, &srv);
    server_messo = 1;

    vbr = Supervisor((ULONG (*)())leggivbr);
    vt = (volatile ULONG *)vbr;
    Disable();
    *(volatile ULONG *)(stub_mem + off_old) = vt[20];
    *(volatile UWORD *)(stub_mem + off_bit) = M.bit;
    CacheClearU();
    vt[20] = (ULONG)stub_mem;
    Enable();
    vettore_messo = 1;
    return 1;
}

static void togli_interrupt(void)
{
    volatile ULONG *vt = (volatile ULONG *)vbr;
    ULONG off_bit = (ULONG)((UBYTE *)&stub_bit - (UBYTE *)stub_inizio);
    ULONG off_old = (ULONG)((UBYTE *)&stub_old - (UBYTE *)stub_inizio);
    if (server_messo) { RemIntServer(INTB_PORTS, &srv); server_messo = 0; }
    if (vettore_messo) {
        int coperto;
        Disable();
        *(volatile UWORD *)(stub_mem + off_bit) = 0;  /* da ora passa tutto al gestore di prima */
        coperto = (vt[20] != (ULONG)stub_mem);
        if (!coperto) vt[20] = *(volatile ULONG *)(stub_mem + off_old);
        Enable();
        vettore_messo = 0;
        if (coperto) {
            /* qualcuno si e' messo sopra di noi: il blocco resta in memoria (pochi byte), il programma esce lo stesso */
            PutStr("Nota: il vettore 20 e' stato preso da un altro programma dopo di noi: lascio in memoria il gestore (60 byte).\n");
            stub_mem = NULL;
        }
    }
    if (stub_mem) { FreeMem(stub_mem, stub_size); stub_mem = NULL; }
}

/* ---------------- rete ---------------- */
static UWORD be16(const UBYTE *p) { return (UWORD)((p[0] << 8) | p[1]); }
static void  put16(UBYTE *p, UWORD v) { p[0] = (UBYTE)(v >> 8); p[1] = (UBYTE)v; }
static void  put32(UBYTE *p, ULONG v) { p[0] = (UBYTE)(v >> 24); p[1] = (UBYTE)(v >> 16); p[2] = (UBYTE)(v >> 8); p[3] = (UBYTE)v; }

/* 0.8: i fermi piu' lunghi (tic dell'E-clock), [0] = adesso, [1] = la finestra di 2 s prima */
static ULONG fermo[2][3];
static void segna(int quale, unsigned long long da, unsigned long long a)
{
    ULONG d = a > da ? (ULONG)(a - da) : 0;
    if (d > fermo[0][quale]) fermo[0][quale] = d;
}
static ULONG fermo_us(int quale)
{
    ULONG d = fermo[0][quale] > fermo[1][quale] ? fermo[0][quale] : fermo[1][quale];
    return (ULONG)((unsigned long long)d * 1000000ULL / tempo_hz());
}

static void manda_fill(LONG s, struct sockaddr_in *mac, UWORD ultimo_seq, ULONG persi, ULONG pieni, ULONG recuperati)
{
    UBYTE p[44];
    ULONG coda = M.wr - M.rd;
    p[0] = 'F'; p[1] = 'I'; p[2] = 'L'; p[3] = 'L';
    put16(p + 4, ultimo_seq);
    put16(p + 6, (UWORD)coda);
    put32(p + 8, M.buchi);
    put32(p + 12, M.suonati);
    put32(p + 16, persi);
    put32(p + 20, pieni);
    put32(p + 24, recuperati);
    { int k; for (k = 0; k < 3; k++) put32(p + 28 + 4 * k, fermo_us(k)); }
    put32(p + 40, 3);                    /* capacita': bit 0 = silenzio corto (0.9), bit 1 = silenzio multiplo + FILL radi (0.10) */
    sendto(s, p, 44, 0, (struct sockaddr *)mac, sizeof(*mac));
}

static void chiedi_rima(LONG s, struct sockaddr_in *mac, UWORD primo, UWORD quanti)
{
    UBYTE p[8];
    p[0] = 'R'; p[1] = 'I'; p[2] = 'M'; p[3] = 'A';
    put16(p + 4, primo);
    put16(p + 6, quanti);
    sendto(s, p, 8, 0, (struct sockaddr *)mac, sizeof(*mac));
}

/* un pacchetto rimandato: nel suo posto vuoto, se Arne non l'ha ancora preso (pr = primo non ancora programmato).
 * Sotto Disable: l'interrupt non programma quel posto mentre lo si riempie (1 KB, pochi microsecondi). 1 = messo */
static int metti_rimandato(UWORD seq, const UBYTE *dati)
{
    ULONG i;
    int ok = 0;
    Disable();
    for (i = M.pr; i != M.wr; i++) {
        ULONG k = i % M.nslot;
        if (M.slot_vuoto[k] && M.slot_seq[k] == seq) {
            CopyMem((APTR)dati, M.slot[k], M.frame * 4);
            CacheClearE(M.slot[k], M.frame * 4, CACRF_ClearD);   /* in memoria PRIMA che l'interrupt lo dia ad Arne */
            M.slot_vuoto[k] = 0;
            ok = 1;
            break;
        }
    }
    Enable();
    return ok;
}

/* ---------------- main ---------------- */
static char  nome_task[32];
static char *nome_vecchio = NULL;

int main(void)
{
    LONG arg[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    struct RDArgs *rd;
    ULONG porta = 9000, frame = 256, coda = 8, parti = 3, vol = 0x40, per = 74;
    int   voluto = 0;
    LONG  pri = 5, pri_vecchia = 0;
    LONG  s = -1;
    int   sig = -1, i, rc = 20;
    UBYTE *pkt = NULL;
    struct sockaddr_in me, mac, da;
    int   mac_noto = 0;
    UWORD ultimo_seq = 0; int seq_noto = 0;
    ULONG vecchi_di_fila = 0, ripartenze = 0;
    ULONG pacchetti = 0, persi = 0, vecchi = 0, scartati = 0, pieni = 0, recuperati = 0;
    int mac_multi = 0, ultimo_zitto = 1;     /* 0.10: il Mac manda silenzi multipli (FILL radi); l'ultimo arrivato era silenzio */
    ULONG fill_fatti = 0;                    /* 0.10: blocchi suonati (o buchi) al FILL precedente */
    unsigned long long t_fill = 0;
    unsigned long long t_stampa, t_giro, t_fermo;

    rd = ReadArgs("PORTA/N,CANALE/N,FRAME/N,CODA/N,PARTI/N,VOL/N,PER/N,PRI/N", arg, NULL);
    if (!rd) { PrintFault(IoErr(), "RackA1"); return 10; }
    if (arg[0]) porta  = *(LONG *)arg[0];
    if (arg[1]) voluto = (int)*(LONG *)arg[1];
    if (arg[2]) frame  = *(LONG *)arg[2];
    if (arg[3]) coda   = *(LONG *)arg[3];
    if (arg[4]) parti  = *(LONG *)arg[4];
    if (arg[5]) vol    = *(LONG *)arg[5];
    if (arg[6]) per    = *(LONG *)arg[6];
    if (arg[7]) pri    = *(LONG *)arg[7];
    FreeArgs(rd);
    frame &= ~1UL;
    if (frame < 32 || frame > 2048) { PutStr("FRAME deve essere fra 32 e 2048\n"); return 10; }
    if (coda < 2 || coda > MAXSLOT) { PutStr("CODA deve essere fra 2 e 64\n"); return 10; }
    if (parti < 1 || parti > coda) parti = coda / 2;
    if (vol > 0x80) vol = 0x80;
    if (per < 60 || per > 200) per = 74;

    memset(&M, 0, sizeof(M));
    M.canale = -1; M.suona = M.prossimo = -1;
    M.frame = frame; M.nslot = coda; M.per = (UWORD)per; M.vol = (UWORD)((vol << 8) | vol);
    M.task = FindTask(NULL);
    if (pri < -5) pri = -5;
    if (pri > 21) pri = 21;          /* 0.6: 21 = sopra input.device (20), che sposta le finestre: niente buchi trascinando */
    /* priorita' sopra i programmi normali: se il task resta indietro la coda si svuota (buchi) */
    pri_vecchia = SetTaskPri(M.task, pri);

    if (!tempo_apri()) { PutStr("timer.device non si apre\n"); SetTaskPri(M.task, pri_vecchia); return 20; }
    if ((sig = AllocSignal(-1)) < 0) { PutStr("niente segnali liberi\n"); goto fine; }
    M.sigmask = 1UL << sig;
    for (i = 0; i < (int)coda; i++)
        if (!(M.slot[i] = AllocMem(frame * 4, MEMF_PUBLIC | MEMF_CLEAR))) { PutStr("memoria insufficiente\n"); goto fine; }
    if (!(M.silenzio = AllocMem(frame * 4, MEMF_PUBLIC | MEMF_CLEAR))) { PutStr("memoria insufficiente\n"); goto fine; }
    CacheClearE(M.silenzio, frame * 4, CACRF_ClearD);
    if (!(pkt = AllocMem(8 + frame * 4 + 64, MEMF_PUBLIC))) { PutStr("memoria insufficiente\n"); goto fine; }

    if (!(SocketBase = OpenLibrary("bsdsocket.library", 3))) { PutStr("bsdsocket.library non c'e': rete spenta?\n"); goto fine; }
    s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) { PutStr("socket() fallito\n"); goto fine; }
    memset(&me, 0, sizeof(me));
    me.sin_len = sizeof(me); me.sin_family = AF_INET; me.sin_port = (UWORD)porta; me.sin_addr.s_addr = INADDR_ANY;
    if (bind(s, (struct sockaddr *)&me, sizeof(me)) < 0) { Printf("bind sulla porta %ld fallito\n", (LONG)porta); goto fine; }
    { LONG uno = 1; IoctlSocket(s, FIONBIO, (char *)&uno); }

    M.canale = prenota_canale(voluto);
    if (M.canale < 0) { PutStr("nessun canale Arne libero (o quello scelto e' occupato)\n"); goto fine; }
    M.bit = (UWORD)(1U << (M.canale - 4));
    /* 0.5: nome del task col canale, cosi' VSTRack lo trova e lo ferma (FindTask + Ctrl+C) */
    nome_vecchio = M.task->tc_Node.ln_Name;
    sprintf(nome_task, "RackA1 canale %ld", (LONG)M.canale);
    M.task->tc_Node.ln_Name = nome_task;
    if (!metti_interrupt()) { PutStr("memoria insufficiente per l'interrupt\n"); goto fine; }

    Printf("RackA1: priorita' %ld, porta UDP %ld, canale Arne %ld, PER %ld = %ld Hz, blocchi da %ld frame (%ld us), coda %ld, parte dopo %ld\n",
           pri, (LONG)porta, (LONG)M.canale, (LONG)per, (LONG)(CLOCK_PAL / per), (LONG)frame,
           (LONG)((unsigned long long)frame * 1000000ULL * per / CLOCK_PAL), (LONG)coda, (LONG)parti);
    PutStr("Aspetto il Mac... (Ctrl+C per uscire)\n");
    rc = 0;
    t_stampa = t_fermo = tempo_ora();

    for (;;) {
        fd_set rf;
        struct timeval tv;
        ULONG sigs = M.sigmask | SIGBREAKF_CTRL_C;
        LONG n;
        FD_ZERO(&rf); FD_SET(s, &rf);
        tv.tv_sec = 0; tv.tv_usec = 100000;
        n = WaitSelect(s + 1, &rf, NULL, NULL, (void *)&tv, &sigs);  /* timeval o TimeVal: stessi 2 long */
        if (sigs & SIGBREAKF_CTRL_C) break;
        if (n < 0) { PutStr("WaitSelect: errore\n"); break; }
        {
            unsigned long long chiama;
            Disable(); chiama = M.t_chiama; M.t_chiama = 0; Enable();
            t_giro = tempo_ora();
            if (chiama) segna(0, chiama, t_giro);
            if (t_giro - t_fermo >= (unsigned long long)tempo_hz() * 2) {     /* finestra nuova */
                int k;
                t_fermo = t_giro;
                for (k = 0; k < 3; k++) { fermo[1][k] = fermo[0][k]; fermo[0][k] = 0; }
            }
        }

        /* tutti i pacchetti arrivati */
        for (;;) {
            LONG dl = sizeof(da);
            LONG len = recvfrom(s, pkt, 8 + frame * 4 + 64, 0, (struct sockaddr *)&da, &dl);
            UWORD seq, nfr, primo, quanti, qb;
            const UBYTE *dati;
            if (len < 0) break;
            if (len < 8 || pkt[0] != 'A' || pkt[1] != 'R' || pkt[2] != 'N' || pkt[3] != 'E') { scartati++; continue; }
            primo = be16(pkt + 4); nfr = be16(pkt + 6);
            if (nfr != frame || (len != (LONG)(8 + nfr * 4) && len != 8 && len != 10)) { scartati++; continue; }
            quanti = len == 10 ? be16(pkt + 8) : 1;         /* 0.10: 10 byte = "quanti" blocchi di silenzio */
            if (quanti < 1 || quanti > 32) { scartati++; continue; }
            dati = len == (LONG)(8 + nfr * 4) ? pkt + 8 : M.silenzio;   /* 0.9: 8 byte = un blocco di silenzio */
            ultimo_zitto = dati == M.silenzio;
            /* Mac nuovo o ripartito (il Bridge prende una porta nuova a ogni avvio): i FILL vanno a lui
             * e la numerazione riparte da quello che manda adesso */
            if (!mac_noto || mac.sin_addr.s_addr != da.sin_addr.s_addr || mac.sin_port != da.sin_port) {
                if (mac_noto) ripartenze++;
                mac = da; mac_noto = 1; seq_noto = 0; vecchi_di_fila = 0; mac_multi = 0;
                Printf("Mac collegato: %ld.%ld.%ld.%ld porta %ld\n",
                (LONG)((da.sin_addr.s_addr >> 24) & 255), (LONG)((da.sin_addr.s_addr >> 16) & 255),
                (LONG)((da.sin_addr.s_addr >> 8) & 255), (LONG)(da.sin_addr.s_addr & 255), (LONG)da.sin_port); }
            if (len == 10) mac_multi = 1;
            for (qb = 0; qb < quanti; qb++) {               /* 0.10: ogni blocco del pacchetto, col suo numero */
                seq = (UWORD)(primo + qb);
                pacchetti++;
                if (seq_noto) {
                    UWORD diff = (UWORD)(seq - (UWORD)(ultimo_seq + 1));
                    if (diff >= 0x8000U) {                           /* doppio o arrivato tardi */
                        if (metti_rimandato(seq, dati)) { recuperati++; continue; }      /* 0.7: un perso che torna */
                        vecchi++;
                        if (qb > 0) continue;           /* 0.10: un pacchetto multiplo vecchio conta una volta sola */
                        /* tanti "vecchi" di fila = il Mac e' ripartito da capo (numeri da 0): si riaggancia */
                        if (++vecchi_di_fila < 16) continue;
                        ripartenze++;
                        diff = 0;
                    }
                    vecchi_di_fila = 0;
                    persi += diff;
                    /* 0.7: pochi mancanti e spazio in coda: posti vuoti al loro posto (silenzio finche' non tornano) */
                    if (diff > 0 && diff <= 8 && M.avviato && M.wr - M.rd + diff < M.nslot) {
                        UWORD k;
                        for (k = 0; k < diff; k++) {
                            ULONG j = M.wr % M.nslot;
                            CopyMem(M.silenzio, M.slot[j], M.frame * 4);
                            CacheClearE(M.slot[j], M.frame * 4, CACRF_ClearD);
                            M.slot_seq[j] = (UWORD)(ultimo_seq + 1 + k);
                            M.slot_vuoto[j] = 1;
                            M.wr++;
                        }
                        if (mac_noto) chiedi_rima(s, &mac, (UWORD)(ultimo_seq + 1), diff);
                    }
                }
                ultimo_seq = seq; seq_noto = 1;
                if (M.wr - M.rd >= M.nslot) { pieni++; continue; } /* coda piena: il Mac corre troppo */
                {
                    UBYTE *dst = M.slot[M.wr % M.nslot];
                    CopyMem((APTR)dati, dst, frame * 4);
                    CacheClearE(dst, frame * 4, CACRF_ClearD);
                    M.slot_seq[M.wr % M.nslot] = seq;
                    M.slot_vuoto[M.wr % M.nslot] = 0;
                    M.wr++;                                      /* dopo la copia: l'interrupt lo vede pronto */
                }
            }
        }

        /* partenza: quando ci sono abbastanza blocchi */
        if (!M.avviato && M.wr - M.pr >= parti) {
            Disable();
            hw_blocco(M.slot[M.pr % M.nslot]);
            M.suona = -1; M.prossimo = (LONG)M.pr; M.pr++;
            M.avviato = 1;
            hw_avvia();
            Enable();
            PutStr("Suono partito.\n");
        }

        {
            unsigned long long t1 = tempo_ora();
            segna(1, t_giro, t1);
            if (mac_noto) {
                /* 0.10: con un Bridge che manda silenzi multipli, FILL radi; con uno vecchio come prima (a ogni giro) */
                ULONG fatti = M.suonati + M.silenzi, dopo = fatti - fill_fatti;
                ULONG ogni = ultimo_zitto ? 4 : 2;
                if (!mac_multi || !M.avviato || dopo >= ogni || (dopo >= 1 && M.wr - M.rd <= 3)
                    || t1 - t_fill >= (unsigned long long)tempo_hz() / 20) {
                    manda_fill(s, &mac, ultimo_seq, persi, pieni, recuperati); segna(2, t1, tempo_ora());
                    fill_fatti = fatti; t_fill = t1;
                }
            }
        }

        /* riga di stato ogni 5 secondi */
        {
            unsigned long long ora = tempo_ora();
            if (ora - t_stampa >= (unsigned long long)tempo_hz() * 5) {
                t_stampa = ora;
                Printf("pacchetti %ld  persi %ld (recuperati %ld)  vecchi %ld  pieni %ld  | suonati %ld  buchi %ld  | coda %ld\n",
                       (LONG)pacchetti, (LONG)persi, (LONG)recuperati, (LONG)vecchi, (LONG)pieni,
                       (LONG)M.suonati, (LONG)M.buchi, (LONG)(M.wr - M.rd));
            }
        }
    }

fine:
    if (M.canale >= 0 && M.avviato) { Disable(); hw_ferma(); Enable(); }
    togli_interrupt();
    if (M.canale >= 0) {
        unsigned long long dt = M.t_ultimo - M.t_primo;
        libera_canale(M.canale);
        Printf("\nFine. Pacchetti %ld, persi %ld, vecchi %ld, scartati %ld, coda piena %ld, ripartenze del Mac %ld\n",
               (LONG)pacchetti, (LONG)persi, (LONG)vecchi, (LONG)scartati, (LONG)pieni, (LONG)ripartenze);
        Printf("Blocchi suonati %ld, silenzi %ld, BUCHI (silenzi a suono partito) %ld, eventi %ld\n",
               (LONG)M.suonati, (LONG)M.silenzi, (LONG)M.buchi, (LONG)M.eventi);
        if (M.ev_misurati > 10 && dt > 0) {
            unsigned long long hz100 = (unsigned long long)(M.ev_misurati - 1) * M.frame * tempo_hz() * 100ULL / dt;
            Printf("Frequenza misurata con l'E-clock: %ld.%02ld Hz (E-clock %ld Hz, %ld blocchi)\n",
                   (LONG)(hz100 / 100), (LONG)(hz100 % 100), (LONG)tempo_hz(), (LONG)(M.ev_misurati - 1));
        }
    }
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
