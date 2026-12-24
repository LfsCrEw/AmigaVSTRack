/* VSTKeys - tastiera per provare i suoni dell'Amiga VST Rack (0.1, 08.12.2026) - SkIzZoLFs / LfsCrew
 *
 * Programma a parte: si apre dal tasto TASTIERA del rack (o da solo) e vive per conto suo.
 * - finestra ridimensionabile: piu' larga = piu' ottave (fino alla nota 127), piu' alta = tasti piu' larghi;
 * - mouse sui tasti (tenendo premuto si scivola da un tasto all'altro);
 * - tastiera dell'Amiga come pianoforte, accordi compresi:
 *     fila Z X C V B N M , . /  = tasti bianchi, fila A S D ... = neri (ottava bassa)
 *     fila Q W E R T Y U I O P  = bianchi, fila 1 2 3 ... = neri (ottava sopra)
 *   frecce sinistra/destra = ottava, su/giu' = velocity, Spazio = sustain, Esc = FERMA TUTTO,
 *   - e + del tastierino = canale;
 * - canale MIDI 1-16, ottava, velocity, sustain, FERMA TUTTO;
 * - USCITA, a scelta (regola dell'utente: tutte e due le strade):
 *     Rack = diretta al rack (porta "VSTRack.tastiera", non serve camd.library);
 *     CAMD = un'uscita MIDI vera (scelta fra quelle di camd: altri programmi, synth esterni, anche "VSTRack").
 * Una sola copia: se VSTKeys e' gia' aperto, Ctrl-F lo porta davanti (lo fa anche il rack).
 * Impostazioni in ENV:VSTKeys.prefs (e ENVARC:).
 */
#define __ASM__
#define __REG__(r, t) t
#define __CLIB_PROTOTYPE(x) x
#define __STDARGS__
#include <exec/exec.h>
#include <exec/ports.h>
#include <dos/dos.h>
#include <intuition/intuition.h>
#include <graphics/gfx.h>
#include <devices/inputevent.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <midi/camd.h>
#include <midi/mididefs.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define VERSIONE "0.3"
static const char versione[] = "$VER: VSTKeys " VERSIONE " (23.12.2026) tastiera dell'Amiga VST Rack - SkIzZoLFs / LfsCrew";

/* 0.7 / 0.2 (08/12/2026): se il rack ha il suo schermo pubblico "AMIGAVSTRACK" la finestra va li', altrimenti sul Workbench */
static struct Screen *schermo_rack(void)
{
    struct Screen *s = LockPubScreen((STRPTR)"AMIGAVSTRACK");
    return s ? s : LockPubScreen(NULL);
}

/* camd.library: solo le funzioni che servono (offset da camd_lib.fd, come in VSTRack) */
struct Library *CamdBase = NULL;
APTR __LockCAMD(__reg("a6") struct Library *b, __reg("d0") ULONG t) = "\tjsr\t-30(a6)";
void __UnlockCAMD(__reg("a6") struct Library *b, __reg("a0") APTR l) = "\tjsr\t-36(a6)";
struct MidiNode *__CreateMidiA(__reg("a6") struct Library *b, __reg("a0") struct TagItem *t) = "\tjsr\t-42(a6)";
void __DeleteMidi(__reg("a6") struct Library *b, __reg("a0") struct MidiNode *mi) = "\tjsr\t-48(a6)";
struct MidiLink *__AddMidiLinkA(__reg("a6") struct Library *b, __reg("a0") struct MidiNode *mi, __reg("d0") LONG tipo,
                                __reg("a1") struct TagItem *t) = "\tjsr\t-84(a6)";
void __RemoveMidiLink(__reg("a6") struct Library *b, __reg("a0") struct MidiLink *ml) = "\tjsr\t-90(a6)";
struct MidiCluster *__NextCluster(__reg("a6") struct Library *b, __reg("a0") struct MidiCluster *mc) = "\tjsr\t-126(a6)";
void __PutMidi(__reg("a6") struct Library *b, __reg("a0") struct MidiLink *ml, __reg("d0") LONG m) = "\tjsr\t-138(a6)";

/* ---------------- impostazioni ---------------- */
static int canale = 1, ottava = 3, vel = 100, uscita = 0;    /* uscita: 0 Rack, 1 CAMD */
static char cluster_scelto[64] = "";
static LONG win_x = -1, win_y = -1, win_w = 700, win_h = 150;
static int sustain = 0;

/* ---------------- finestra e colori ---------------- */
static struct Window *win = NULL;
static struct Screen *scr = NULL;
static struct RastPort *rp;
enum { C_FONDO, C_BARRA, C_BIANCO, C_BIANCO_GIU, C_NERO, C_NERO_GIU, C_BORDO, C_TESTO, C_AMBRA, C_ROSSO, C_TASTO, N_COL };
static const ULONG rgb[N_COL] = {0x1B1C1F, 0x2B2D31, 0xF2F2EE, 0xF0B040, 0x141414, 0xD08020, 0x555860, 0xE0E0E0,
                                 0xF0B040, 0xE04848, 0x3C3F45};
static LONG penna[N_COL];
static int penne_prese = 0;

/* ---------------- MIDI in uscita ---------------- */
#define PORTA_TASTIERA "VSTRack.tastiera"
struct MsgTasti { struct Message m; UBYTE n; UBYTE b[3 * 20]; };
static struct MidiNode *mnodo = NULL;
static struct MidiLink *mlink = NULL;
#define CLUSTER_MAX 24
static char cluster[CLUSTER_MAX][64];
static int n_cluster = 0;
static char stato[80] = "";
static int rack_c_e = -1;                    /* ultimo esito della ricerca della porta del rack (per il testo) */

static UBYTE coda[3 * 20];
static int n_coda = 0;

static void manda_rack(void)
{
    struct MsgPort *p;
    struct MsgTasti *m;
    int ok = 0;
    if (!n_coda) return;
    if ((m = AllocMem(sizeof(*m), MEMF_PUBLIC | MEMF_CLEAR))) {
        m->m.mn_Length = sizeof(*m);
        m->m.mn_ReplyPort = NULL;                /* senza risposta: lo libera il rack */
        m->n = (UBYTE)n_coda;
        memcpy(m->b, coda, n_coda);
        Forbid();
        if ((p = FindPort((STRPTR)PORTA_TASTIERA))) { PutMsg(p, &m->m); ok = 1; }
        Permit();
        if (!ok) FreeMem(m, sizeof(*m));
    }
    if (ok != rack_c_e) { rack_c_e = ok; strcpy(stato, ok ? "" : "il rack non e' aperto"); }
}

static void svuota(void)
{
    int i;
    if (uscita == 0) manda_rack();
    else if (mlink && CamdBase)
        for (i = 0; i + 2 < n_coda; i += 3)
            __PutMidi(CamdBase, mlink, ((LONG)coda[i] << 24) | ((LONG)coda[i + 1] << 16) | ((LONG)coda[i + 2] << 8));
    n_coda = 0;
}

static void midi3(int st, int d1, int d2)
{
    if (n_coda + 3 > (int)sizeof(coda)) svuota();
    coda[n_coda++] = (UBYTE)st; coda[n_coda++] = (UBYTE)(d1 & 127); coda[n_coda++] = (UBYTE)(d2 & 127);
}

static int minuscola(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int confronta(const char *a, const char *b, int n)       /* come strnicmp (n < 0 = tutta la stringa) */
{
    for (; n != 0; a++, b++, n--) {
        int d = minuscola((UBYTE)*a) - minuscola((UBYTE)*b);
        if (d || !*a) return d;
    }
    return 0;
}

static void elenca_cluster(void)
{
    struct MidiCluster *mc;
    APTR lock;
    int i, j;
    char t[64];
    n_cluster = 0;
    if (!CamdBase) return;
    lock = __LockCAMD(CamdBase, CD_Linkages);
    for (mc = __NextCluster(CamdBase, NULL); mc && n_cluster < CLUSTER_MAX; mc = __NextCluster(CamdBase, mc)) {
        if (!mc->mcl_Node.ln_Name || !mc->mcl_Node.ln_Name[0]) continue;
        strncpy(cluster[n_cluster], mc->mcl_Node.ln_Name, 63); cluster[n_cluster][63] = 0;
        n_cluster++;
    }
    __UnlockCAMD(CamdBase, lock);
    for (i = 0; i < n_cluster; i++)
        for (j = i + 1; j < n_cluster; j++)
            if (confronta(cluster[j], cluster[i], -1) < 0) { strcpy(t, cluster[i]); strcpy(cluster[i], cluster[j]); strcpy(cluster[j], t); }
}

static void chiudi_camd(void)
{
    if (mlink) { __RemoveMidiLink(CamdBase, mlink); mlink = NULL; }
    if (mnodo) { __DeleteMidi(CamdBase, mnodo); mnodo = NULL; }
    if (CamdBase) { CloseLibrary(CamdBase); CamdBase = NULL; }
}

static void collega_camd(void)
{
    struct TagItem t[3];
    if (mlink) { __RemoveMidiLink(CamdBase, mlink); mlink = NULL; }
    if (!CamdBase && !(CamdBase = OpenLibrary("camd.library", 0))) { strcpy(stato, "manca camd.library"); return; }
    if (!mnodo) {
        t[0].ti_Tag = MIDI_Name; t[0].ti_Data = (ULONG)"VSTKeys";
        t[1].ti_Tag = TAG_DONE;
        if (!(mnodo = __CreateMidiA(CamdBase, t))) { strcpy(stato, "CAMD non apre il nodo"); return; }
    }
    elenca_cluster();
    if (!cluster_scelto[0]) {                    /* di serie: la prima uscita vera (out.0...), se no la prima */
        int i;
        for (i = 0; i < n_cluster; i++) if (!confronta(cluster[i], "out", 3)) break;
        if (i < n_cluster) strcpy(cluster_scelto, cluster[i]);
        else if (n_cluster) strcpy(cluster_scelto, cluster[0]);
        else { strcpy(stato, "CAMD: nessuna uscita"); return; }
    }
    t[0].ti_Tag = MLINK_Location; t[0].ti_Data = (ULONG)cluster_scelto;
    t[1].ti_Tag = MLINK_Comment;  t[1].ti_Data = (ULONG)"VSTKeys";
    t[2].ti_Tag = TAG_DONE;
    mlink = __AddMidiLinkA(CamdBase, mnodo, MLTYPE_Sender, t);
    strcpy(stato, mlink ? "" : "CAMD: uscita non si apre");
}

/* ---------------- note tenute ---------------- */
/* conteggio per (canale, nota): mouse e tasti possono tenere la stessa nota; si spegne quando nessuno la tiene */
static UBYTE tenute[16][128];
static int nota_mouse = -1, can_mouse = 0;
static int tasto_nota[128], tasto_can[128];     /* rawkey -> nota suonata (-1 nessuna), col canale di quel momento */

static void accendi(int c, int n)
{
    if (n < 0 || n > 127) return;
    if (tenute[c][n] < 255) tenute[c][n]++;
    midi3(MS_NoteOn | c, n, vel);
}

static void spegni(int c, int n)
{
    if (n < 0 || n > 127 || !tenute[c][n]) return;
    if (--tenute[c][n] == 0) midi3(MS_NoteOff | c, n, 0);
}

/* ---------------- disegno ---------------- */
static int barra_h, x0_tasti, wk, n_bianchi, y_tasti, h_tasti, h_neri, w_nero;
static const int bianco_semit[7] = {0, 2, 4, 5, 7, 9, 11};
static int prima_nota(void) { return 12 * (ottava + 1); }      /* ottava 3 = C3 = nota 48 (C4 = 60) */
static int nota_bianco(int i) { return prima_nota() + 12 * (i / 7) + bianco_semit[i % 7]; }
static int iw(void) { return win->Width - win->BorderLeft - win->BorderRight; }
static int ih(void) { return win->Height - win->BorderTop - win->BorderBottom; }

static void colore(int c) { SetAPen(rp, penna[c]); }
static void box(int x, int y, int w, int h, int c)
{
    if (w <= 0 || h <= 0) return;
    colore(c); RectFill(rp, win->BorderLeft + x, win->BorderTop + y, win->BorderLeft + x + w - 1, win->BorderTop + y + h - 1);
}
static void testo(int x, int y, int c, const char *t)
{
    colore(c); Move(rp, win->BorderLeft + x, win->BorderTop + y + rp->TxBaseline); Text(rp, (STRPTR)t, strlen(t));
}
static int largo(const char *t) { return TextLength(rp, (STRPTR)t, strlen(t)); }
/* 0.3 (utente 23/12/2026: "professionale e leggerissima"): il bordo come 4 righe, non un rettangolo pieno sotto quello
 * chiaro (che per un attimo faceva vedere il tasto tutto nero) */
static void cornice(int x, int y, int w, int h, int c)
{
    box(x, y, w, 1, c); box(x, y + h - 1, w, 1, c); box(x, y, 1, h, c); box(x + w - 1, y, 1, h, c);
}

static void misure(void)
{
    barra_h = rp->TxHeight + 12;
    y_tasti = barra_h + 2;
    h_tasti = ih() - y_tasti - 2;
    if (h_tasti < 20) h_tasti = 20;
    /* 0.2 (l'utente 08/12/2026): (1) finestra alta = tasti lunghi e stretti, "stirati": il bianco resta al massimo 5,5
     * volte piu' lungo che largo (come un pianoforte vero), quindi piu' alta = tasti piu' larghi, non piu' lunghi.
     * (2) finestra larghissima = tasti oltre la nota 127 (Sol 9) che non suonano: si disegnano solo i tasti che esistono
     * nel MIDI, e se avanza spazio i tasti si allargano. Neri: 56% della lunghezza, 58% della larghezza. */
    {
        int max_b = 0, wmin = h_tasti * 10 / 55;
        while (max_b < 80 && nota_bianco(max_b) <= 127) max_b++;
        if (max_b < 1) max_b = 1;
        if (wmin < 18) wmin = 18;
        n_bianchi = (iw() - 4) / wmin;
        if (n_bianchi < 7) n_bianchi = 7;
        if (n_bianchi > max_b) n_bianchi = max_b;
    }
    wk = (iw() - 4) / n_bianchi;
    if (wk < 8) wk = 8;
    x0_tasti = (iw() - wk * n_bianchi) / 2;
    if (x0_tasti < 0) x0_tasti = 0;
    h_neri = h_tasti * 56 / 100;
    w_nero = wk * 58 / 100;
}

static int ha_nero(int i) { int k = i % 7; return k != 2 && k != 6; }      /* dopo Mi e Si niente nero */

static int giu_nota(int n)
{
    int c;
    if (n < 0 || n > 127) return 0;
    for (c = 0; c < 16; c++) if (tenute[c][n]) return 1;
    return 0;
}

static void disegna_bianco(int i)
{
    int x = x0_tasti + i * wk, n = nota_bianco(i);
    box(x, y_tasti, 1, h_tasti, C_BORDO); box(x + wk - 1, y_tasti, 1, h_tasti, C_BORDO); box(x, y_tasti + h_tasti - 1, wk, 1, C_BORDO);
    box(x + 1, y_tasti, wk - 2, h_tasti - 1, giu_nota(n) ? C_BIANCO_GIU : C_BIANCO);
    if (n % 12 == 0 && wk >= 12) {               /* il Do con il suo nome, in basso */
        char t[8];
        sprintf(t, "C%d", n / 12 - 1);
        if (largo(t) < wk - 2) testo(x + (wk - largo(t)) / 2, y_tasti + h_tasti - rp->TxHeight - 4, C_BORDO, t);
    }
}

static void disegna_nero(int i)
{
    int x = x0_tasti + (i + 1) * wk - w_nero / 2, n = nota_bianco(i) + 1;
    box(x, y_tasti, w_nero, h_neri, giu_nota(n) ? C_NERO_GIU : C_NERO);
}

/* una nota cambiata: si rifa' il suo bianco (con i neri vicini sopra) o il suo nero */
static void disegna_nota(int n)
{
    int i;
    if (!win) return;
    for (i = 0; i < n_bianchi; i++) {
        int b = nota_bianco(i);
        if (b == n) break;                                       /* un bianco */
        if (b + 1 == n && ha_nero(i)) {                          /* un nero */
            if (i < n_bianchi - 1) disegna_nero(i);
            return;
        }
    }
    if (i >= n_bianchi) return;                                  /* fuori dai tasti visibili */
    disegna_bianco(i);
    if (i > 0 && ha_nero(i - 1)) disegna_nero(i - 1);
    if (i < n_bianchi - 1 && ha_nero(i)) disegna_nero(i);
}

/* ---- barra dei comandi ---- */
enum { Z_CAN = 1, Z_OTT, Z_VEL, Z_USC, Z_CLU, Z_SUS, Z_FERMA };
struct Zona { int x, w, tipo; };
static struct Zona zona[8];
static int n_zone = 0;

/* 0.3: il testo di un comando, e la sua larghezza FISSA (quella del valore piu' lungo): cambiando valore il tasto non
 * si allarga e non spinge gli altri, quindi si ridisegna lui solo */
static int comando_testo(int tipo, char *s)          /* torna 1 se acceso (ambra) */
{
    switch (tipo) {
    case Z_CAN:   sprintf(s, "<  CANALE %d  >", canale); break;
    case Z_OTT:   sprintf(s, "<  OTTAVA %d  >", ottava); break;
    case Z_VEL:   sprintf(s, "<  VEL %d  >", vel); break;
    case Z_USC:   strcpy(s, uscita ? "USCITA CAMD" : "USCITA Rack"); break;
    case Z_CLU:   sprintf(s, "<  %.60s  >", cluster_scelto[0] ? cluster_scelto : "(nessuna)"); break;
    case Z_SUS:   strcpy(s, "SUSTAIN"); return sustain;
    default:      strcpy(s, "FERMA TUTTO"); break;
    }
    return 0;
}
static int comando_largo(int tipo)
{
    char s[100];
    int a, b;
    switch (tipo) {
    case Z_CAN: return largo("<  CANALE 16  >") + 14;
    case Z_OTT: return largo("<  OTTAVA 8  >") + 14;
    case Z_VEL: return largo("<  VEL 127  >") + 14;
    case Z_USC: a = largo("USCITA CAMD"); b = largo("USCITA Rack"); return (a > b ? a : b) + 14;
    }
    comando_testo(tipo, s);
    return largo(s) + 14;
}
static void comando_disegna(int x, int w, int tipo)
{
    char s[100];
    int acceso = comando_testo(tipo, s);
    cornice(x, 4, w, barra_h - 8, C_BORDO);
    box(x + 1, 5, w - 2, barra_h - 10, acceso ? C_AMBRA : C_TASTO);
    testo(x + (w - largo(s)) / 2, 4 + (barra_h - 8 - rp->TxHeight) / 2, acceso ? C_NERO : C_TESTO, s);
}
static void comando(int *x, int tipo)
{
    int w = comando_largo(tipo);
    if (*x + w > iw() - 4) return;               /* non ci sta: la finestra e' stretta */
    comando_disegna(*x, w, tipo);
    zona[n_zone].x = *x; zona[n_zone].w = w; zona[n_zone].tipo = tipo; n_zone++;
    *x += w + 6;
}
static int x_stato = 4;                          /* dove comincia la scritta di stato, dopo i comandi */
static void ridisegna_comando(int tipo)          /* 0.3: solo quel tasto */
{
    int i;
    SetDrMd(rp, JAM1);
    for (i = 0; i < n_zone; i++) if (zona[i].tipo == tipo) comando_disegna(zona[i].x, zona[i].w, tipo);
}
static void ridisegna_stato(void)                /* 0.3: solo la scritta in fondo alla barra */
{
    SetDrMd(rp, JAM1);
    box(x_stato, 0, iw() - x_stato, barra_h, C_BARRA);
    if (stato[0] && x_stato + largo(stato) < iw() - 4) testo(x_stato + 4, (barra_h - rp->TxHeight) / 2, C_ROSSO, stato);
}

static void disegna_barra(void)
{
    int x = 4;
    n_zone = 0;
    SetDrMd(rp, JAM1);
    box(0, 0, iw(), barra_h, C_BARRA);
    comando(&x, Z_CAN);
    comando(&x, Z_OTT);
    comando(&x, Z_VEL);
    comando(&x, Z_USC);
    if (uscita) comando(&x, Z_CLU);
    comando(&x, Z_SUS);
    comando(&x, Z_FERMA);
    x_stato = x;
    if (stato[0] && x + largo(stato) < iw() - 4) testo(x + 4, (barra_h - rp->TxHeight) / 2, C_ROSSO, stato);
}

static void disegna_tutto(void)
{
    int i;
    if (!win) return;
    misure();
    box(0, 0, iw(), ih(), C_FONDO);
    disegna_barra();
    for (i = 0; i < n_bianchi; i++) disegna_bianco(i);
    for (i = 0; i < n_bianchi - 1; i++) if (ha_nero(i)) disegna_nero(i);   /* (come tasti_tutti, dopo il fondo) */
}

/* 0.3: tutti i tasti dipinti sopra se stessi (niente fondo cancellato prima): nessun lampeggio */
static void tasti_tutti(void)
{
    int i;
    for (i = 0; i < n_bianchi; i++) disegna_bianco(i);
    for (i = 0; i < n_bianchi - 1; i++) if (ha_nero(i)) disegna_nero(i);
}
static void cambia(int tipo, int dove);
/* 0.3: cambio d'ottava: se i tasti restano gli stessi (quasi sempre) si rifanno solo loro e il comando OTTAVA */
static void cambia_ottava(int d)
{
    int nb = n_bianchi, w = wk, x0 = x0_tasti;
    cambia(Z_OTT, d);
    misure();
    if (nb == n_bianchi && w == wk && x0 == x0_tasti) { ridisegna_comando(Z_OTT); tasti_tutti(); }
    else disegna_tutto();
}

/* x, y (dentro la finestra) -> nota, o -1 */
static int nota_in(int x, int y)
{
    int i;
    if (y < y_tasti || y >= y_tasti + h_tasti || x < x0_tasti || x >= x0_tasti + wk * n_bianchi) return -1;
    i = (x - x0_tasti) / wk;
    if (y < y_tasti + h_neri) {                  /* prima i neri, che stanno sopra */
        int xr = (x - x0_tasti) - i * wk;
        if (xr >= wk - w_nero / 2 && i < n_bianchi - 1 && ha_nero(i)) return nota_bianco(i) + 1;
        if (xr < w_nero - w_nero / 2 && i > 0 && ha_nero(i - 1)) return nota_bianco(i - 1) + 1;
    }
    return nota_bianco(i);
}

/* ---------------- tastiera dell'Amiga come pianoforte (per posizione, vale con ogni keymap) ---------------- */
static int semitono_tasto(int rk)
{
    switch (rk) {
    /* ottava bassa: Z S X D C V G B H N J M , L . ; / */
    case 0x31: return 0;  case 0x21: return 1;  case 0x32: return 2;  case 0x22: return 3;  case 0x33: return 4;
    case 0x34: return 5;  case 0x24: return 6;  case 0x35: return 7;  case 0x25: return 8;  case 0x36: return 9;
    case 0x26: return 10; case 0x37: return 11; case 0x38: return 12; case 0x28: return 13; case 0x39: return 14;
    case 0x29: return 15; case 0x3A: return 16;
    /* ottava sopra: Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P */
    case 0x10: return 12; case 0x02: return 13; case 0x11: return 14; case 0x03: return 15; case 0x12: return 16;
    case 0x13: return 17; case 0x05: return 18; case 0x14: return 19; case 0x06: return 20; case 0x15: return 21;
    case 0x07: return 22; case 0x16: return 23; case 0x17: return 24; case 0x09: return 25; case 0x18: return 26;
    case 0x0A: return 27; case 0x19: return 28;
    }
    return -1;
}

/* ---------------- comandi ---------------- */
static void ferma_tutto(void)
{
    int c, n;
    for (c = 0; c < 16; c++)
        for (n = 0; n < 128; n++)
            if (tenute[c][n]) { tenute[c][n] = 0; midi3(MS_NoteOff | c, n, 0); }
    for (n = 0; n < 128; n++) tasto_nota[n] = -1;
    nota_mouse = -1;
    for (c = 0; c < 16; c++) { midi3(MS_Ctrl | c, MC_Sustain, 0); midi3(MS_Ctrl | c, 0x7B, 0); svuota(); }   /* All Notes Off */
    sustain = 0;
}

static void metti_sustain(int on)
{
    if (on == sustain) return;
    sustain = on;
    midi3(MS_Ctrl | (canale - 1), MC_Sustain, on ? 127 : 0);
}

static void cambia(int tipo, int dove)        /* dove: -1 sinistra/meno, +1 destra/piu' */
{
    switch (tipo) {
    case Z_CAN: canale += dove; if (canale < 1) canale = 16; if (canale > 16) canale = 1; break;
    case Z_OTT: ottava += dove; if (ottava < 0) ottava = 0; if (ottava > 8) ottava = 8; break;
    case Z_VEL: vel += dove * 8; if (vel < 1) vel = 1; if (vel > 127) vel = 127; break;
    case Z_USC:
        ferma_tutto(); svuota();
        uscita = !uscita;
        stato[0] = 0; rack_c_e = -1;
        if (uscita) collega_camd(); else chiudi_camd();
        break;
    case Z_CLU:
        if (!CamdBase) break;
        elenca_cluster();
        if (n_cluster) {
            int i;
            for (i = 0; i < n_cluster; i++) if (!strcmp(cluster[i], cluster_scelto)) break;
            i = i >= n_cluster ? 0 : (i + dove + n_cluster) % n_cluster;
            ferma_tutto(); svuota();
            strcpy(cluster_scelto, cluster[i]);
            collega_camd();
        }
        break;
    case Z_SUS: metti_sustain(!sustain); break;
    case Z_FERMA: ferma_tutto(); break;
    }
}

/* ---------------- impostazioni ---------------- */
static void leggi_prefs(void)
{
    char b[400], *r;
    BPTR f = Open("ENV:VSTKeys.prefs", MODE_OLDFILE);
    LONG n;
    if (!f) return;
    n = Read(f, b, sizeof(b) - 1);
    Close(f);
    if (n <= 0) return;
    b[n] = 0;
    for (r = strtok(b, "\n"); r; r = strtok(NULL, "\n")) {
        char *v = strchr(r, '=');
        if (!v) continue;
        *v++ = 0;
        if (!strcmp(r, "CANALE")) canale = atoi(v);
        else if (!strcmp(r, "OTTAVA")) ottava = atoi(v);
        else if (!strcmp(r, "VEL")) vel = atoi(v);
        else if (!strcmp(r, "USCITA")) uscita = !strcmp(v, "CAMD");
        else if (!strcmp(r, "CAMD")) { strncpy(cluster_scelto, v, 63); cluster_scelto[63] = 0; }
        else if (!strcmp(r, "X")) win_x = atoi(v);
        else if (!strcmp(r, "Y")) win_y = atoi(v);
        else if (!strcmp(r, "W")) win_w = atoi(v);
        else if (!strcmp(r, "H")) win_h = atoi(v);
    }
    if (canale < 1 || canale > 16) canale = 1;
    if (ottava < 0 || ottava > 8) ottava = 3;
    if (vel < 1 || vel > 127) vel = 100;
}

static void salva_prefs(void)
{
    static const char *dove[2] = {"ENV:VSTKeys.prefs", "ENVARC:VSTKeys.prefs"};
    char b[400];
    int i;
    if (win) { win_x = win->LeftEdge; win_y = win->TopEdge; win_w = win->Width; win_h = win->Height; }
    sprintf(b, "CANALE=%d\nOTTAVA=%d\nVEL=%d\nUSCITA=%s\nCAMD=%s\nX=%ld\nY=%ld\nW=%ld\nH=%ld\n",
            canale, ottava, vel, uscita ? "CAMD" : "RACK", cluster_scelto, win_x, win_y, win_w, win_h);
    for (i = 0; i < 2; i++) {
        BPTR f = Open((STRPTR)dove[i], MODE_NEWFILE);
        if (f) { Write(f, b, strlen(b)); Close(f); }
    }
}

/* ---------------- avvio ---------------- */
int main(void)
{
    struct MsgPort *unica = NULL, *c;
    int fine = 0, i, mouse_giu = 0;
    (void)versione;

    /* una sola copia: se c'e' gia', la si porta davanti e si esce */
    Forbid();
    if ((c = FindPort((STRPTR)"VSTKeys")) && c->mp_SigTask) Signal((struct Task *)c->mp_SigTask, SIGBREAKF_CTRL_F);
    Permit();
    if (c) return 0;
    SetTaskPri(FindTask(NULL), 0);      /* lanciato dal rack ne erediterebbe la priorita' (12): e' una finestra, sta a 0 */
    if ((unica = CreateMsgPort())) {
        unica->mp_Node.ln_Name = (char *)"VSTKeys"; unica->mp_Node.ln_Pri = -127;
        AddPort(unica);
    }
    for (i = 0; i < 128; i++) tasto_nota[i] = -1;
    leggi_prefs();

    if (!(scr = schermo_rack())) goto fine;
    for (i = 0; i < N_COL; i++) {
        ULONG r = (rgb[i] >> 16) & 255, g = (rgb[i] >> 8) & 255, b = rgb[i] & 255;
        penna[i] = ObtainBestPen(scr->ViewPort.ColorMap, r * 0x01010101, g * 0x01010101, b * 0x01010101,
                                 OBP_Precision, PRECISION_GUI, TAG_DONE);
    }
    penne_prese = 1;
    if (win_w < 300) win_w = 300;
    if (win_h < 90) win_h = 90;
    win = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr,
        win_x >= 0 ? WA_Left : TAG_IGNORE, win_x,
        win_y >= 0 ? WA_Top : TAG_IGNORE, win_y,
        WA_Width, win_w, WA_Height, win_h,
        WA_MinWidth, 300, WA_MinHeight, 90, WA_MaxWidth, -1, WA_MaxHeight, -1,
        WA_Title, (ULONG)"VSTKeys - frecce: ottava e velocity, Spazio: sustain, Esc: ferma tutto",
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_SizeGadget, TRUE, WA_SizeBBottom, TRUE,
        WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_SimpleRefresh, TRUE, WA_ReportMouse, TRUE, WA_AutoAdjust, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_RAWKEY | IDCMP_REFRESHWINDOW |
                  IDCMP_NEWSIZE | IDCMP_INACTIVEWINDOW,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    if (!win) goto fine;
    rp = win->RPort;
    if (uscita) collega_camd();
    disegna_tutto();

    while (!fine) {
        struct IntuiMessage *im;
        ULONG s = Wait((1UL << win->UserPort->mp_SigBit) | SIGBREAKF_CTRL_C | SIGBREAKF_CTRL_F);
        if (s & SIGBREAKF_CTRL_C) fine = 1;
        if (s & SIGBREAKF_CTRL_F) { WindowToFront(win); ActivateWindow(win); }
        while ((im = (struct IntuiMessage *)GetMsg(win->UserPort))) {
            ULONG cl = im->Class;
            UWORD code = im->Code, qual = im->Qualifier;
            int x = im->MouseX - win->BorderLeft, y = im->MouseY - win->BorderTop;
            ReplyMsg((struct Message *)im);
            if (cl == IDCMP_CLOSEWINDOW) fine = 1;
            else if (cl == IDCMP_NEWSIZE) disegna_tutto();
            else if (cl == IDCMP_REFRESHWINDOW) { BeginRefresh(win); EndRefresh(win, TRUE); disegna_tutto(); }
            else if (cl == IDCMP_INACTIVEWINDOW) {   /* i tasti lasciati altrove non arrivano: si spegne cio' che si tiene */
                for (i = 0; i < 128; i++) if (tasto_nota[i] >= 0) { int n = tasto_nota[i]; spegni(tasto_can[i], n); tasto_nota[i] = -1; disegna_nota(n); }
                if (nota_mouse >= 0) { int n = nota_mouse; spegni(can_mouse, n); nota_mouse = -1; disegna_nota(n); }
                mouse_giu = 0;
            }
            else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
                if (y < barra_h) {
                    for (i = 0; i < n_zone; i++)
                        if (x >= zona[i].x && x < zona[i].x + zona[i].w) {
                            int tp = zona[i].tipo, d = x < zona[i].x + zona[i].w / 2 ? -1 : 1;
                            if (tp == Z_OTT) { cambia_ottava(d); break; }            /* 0.3: solo tasti e OTTAVA */
                            cambia(tp, d);
                            if (tp == Z_USC || tp == Z_CLU) disegna_barra();      /* cambia la fila dei comandi */
                            else if (tp == Z_FERMA) { tasti_tutti(); ridisegna_comando(Z_SUS); }
                            else ridisegna_comando(tp);                          /* 0.3: solo quel tasto */
                            if (tp == Z_USC) tasti_tutti();
                            break;
                        }
                } else {
                    int n = nota_in(x, y);
                    mouse_giu = 1;
                    if (n >= 0) { nota_mouse = n; can_mouse = canale - 1; accendi(can_mouse, n); disegna_nota(n); }
                }
            }
            else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTUP) {
                mouse_giu = 0;
                if (nota_mouse >= 0) { int n = nota_mouse; spegni(can_mouse, n); nota_mouse = -1; disegna_nota(n); }
            }
            else if (cl == IDCMP_MOUSEMOVE && mouse_giu) {      /* si scivola da un tasto all'altro */
                int n = nota_in(x, y);
                if (n != nota_mouse) {
                    if (nota_mouse >= 0) { int v = nota_mouse; spegni(can_mouse, v); nota_mouse = -1; disegna_nota(v); }
                    if (n >= 0) { nota_mouse = n; can_mouse = canale - 1; accendi(can_mouse, n); disegna_nota(n); }
                }
            }
            else if (cl == IDCMP_RAWKEY) {
                int rk = code & 0x7F, su = code & IECODE_UP_PREFIX;
                if (qual & IEQUALIFIER_REPEAT) continue;
                if (!su) {
                    int sem = semitono_tasto(rk);
                    if (sem >= 0) {
                        if (tasto_nota[rk] < 0) {
                            int n = prima_nota() + sem;
                            if (n <= 127) { tasto_nota[rk] = n; tasto_can[rk] = canale - 1; accendi(canale - 1, n); disegna_nota(n); }
                        }
                    }
                    else if (rk == 0x4F) cambia_ottava(-1);
                    else if (rk == 0x4E) cambia_ottava(1);
                    else if (rk == 0x4C) { cambia(Z_VEL, 1); ridisegna_comando(Z_VEL); }
                    else if (rk == 0x4D) { cambia(Z_VEL, -1); ridisegna_comando(Z_VEL); }
                    else if (rk == 0x4A) { cambia(Z_CAN, -1); ridisegna_comando(Z_CAN); }
                    else if (rk == 0x5E) { cambia(Z_CAN, 1); ridisegna_comando(Z_CAN); }
                    else if (rk == 0x40) { metti_sustain(1); ridisegna_comando(Z_SUS); }
                    else if (rk == 0x45) { ferma_tutto(); tasti_tutti(); ridisegna_comando(Z_SUS); }
                } else {
                    if (tasto_nota[rk] >= 0) { int n = tasto_nota[rk]; spegni(tasto_can[rk], n); tasto_nota[rk] = -1; disegna_nota(n); }
                    else if (rk == 0x40) { metti_sustain(0); ridisegna_comando(Z_SUS); }
                }
            }
        }
        {   int prima = rack_c_e;
            svuota();                             /* tutto quello che e' successo in questo giro, in un colpo */
            if (rack_c_e != prima) ridisegna_stato();          /* "il rack non e' aperto" compare o sparisce: solo la scritta */
        }
    }

fine:
    if (win) { ferma_tutto(); svuota(); salva_prefs(); }
    chiudi_camd();
    if (penne_prese) for (i = 0; i < N_COL; i++) if (penna[i] >= 0) ReleasePen(scr->ViewPort.ColorMap, penna[i]);
    if (win) CloseWindow(win);              /* lo schermo resta aperto finche' c'e' la finestra: penne prima */
    if (unica) {
        Forbid(); RemPort(unica); Permit();
        DeleteMsgPort(unica);
    }
    return 0;
}
