/* VSTRack - Amiga VST Rack (06/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Il RACK sull'Amiga: ogni slot e' un plugin che gira sul Mac (AudioGridderServer + servizio.py).
 *   - parla col servizio del Mac in TCP (porta 9003, protocollo scritto in Fase_A2/Mac/servizio.py)
 *   - ogni slot: nome, marca, formato, stato (LED), canale MIDI, canale Arne, volume, muto, tasto GUI, togli
 *   - slot vuoto: "+ CARICA" apre l'elenco degli strumenti del Mac (si scrive per cercare)
 *   - LED in alto: verde = collegato al servizio E AudioGridderServer acceso; rosso = manca qualcosa
 *   - per ogni canale Arne usato lancia da solo un RackA1 (PORTA=9100+canale CANALE=canale) e lo ferma quando
 *     nessuno slot lo usa piu' (RackA1 0.5 si chiama "RackA1 canale N"); GUI lancia RackFinestra se non c'e'
 *   - stesso canale Arne = plugin mescolati sul Mac; canali diversi = suoni separati (~188 KB/s di rete ciascuno)
 * Disegno: tutto in un buffer RGB24 (WritePixelArray, serve il Workbench RTG), il testo sopra con le penne.
 * Il disegno e' separato dalla logica: domani le skin (tooltype SKIN=) cambiano solo le funzioni disegna_*.
 *
 *   - SALVA / APRI: un progetto e' una cartella Nome.vstrack (rack.txt + stato di ogni plugin + Appunti.txt);
 *     APPUNTI apre il foglio delle note nell'editor (EDITOR=, di base Ed); aprendo un progetto con note, si aprono
 *
 *   - 0.27 (24/12/2026): MISURATORE DELLA CPU vera dell'Amiga (cpu.c): CPU % e LED nella testata, al posto dei crediti
 *     (ora nel titolo della finestra); i FERMI dell'Amiga (Forbid/Disable di un driver o di un programma) col nome
 *     del probabile colpevole vanno al Bridge, che li scrive nel registro accanto ai BUCHI (utente 24/12/2026).
 *   - 0.26 (23/12/2026): il CLOCK di OctaMED arriva anche senza cavo: OctaMED non lo mette nella coda seriale (lo scrive
 *     diretto nella porta), il lavoratore delle note si mette davanti al suo gestore TBE e conta i colpi (Preferenze:
 *     "Clock di OctaMED", spegnibile). REC: "PC" invece di "Mac" quando il Bridge e' quello per Windows.
 *     Volume di 1 in 1 (Shift = di 5) nel rack e nel MIXER; MIDI, ARNE e VOL si scrivono a mano cliccando sul numero;
 *     con l'uscita AHI sopra il canale c'e' scritto AHI (utente 23/12/2026).
 *     GUI LEGGERA in tutte le finestre (rack, MIXER, FX, REC; VSTKeys 0.3): un clic ridisegna SOLO il pezzo che cambia
 *     (riquadro del valore, tasto MUTE + LED, numero del BPM...), mai il modulo/la riga intera con tutte le scritte:
 *     niente piu' "rimbalzo" su MUTE, GUI e nomi (utente 23/12/2026: "professionale e leggerissima").
 *   - 0.25 (19/12/2026): scritta INTERNO / ESTERNO accanto al BPM: chi comanda il tempo. Fermato il clock resta il suo
 *     numero, finche' non si tocca il BPM o CLOCK qui. CAMD tutta nel lavoratore delle note (come AmigaPeyoteDAW): un
 *     driver MIDI lento non ferma la finestra, e disegno o Preferenze non ritardano note e clock. Senza OctaMED il
 *     lavoratore si sveglia 10 volte al secondo invece di 250 (misurato: 5 % di CPU a riposo).
 *   - 0.24 (19/12/2026): SEZIONE BPM sul pannello (barra del progetto): numero da scrivere (clic + Invio) o - / +, e il
 *     tasto CLOCK (giu' = si segue il clock se arriva). Verde = comanda il clock, e il numero e' il suo (Bridge 1.0x,
 *     "TEMR"). La posizione nel brano (F2) passa al Bridge: partenza da meta' e giri di loop giusti nei plugin.
 *   - 0.23 (19/12/2026): PIU' LEGGERO. I rettangoli si riempiono a righe (4 byte per volta) e non un punto alla volta;
 *     la finestra resta bloccata solo per la copia e il testo, non mentre si prepara l'immagine; le richieste di
 *     AmigaDOS si aprono sullo schermo del rack (pr_WindowPtr, dalle note di AmigaPeyoteDAW).
 *   - 0.22 (18/12/2026): TEMPO AI PLUGIN. Il clock MIDI (OctaMED "Send Sync", o un programma via CAMD come
 *     AmigaPeyoteDAW) passa al Bridge insieme a Start/Continua/Stop; nelle Preferenze il BPM del rack e la scelta
 *     "clock se arriva" / "sempre il BPM del rack". Prima i plugin non ricevevano nessun tempo e usavano 120.
 *   - 0.21 (13/12/2026): le righe del FX partono FX OFF (accese di serie appesantivano).
 *   - 0.20 (09/12/2026): il vecchio MIXER (righe con gli effetti) si chiama FX; MIXER nuovo = 8 fader legati al volume
 *     degli slot (fader.c); volume a passi di 5; due barre in basso (sopra tutti i tasti, sotto il nome del progetto);
 *     nel FX ingresso/uscita anche da una lista (clic sul valore).
 *   - 0.19 (08/12/2026): controllo di TUTTI i tasti per il lag (utente: "non scoprirli uno per volta"): MIXER INGRESSO/USCITA
 *     mandati dopo 0,6 s fermi; cambio di canali = solo il piede; effetto rimandato uguale = MIXER non ridisegnato;
 *     messaggio dello slot = solo il suo modulo. Il Bridge 1.0t tiene acceso 20 s un canale appena lasciato.
 *   - 0.18 (08/12/2026): schermo proprio "AMIGAVSTRACK" a scelta (Preferenze, menu, tooltype SCHERMO=PROPRIO/WB);
 *     libreria MIDI scritta a mano (stesse funzioni di camd.library); uscendo si chiudono anche VSTKeys e RackFinestra.
 * Uso: VSTRack [BRIDGE=indirizzo] [PORTA=n] [EDITOR=programma]      (MAC= vale ancora come BRIDGE=)
 */
#define __ASM__
#define __REG__(r, t) t
#define __CLIB_PROTOTYPE(x) x
#define __STDARGS__
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <exec/io.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfx.h>
#include <graphics/rastport.h>
#include <graphics/text.h>
#include <graphics/view.h>
#include <utility/tagitem.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <libraries/asl.h>
#include <proto/asl.h>
#include <workbench/startup.h>
#include <workbench/workbench.h>
#include <proto/icon.h>
#include <libraries/gadtools.h>
#include <proto/gadtools.h>
#include <devices/ahi.h>
#include <midi/camd.h>
#include <midi/mididefs.h>
#include <libraries/bsdsocket.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/filio.h>
#include <netinet/in.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define VERSIONE "0.27"
static const char versione[] = "$VER: VSTRack " VERSIONE " (24.12.2026) Amiga VST Rack - SkIzZoLFs / LfsCrew";
static const char titolo_rack[] = "Amiga VST Rack " VERSIONE " - SkIzZoLFs / LfsCrew";   /* 0.27: i crediti qui */

/* cybergraphics.library: solo quello che serve */
struct Library *CyberGfxBase = NULL;
ULONG __WritePixelArray(__reg("a6") struct Library *b, __reg("a0") APTR src, __reg("d0") UWORD sx, __reg("d1") UWORD sy,
                        __reg("d2") UWORD mod, __reg("a1") struct RastPort *rp, __reg("d3") UWORD dx, __reg("d4") UWORD dy,
                        __reg("d5") UWORD w, __reg("d6") UWORD h, __reg("d7") UBYTE fmt) = "\tjsr\t-126(a6)";
ULONG __GetCyberMapAttr(__reg("a6") struct Library *b, __reg("a0") struct BitMap *bm, __reg("d0") ULONG a) = "\tjsr\t-96(a6)";
#define RECTFMT_RGB           0
#define CYBRMATTR_ISCYBERGFX  0x80000008UL

#ifndef EWOULDBLOCK
#define EWOULDBLOCK 35
#endif
#ifndef EINPROGRESS
#define EINPROGRESS 36
#endif

struct Library *SocketBase = NULL;
struct Library *AslBase = NULL;
struct Library *IconBase = NULL;
struct Library *GadToolsBase = NULL;

/* camd.library (ingresso MIDI): solo le funzioni che servono, dagli offset di camd_lib.fd */
struct Library *CamdBase = NULL;
APTR __LockCAMD(__reg("a6") struct Library *b, __reg("d0") ULONG t) = "\tjsr\t-30(a6)";
void __UnlockCAMD(__reg("a6") struct Library *b, __reg("a0") APTR l) = "\tjsr\t-36(a6)";
struct MidiNode *__CreateMidiA(__reg("a6") struct Library *b, __reg("a0") struct TagItem *t) = "\tjsr\t-42(a6)";
void __DeleteMidi(__reg("a6") struct Library *b, __reg("a0") struct MidiNode *mi) = "\tjsr\t-48(a6)";
struct MidiLink *__AddMidiLinkA(__reg("a6") struct Library *b, __reg("a0") struct MidiNode *mi, __reg("d0") LONG tipo,
                                __reg("a1") struct TagItem *t) = "\tjsr\t-84(a6)";
void __RemoveMidiLink(__reg("a6") struct Library *b, __reg("a0") struct MidiLink *ml) = "\tjsr\t-90(a6)";
struct MidiCluster *__NextCluster(__reg("a6") struct Library *b, __reg("a0") struct MidiCluster *mc) = "\tjsr\t-126(a6)";
BOOL __GetMidi(__reg("a6") struct Library *b, __reg("a0") struct MidiNode *mi, __reg("a1") MidiMsg *m) = "\tjsr\t-144(a6)";
void __SkipSysEx(__reg("a6") struct Library *b, __reg("a0") struct MidiNode *mi) = "\tjsr\t-174(a6)";
extern struct WBStartup *_WBenchMsg;     /* dalla libreria di avvio di vbcc: != NULL se lanciato dal Workbench */
static int da_wb = 0;

/* ---------------- stato ---------------- */
#define SLOT_MAX   16                     /* strumenti: slot 0..15 */
#define EFF_BASE   16                     /* MIXER (Bridge 0.9): effetti negli slot 16..27 = 16 + riga*3 + posto */
#define RIGHE_MIX  4
#define POSTI_MIX  3
#define TOT        (EFF_BASE + RIGHE_MIX * POSTI_MIX)
#define EFF_MAX    6000                   /* effetti del Mac (sul Mac dell'utente ~3700) */
#define SLOT_VIS   8                     /* slot mostrati nella 0.1 */
#define PLUG_MAX   1500

struct Slot {
    UBYTE stato;                         /* 0 vuoto, 1 si carica, 2 pronto, 3 errore */
    UBYTE midi, arne, vol, muto;
    UWORD lat;
    char  nome[64], marca[48], formato[16], msg[100];
    char  id[104];                       /* id del plugin (detto dal Bridge): va nel progetto */
    UBYTE in_volo;                       /* IMPO mandati e non ancora confermati: i valori nuovi sono gia' sullo schermo */
};
struct Plug {
    char  id[100], nome[64], marca[40];
    UBYTE fmt;                           /* 0 VST3, 1 VST, 2 AU, 3 altro */
};

static struct Slot slot[TOT];            /* 0..15 strumenti del rack, 16..27 effetti del MIXER */
/* due elenchi: strumenti ("PLUG"/"PFIN") ed effetti ("EFFE"/"EFIN", chiesti con "ELEF" solo la prima volta);
 * plug / n_plug / elenco_pronto sono quello che la finestra dell'elenco mostra adesso (vista_elenco) */
static struct Plug *plug_s = NULL, *plug_e = NULL;
static LONG  n_s = 0, n_e = 0;
static int   pronto_s = 0, pronto_e = 0, chiesti_e = 0;
static struct Plug *plug = NULL;
static LONG  n_plug = 0;
static int   elenco_pronto = 0;
static int   e_eff = 0;                  /* la finestra dell'elenco sceglie un effetto del MIXER */
/* MIXER (mixer.c) e REGISTRA (registra.c), inclusi piu' sotto: quello che serve prima */
static int   reg_formato = 0;            /* 0 WAV, 1 AIFF */
static int   reg_dove = 0;               /* 0 Mac, 1 Amiga */
static char  reg_mac[256];               /* cartella del Mac ("" = Musica/AmigaVSTRack) */
static char  reg_amiga[256];             /* cartella dell'Amiga ("Dati:Registrazioni/"), deve essere condivisa col Mac */
static int   reg_stato = 0;              /* dal Bridge ("REGS"): 0 fermo, 1 registra, 2 errore, 3 copia sull'Amiga */
static ULONG reg_sec = 0;
static char  reg_testo[200];
static int   mix_rid;                    /* il MIXER va ridisegnato */
static UWORD cana = 0;                   /* "CANA" dal Bridge 0.9: canali Arne che il Mac manda (bit n = canale n) */
static int   cana_ok = 0;                /* arrivato almeno un "CANA" da questo Bridge */
static void mixer_regs(void);
static void mixer_cmac(void);
static void manda_mixer_tutto(void);
static void mixer_salva(BPTR h);
static int  mixer_riga_progetto(const char *linea);
static void mixer_di_serie(void);
static void apri_mixer(void);
static void apri_registra(void);
static void salva_prefs(void);
static void salva_prefs_zitto(void);

static void vista_elenco(void)
{
    plug = e_eff ? plug_e : plug_s; n_plug = e_eff ? n_e : n_s; elenco_pronto = e_eff ? pronto_e : pronto_s;
}

/* collegamento col servizio */
static ULONG ip_mac = 0;
static char  testo_mac[40];
static UWORD porta_regia = 9003;
static LONG  cs = -1;
static int   coll = 0;                   /* 0 staccato, 1 si collega, 2 collegato */
static int   ag_acceso = 0;
static ULONG t_serv = 0;                 /* secondi dell'ultimo "SERV" */
static char  ver_bridge[16], ver_ags[16];  /* versioni dette dal Bridge (per i LED della testata) */
static ULONG t_prova = 0;                /* ultimo tentativo di collegamento */
static UBYTE hdr[8];
static ULONG hdr_n, msg_len, msg_n;
static int   in_corpo = 0;
static UBYTE msg[70000];

/* programmi lanciati da noi */
static char  cartella[256];              /* dove sta VSTRack (li' anche RackA1 e RackFinestra) */
static UBYTE a1_nostro[16];              /* RackA1 lanciato da noi per quel canale Arne */
static ULONG a1_lanciato[16];            /* quando (secondi): non rilanciarlo subito */
static int   fin_nostra = 0;

/* progetto (SALVA / APRI / APPUNTI) */
static char  editor[200] = "Ed";
static char  dir_progetti[256];          /* dove si propone di salvare: <cartella>Progetti */
static char  progetto[256];              /* cartella del progetto aperto o salvato, "" = nessuno */
static char  avviso[120];                /* riga di avviso nel piede */
static ULONG t_avviso = 0;
static int   piede_rid = 0;              /* solo la riga in fondo da ridisegnare (avvisi): MAI tutto il rack per un avviso */
static int   avvisi_shell = 1;           /* di serie (08/12/2026, utente). prefs AVVISI=SHELL: gli avvisi in una finestrella a parte, il piede resta fermo */
static void  manda_avviso_shell(const char *t);
static void  avvisa(const char *t);
static BPTR  spez_fh[TOT];          /* file dello stato che sta arrivando dal Bridge */
static int   spez_attesi = 0, spez_errori = 0;

/* PREFERENZE (ENV:VSTRack.prefs e ENVARC:VSTRack.prefs, righe CHIAVE=valore). Ordine: di serie, poi il file,
 * poi i tooltype dell'icona o gli argomenti della Shell (vincono loro, come d'uso sull'Amiga). */
#define LIB_CAMD    0
#define LIB_NESSUNA 1
#define LIB_ALTRA   2                    /* 0.18: libreria scritta a mano (stesse funzioni di camd.library) */
static int   midi_lib = LIB_CAMD;
static char  midi_lib_nome[64] = "camd.library";   /* usata con LIB_ALTRA (MIDI_LIB_NOME= nelle prefs) */
static const char *nome_lib_midi(void) { return midi_lib == LIB_ALTRA && midi_lib_nome[0] ? midi_lib_nome : "camd.library"; }
/* Apre la libreria MIDI scelta. Una libreria scritta a mano deve avere le stesse funzioni di camd.library: si controlla
 * almeno che la sua tabella arrivi fino all'ultima che usiamo (-174), altrimenti si salterebbe nel vuoto. */
static struct Library *apri_lib_midi(int *corta)
{
    struct Library *b = OpenLibrary((STRPTR)nome_lib_midi(), 0);
    *corta = 0;
    if (b && b->lib_NegSize < 180) { CloseLibrary(b); b = NULL; *corta = 1; }
    return b;
}

/* 0.18 SCHERMO PROPRIO (richiesta dell'utente 08/12/2026, come AmiReactiVision): uno schermo pubblico "AMIGAVSTRACK"
 * uguale al Workbench (modo, colori, caratteri). Ci vanno TUTTE le finestre: rack, elenco, MIXER, Registra,
 * Preferenze, avvisi, e i programmi compagni VSTKeys e RackFinestra (cercano lo schermo per nome, se non c'e' usano
 * il Workbench). Si sceglie dalle Preferenze o dal menu e vale dal prossimo avvio. Di serie: Workbench. */
#define NOME_SCHERMO "AMIGAVSTRACK"
static int   schermo_proprio = 0;        /* scelta (prefs SCHERMO=PROPRIO/WB, tooltype SCHERMO=) */
static int   mio_schermo = 0;            /* 1 = lo schermo l'abbiamo aperto davvero noi */
static struct Screen *schermo_nostro = NULL;
static struct Screen *blocca_schermo(void)   /* lo schermo del rack (da sbloccare con UnlockPubScreen(NULL, scr)) */
{
    struct Screen *s = NULL;
    if (mio_schermo) s = LockPubScreen((STRPTR)NOME_SCHERMO);
    return s ? s : LockPubScreen(NULL);
}
static int   midi_seriale = 0;           /* 1 = "Attiva MED": le note di OctaMED vanno ai plugin */
static UBYTE *med_dati = NULL;          /* iv_Data del gestore MIDI di OctaMED (NULL = non trovato), vedi leggi_med */
static volatile int med_clock = 1;       /* 0.26: 1 = ci si aggancia alla porta seriale per il clock di OctaMED (senza cavo) */
static int   med_via = 0;                /* 0 = senza cavo (VSTRack legge la coda MIDI di OctaMED in memoria), 1 = dal cavo FTDI (Bridge) */
static int   uscita = 0;                 /* 0 = canali Arne (Vampire V4, un RackA1 per canale), 1 = AHI (un RackAHI, qualunque scheda) */
static ULONG ahi_modo = 0;               /* modo audio di AHI (0 = quello di serie di AHI) */
static ULONG ahi_freq = 48000;
/* RISERVA AUDIO = il ritardo dei plugin rispetto ai sample di OctaMED (l'utente 08/12/2026: e' il cuore, piu' corta
 * possibile). 0.18: anche ~21 e ~32 ms, e AUTOMATICA (parte da Corta; il Bridge la allunga di ~11 ms a ogni buco e la
 * riporta corta a brano fermo; "RISE" con il bit 0x80). Nelle prefs si salva il NOME, quindi l'ordine puo' cambiare. */
#define RIS_N 6
static int   riserva = 2;                /* indice: 0 minima, 1 cortissima, 2 corta, 3 media, 4 lunga, 5 automatica */
static const UBYTE riserva_blocchi[RIS_N] = {4, 6, 8, 12, 16, 0x80 | 8};   /* blocchi da 256 campioni a ~47931 Hz */
static const char *riserva_nome[RIS_N] = {"MINIMA", "CORTISSIMA", "CORTA", "MEDIA", "LUNGA", "AUTOMATICA"};
static int   bpm_rack = 120;              /* 0.22: tempo dei plugin quando non arriva il clock (o sempre, se tempo_solo_rack) */
static int   tempo_solo_rack = 0;        /* 0.22: 0 = il clock (OctaMED, DAW) se arriva, 1 = sempre bpm_rack */
static int   tempo_vivo = 0;             /* 0.24: dal Bridge 1.0x ("TEMR"): 1 = ai plugin va il tempo ESTERNO */
static int   tempo_arriva = 0;           /* 0.25: 1 = i colpi del clock arrivano adesso (0 = fermo, si tiene l'ultimo BPM) */
static int   tempo_decimi = 0;           /* 0.24: il BPM del clock, in decimi */
static int   bpm_rid = 0;                /* 0.24: sezione BPM da ridisegnare (solo lei). 0.26: SOLO i pezzi che cambiano: */
#define BR_NUM   1                       /*   il numero */
#define BR_CHI   2                       /*   INTERNO / ESTERNO */
#define BR_CLOCK 4                       /*   il tasto CLOCK */
#define BR_TUTTO 7
static int   bpm_scrivo = 0;             /* 0.24: si sta scrivendo il numero */
static char  bpm_testo[4];
/* 0.26: i pezzi di un modulo che si ridisegnano da soli (ridisegna_pezzi) */
#define PZ_MIDI 1
#define PZ_ARNE 2
#define PZ_VOL  4
#define PZ_MUTO 8                        /* tasto MUTE + LED (cambia colore col MUTE) */
static int   val_scrivo = 0;             /* 0.26: A_MIDI_N / A_ARNE_N / A_VOL_N mentre si scrive un numero dello slot */
static int   val_slot = 0;
static char  val_testo[4];
/* 0.26: volume a passi di 1 (5 era troppo, utente 23/12/2026); con Shift di 5 in 5 come prima */
static int vol_passo(int v, int su, int grande)
{
    if (!grande) return su ? (v < 200 ? v + 1 : 200) : (v > 0 ? v - 1 : 0);
    return su ? (v <= 195 ? v / 5 * 5 + 5 : 200) : (v >= 5 ? (v - 1) / 5 * 5 : 0);
}
static ULONG t_bpm_salva = 0;            /* 0.24: preferenze da salvare (2 s dopo l'ultimo tocco) */
static int   rete_veloce = 1;            /* 1 = rete e RackA1 a priorita' 21 mentre il rack e' aperto (niente buchi trascinando le finestre) */
static char  midi_in[64];                /* cluster CAMD da cui ascoltare (tastiera), "" = spento */
static LONG  rack_x = -1, rack_y = -1, el_x = -1, el_y = -1, fin_x = -1, fin_y = -1;   /* -1 = non salvata */

static char  midi_stato[80];             /* per il piede: "MIDI da in.0" o perche' non va */
static ULONG leggi_ip(const char *t);
static int   da_ridisegnare = 1;         /* il rack va ridisegnato */
static int   lista_cambiata = 0;         /* l'elenco dei plugin va ridisegnato */

static ULONG secondi(void)
{
    ULONG s, m;
    CurrentTime(&s, &m);
    return s;
}

/* millisecondi (per i LED MIDI): si confronta sempre con la differenza, cosi' il giro del contatore non conta */
static ULONG millis(void)
{
    ULONG s, m;
    CurrentTime(&s, &m);
    return s * 1000 + m / 1000;
}

static ULONG led_midi_fino[SLOT_MAX];    /* LED MIDI acceso fino a questo istante (millis) */
static ULONG led_midi_acceso = 0;        /* un bit per slot: LED MIDI disegnato acceso */
static void disegna_led_midi(int i, int acceso);

/* PRIORITA' DELLA RETE (provato 06/12/2026): trascinando le finestre input.device (pri 20) ferma Miami e RackA1 e
 * l'audio fa i buchi. Mentre il rack e' aperto i task della rete salgono a 21; alla chiusura tornano com'erano. */
static const char *task_rete[] = {"v4net.device", "Miami Downtown", "Miami Airport", NULL};
static struct Task *rete_task[4];
static BYTE rete_pri[4];

static void alza_rete(void)
{
    int i;
    if (!rete_veloce) return;
    Forbid();
    for (i = 0; task_rete[i]; i++) {
        struct Task *t = FindTask((STRPTR)task_rete[i]);
        if (t && t->tc_Node.ln_Pri < 21) {
            if (t != rete_task[i]) { rete_task[i] = t; rete_pri[i] = t->tc_Node.ln_Pri; }
            SetTaskPri(t, 21);
        }
    }
    Permit();
}

static void rimetti_rete(void)
{
    int i;
    Forbid();
    for (i = 0; task_rete[i]; i++)
        if (rete_task[i] && FindTask((STRPTR)task_rete[i]) == rete_task[i]) SetTaskPri(rete_task[i], rete_pri[i]);
    Permit();
    memset(rete_task, 0, sizeof(rete_task));
}

static UWORD u16(const UBYTE *p) { return (UWORD)((p[0] << 8) | p[1]); }

/* copia una stringa che finisce con \0 o col messaggio; torna dove comincia la prossima */
static const UBYTE *prendi_testo(const UBYTE *p, const UBYTE *fine, char *d, int max)
{
    int i = 0;
    while (p < fine && *p) {
        if (i < max - 1) d[i++] = (char)*p;
        p++;
    }
    d[i] = 0;
    return p < fine ? p + 1 : p;
}

/* ---------------- rete ---------------- */
static void stacca(void)
{
    if (cs >= 0) CloseSocket(cs);
    cs = -1; coll = 0; in_corpo = 0; hdr_n = 0;
    ag_acceso = 0;
    pronto_e = chiesti_e = 0;                        /* l'elenco degli effetti si richiede al ritorno (Bridge forse nuovo) */
    tempo_vivo = 0;                                  /* 0.24: senza Bridge il pannello mostra il BPM del rack */
    cana_ok = 0;                                     /* il prossimo Bridge potrebbe essere vecchio */
    { int i; for (i = 0; i < TOT; i++) slot[i].in_volo = 0; }   /* le conferme non arriveranno piu' */
    da_ridisegnare = 1;
    if (spez_attesi) {
        int i;
        for (i = 0; i < TOT; i++) if (spez_fh[i]) { Close(spez_fh[i]); spez_fh[i] = 0; }
        spez_attesi = 0;
        strcpy(avviso, "Salvataggio interrotto: il Bridge si e' staccato"); t_avviso = secondi();
    }
}

/* messaggi lunghi (stato dei plugin): il buffer della rete puo' riempirsi, si aspetta che si svuoti */
static int manda_tutto(const UBYTE *b, ULONG n)
{
    while (n) {
        LONG k = send(cs, (APTR)b, n, 0);
        if (k > 0) { b += k; n -= k; continue; }
        if (k < 0 && Errno() == EWOULDBLOCK) {
            fd_set wf;
            struct timeval tv;
            FD_ZERO(&wf); FD_SET(cs, &wf); tv.tv_sec = 10; tv.tv_usec = 0;
            if (WaitSelect(cs + 1, NULL, &wf, NULL, (void *)&tv, NULL) > 0) continue;
        }
        stacca();
        return 0;
    }
    return 1;
}

static int manda_lungo(const char *tag, const UBYTE *d, ULONG n)
{
    UBYTE h[8];
    if (coll != 2) return 0;
    memcpy(h, tag, 4);
    h[4] = (UBYTE)(n >> 24); h[5] = (UBYTE)(n >> 16); h[6] = (UBYTE)(n >> 8); h[7] = (UBYTE)n;
    return manda_tutto(h, 8) && (!n || manda_tutto(d, n));
}

static void manda(const char *tag, const UBYTE *d, ULONG n)
{
    UBYTE b[300];
    if (coll != 2 || n > sizeof(b) - 8) return;
    memcpy(b, tag, 4);
    b[4] = 0; b[5] = 0; b[6] = (UBYTE)(n >> 8); b[7] = (UBYTE)n;
    if (n) memcpy(b + 8, d, n);
    if (send(cs, b, 8 + n, 0) < 0 && Errno() != EWOULDBLOCK) stacca();   /* messaggi piccoli: il buffer non si riempie */
}

static void manda_tempo(int a_mano)                             /* 0.22: BPM del rack (decimi) e "sempre dal rack" (Bridge 1.0w: "TEMP") */
{
    UBYTE t[4];
    int dec = bpm_rack * 10;
    t[0] = (UBYTE)(dec >> 8); t[1] = (UBYTE)dec; t[2] = (UBYTE)tempo_solo_rack;
    t[3] = (UBYTE)a_mano;                                /* 0.25: toccato dall'utente: un clock fermo lascia il comando */
    manda("TEMP", t, 4);
}

static void manda_seriale(void)                           /* dice al Bridge se leggere il MIDI dal cavo seriale */
{
    UBYTE d[1];
    d[0] = (UBYTE)(midi_seriale && med_via == 1);       /* il Bridge apre il cavo solo nella via "cavo FTDI" */
    manda("SERI", d, 1);
    d[0] = riserva_blocchi[riserva];                     /* e la riserva audio (Bridge 0.7: "RISE") */
    manda("RISE", d, 1);
    {   UBYTE u[5];                                      /* e l'uscita (Bridge 0.8: "USCI" modo, frequenza AHI) */
        u[0] = (UBYTE)uscita;
        u[1] = (UBYTE)(ahi_freq >> 24); u[2] = (UBYTE)(ahi_freq >> 16); u[3] = (UBYTE)(ahi_freq >> 8); u[4] = (UBYTE)ahi_freq;
        manda("USCI", u, 5);
    }
    {   static int primo = 1;                            /* rack appena aperto: si parte dal suo BPM, se il clock e' fermo */
        manda_tempo(primo);
        if (coll == 2) primo = 0;
    }                                                    /* 0.22: e il tempo dei plugin */
}

static void prova_collegamento(void)
{
    struct sockaddr_in da;
    LONG uno = 1;
    t_prova = secondi();
    if ((cs = socket(AF_INET, SOCK_STREAM, 0)) < 0) return;
    IoctlSocket(cs, FIONBIO, (char *)&uno);
    setsockopt(cs, IPPROTO_TCP, 1 /* TCP_NODELAY */, &uno, sizeof(uno));
    memset(&da, 0, sizeof(da));
    da.sin_len = sizeof(da); da.sin_family = AF_INET; da.sin_port = porta_regia; da.sin_addr.s_addr = ip_mac;
    if (connect(cs, (struct sockaddr *)&da, sizeof(da)) == 0) {
        coll = 2;
    } else if (Errno() == EINPROGRESS) {
        coll = 1;                                   /* WaitSelect dira' quando e' fatto */
    } else {
        CloseSocket(cs); cs = -1; coll = 0;
    }
    if (coll == 2) { manda("STAT", NULL, 0); manda_seriale(); da_ridisegnare = 1; }
}

/* WaitSelect ha detto "scrivibile" durante il collegamento: e' andato? */
static void collegamento_finito(void)
{
    LONG err = 0, l = sizeof(err);
    getsockopt(cs, SOL_SOCKET, SO_ERROR, &err, &l);
    if (err) { stacca(); return; }
    coll = 2;
    manda("STAT", NULL, 0);
    manda_seriale();
    manda_mixer_tutto();                             /* righe del MIXER (il Bridge 0.8 le salta) */
    da_ridisegnare = 1;
}

static void aggiorna_canali(void);
static void ridisegna_modulo(int i);
static void stato_arrivato(void);
static void fader_segna(int n);
static void fader_segna_vol(int n);
static void ridisegna_pezzi(int i, int quali);
static void ridisegna_nome(int i);

static void esegui(void)
{
    const UBYTE *p = msg, *fine = msg + msg_len;
    if (!memcmp(hdr, "SLOT", 4) && msg_len >= 8 && msg[0] < TOT) {
        struct Slot *s = &slot[msg[0]];
        struct Slot prima = *s;
        int n = msg[0];
        s->stato = msg[1];
        if (s->in_volo) s->in_volo--;
        if (!s->in_volo) { s->midi = msg[2]; s->arne = msg[3]; s->vol = msg[4]; s->muto = msg[5]; }   /* se no: vale il clic piu' recente */
        s->lat = u16(msg + 6);
        p = msg + 8;
        p = prendi_testo(p, fine, s->nome, sizeof(s->nome));
        p = prendi_testo(p, fine, s->marca, sizeof(s->marca));
        p = prendi_testo(p, fine, s->formato, sizeof(s->formato));
        p = prendi_testo(p, fine, s->msg, sizeof(s->msg));
        prendi_testo(p, fine, s->id, sizeof(s->id));        /* dal Bridge 0.3 */
        aggiorna_canali();
        if (n < SLOT_VIS && (prima.stato != s->stato || strcmp(prima.nome, s->nome)))
            fader_segna(n);                                  /* 0.20: la sua striscia nel MIXER a fader */
        else if (n < SLOT_VIS && (prima.vol != s->vol || prima.muto != s->muto))
            fader_segna_vol(n);                              /* 0.26: solo fader e numero, non la striscia intera */
        /* effetto del MIXER: si ridisegna il MIXER. Rack: solo i valori diversi = basta il modulo; il resto = tutto */
        /* 0.19: il MIXER intero solo se l'effetto e' cambiato davvero (il Bridge rimanda lo slot anche per la latenza) */
        if (n >= EFF_BASE) {
            if (prima.stato != s->stato || strcmp(prima.nome, s->nome) || strcmp(prima.msg, s->msg) ||
                strcmp(prima.formato, s->formato)) mix_rid = 1;
        }
        else if (prima.stato != s->stato || strcmp(prima.nome, s->nome) || strcmp(prima.marca, s->marca) ||
            strcmp(prima.formato, s->formato)) da_ridisegnare = 1;
        else if (strcmp(prima.msg, s->msg)) {                  /* 0.19: solo il messaggio ("si carica..."). 0.26: solo nome+messaggio */
            if (n < SLOT_VIS && !da_ridisegnare) ridisegna_nome(n); else da_ridisegnare = 1;
        }
        else if (prima.midi != s->midi || prima.arne != s->arne || prima.vol != s->vol || prima.muto != s->muto) {
            if (n < SLOT_VIS) ridisegna_pezzi(n, (prima.midi != s->midi ? PZ_MIDI : 0) | (prima.arne != s->arne ? PZ_ARNE : 0) |
                                                 (prima.vol != s->vol ? PZ_VOL : 0) | (prima.muto != s->muto ? PZ_MUTO : 0));
        }
    } else if ((!memcmp(hdr, "PLUG", 4) && plug_s) || (!memcmp(hdr, "EFFE", 4) && plug_e)) {
        UWORD i = msg_len >= 4 ? u16(msg) : 0xFFFF;
        int e = hdr[0] == 'E';
        if (i < (e ? EFF_MAX : PLUG_MAX)) {
            struct Plug *q = e ? &plug_e[i] : &plug_s[i];
            q->fmt = msg[2];
            p = msg + 4;
            p = prendi_testo(p, fine, q->id, sizeof(q->id));
            p = prendi_testo(p, fine, q->nome, sizeof(q->nome));
            prendi_testo(p, fine, q->marca, sizeof(q->marca));
            if (e) { if (i + 1 > n_e) n_e = i + 1; }
            else   { if (i + 1 > n_s) n_s = i + 1; }
        }
    } else if (!memcmp(hdr, "PFIN", 4) || !memcmp(hdr, "EFIN", 4)) {
        if (hdr[0] == 'E') pronto_e = 1; else pronto_s = 1;
        vista_elenco();
        lista_cambiata = 1;
    } else if (!memcmp(hdr, "SERV", 4) && msg_len >= 1) {
        char vb[16], va[16];
        p = prendi_testo(msg + 1, fine, vb, sizeof(vb));
        prendi_testo(p, fine, va, sizeof(va));
        if (ag_acceso != msg[0] || strcmp(vb, ver_bridge) || strcmp(va, ver_ags)) da_ridisegnare = 1;
        ag_acceso = msg[0];
        strcpy(ver_bridge, vb); strcpy(ver_ags, va);
        t_serv = secondi();
    } else if (!memcmp(hdr, "AVVI", 4)) {
        char t[120];
        prendi_testo(msg, fine, t, sizeof(t));
        avvisa(t);
    } else if (!memcmp(hdr, "LEDM", 4) && msg_len >= 2) {        /* dal Bridge 0.7: slot che hanno ricevuto MIDI */
        UWORD m = u16(msg);
        int i;
        for (i = 0; i < SLOT_VIS; i++) if (m & (1 << i)) {
            led_midi_fino[i] = millis() + 150;
            if (!(led_midi_acceso & (1UL << i))) { led_midi_acceso |= 1UL << i; disegna_led_midi(i, 1); }
        }
    } else if (!memcmp(hdr, "SPEZ", 4) && msg_len >= 2 && msg[0] < TOT) {
        stato_arrivato();
    } else if (!memcmp(hdr, "CANA", 4) && msg_len >= 2) {          /* Bridge 0.9: quali canali Arne suonano */
        UWORD m = u16(msg);
        /* 0.19: il numero dei canali si vede solo nel piede: niente rack intero (un cambio di canale = gia' un RackA1 da
         * lanciare, il ridisegno completo si aggiungeva al lag) */
        if (m != cana || !cana_ok) { cana = m; cana_ok = 1; aggiorna_canali(); piede_rid = 1; }
    } else if (!memcmp(hdr, "REGS", 4) && msg_len >= 5) {
        mixer_regs();
    } else if (!memcmp(hdr, "CMAC", 4)) {
        mixer_cmac();
    } else if (!memcmp(hdr, "TEMR", 4) && msg_len >= 3) {          /* 0.24: il tempo che ricevono i plugin */
        int vivo = msg[2] & 1, arriva = (msg[2] >> 2) & 1, dec = u16(msg);
        if (vivo != tempo_vivo || arriva != tempo_arriva) bpm_rid |= BR_TUTTO;
        else if (vivo && dec != tempo_decimi) bpm_rid |= BR_NUM;            /* 0.26: in play cambia solo il numero */
        tempo_vivo = vivo; tempo_arriva = arriva; tempo_decimi = dec;
    }
    /* etichette sconosciute: saltate (protocollo aperto) */
}

static void ricevi(void)
{
    LONG n;
    for (;;) {
        if (!in_corpo) {
            n = recv(cs, hdr + hdr_n, 8 - hdr_n, 0);
            if (n == 0) { stacca(); return; }
            if (n < 0) { if (Errno() != EWOULDBLOCK) stacca(); return; }
            hdr_n += n;
            if (hdr_n < 8) continue;
            msg_len = ((ULONG)hdr[4] << 24) | ((ULONG)hdr[5] << 16) | ((ULONG)hdr[6] << 8) | hdr[7];
            if (msg_len > sizeof(msg)) { stacca(); return; }      /* non e' il nostro servizio */
            msg_n = 0; in_corpo = 1;
        }
        if (msg_n < msg_len) {
            n = recv(cs, msg + msg_n, msg_len - msg_n, 0);
            if (n == 0) { stacca(); return; }
            if (n < 0) { if (Errno() != EWOULDBLOCK) stacca(); return; }
            msg_n += n;
            if (msg_n < msg_len) continue;
        }
        esegui();
        in_corpo = 0; hdr_n = 0;
    }
}

/* ---------------- programmi compagni: RackA1 per canale, RackFinestra ---------------- */
static void lancia(const char *riga)
{
    BPTR in = Open("NIL:", MODE_OLDFILE), out = Open("NIL:", MODE_NEWFILE);
    struct TagItem t[] = { {SYS_Input, 0}, {SYS_Output, 0}, {SYS_Asynch, TRUE},
                           {NP_WindowPtr, 0}, {TAG_DONE, 0} };   /* 0.23: non ereditano la finestra del rack (possono restare aperti dopo) */
    t[0].ti_Data = (ULONG)in; t[1].ti_Data = (ULONG)out;
    if (!in || !out || SystemTagList((STRPTR)riga, t) == -1) {     /* se parte, li chiude lui */
        if (in) Close(in);
        if (out) Close(out);
    }
}

static int task_c_e(const char *nome)
{
    struct Task *t;
    Forbid(); t = FindTask((STRPTR)nome); Permit();
    return t != NULL;
}

static void ferma_task(const char *nome)
{
    struct Task *t;
    Forbid();
    if ((t = FindTask((STRPTR)nome))) Signal(t, SIGBREAKF_CTRL_C);
    Permit();
}

/* un RackA1 per ogni canale Arne usato da uno slot (pronto o che si carica); fermare quelli lanciati da noi e non piu' usati */
static int   ahi_nostro = 0;             /* RackAHI lanciato da noi */
static ULONG ahi_lanciato = 0;

static void aggiorna_canali(void)
{
    char nome[32], riga[400];
    int c, i, usato, tutti = 0;
    for (i = 0; i < SLOT_MAX; i++) if (slot[i].stato == 1 || slot[i].stato == 2) tutti = 1;
    /* AHI: un solo RackAHI per tutti gli slot (il Bridge li mescola), porta 9100 */
    if (uscita && tutti && !task_c_e("RackAHI") && secondi() - ahi_lanciato > 5) {
        sprintf(riga, "\"%sRackAHI\" PORTA=9100 FREQ=%lu MODO=%08lx CODA=24 PARTI=5 PRI=%d", cartella,
                ahi_freq, ahi_modo, rete_veloce ? 21 : 5);
        lancia(riga);
        ahi_nostro = 1; ahi_lanciato = secondi();
    } else if ((!uscita || !tutti) && ahi_nostro) {
        ferma_task("RackAHI");
        ahi_nostro = 0;
    }
    for (c = 4; c <= 15; c++) {
        usato = 0;
        if (!uscita && cana_ok) usato = (cana >> c) & 1;         /* Bridge 0.9: lo dice lui (MIXER compreso) */
        else if (!uscita)
            for (i = 0; i < SLOT_MAX; i++)
                if ((slot[i].stato == 1 || slot[i].stato == 2) && slot[i].arne == c) usato = 1;
        sprintf(nome, "RackA1 canale %d", c);
        if (usato && !task_c_e(nome) && secondi() - a1_lanciato[c] > 5) {
            sprintf(riga, "\"%sRackA1\" PORTA=%d CANALE=%d CODA=24 PARTI=5 PRI=%d", cartella, 9100 + c, c, rete_veloce ? 21 : 5);
            lancia(riga);
            a1_nostro[c] = 1; a1_lanciato[c] = secondi();
        } else if (!usato && a1_nostro[c]) {
            ferma_task(nome);
            a1_nostro[c] = 0;
        }
    }
}

/* RackFinestra parte gia' all'avvio del rack e aspetta senza finestra: la prima GUI aperta mentre si suona
 * non deve caricare niente dal disco (l'utente 07/12/2026: la prima GUI dava ritardo e note ripetute, le altre no) */
static void prepara_finestra(void)
{
    if (!task_c_e("RackFinestra")) {
        char riga[300];
        sprintf(riga, "\"%sRackFinestra\"", cartella);
        lancia(riga);
        fin_nostra = 1;                  /* il servizio riprova a collegarsi per 10 s: non serve aspettare */
    }
}

static void apri_gui(int n)
{
    UBYTE d[1];
    prepara_finestra();                  /* di solito c'e' gia' */
    d[0] = (UBYTE)n;
    manda("GUI ", d, 1);
}

static void imposta(int n, int midi, int arne, int vol, int muto)
{
    UBYTE d[5];
    d[0] = (UBYTE)n; d[1] = (UBYTE)midi; d[2] = (UBYTE)arne; d[3] = (UBYTE)vol; d[4] = (UBYTE)muto;
    manda("IMPO", d, 5);
}

static void carica(int n, const char *id)
{
    UBYTE d[120];
    int l = strlen(id);
    if (l > 100) l = 100;
    d[0] = (UBYTE)n; d[1] = slot[n].midi; d[2] = slot[n].arne; d[3] = slot[n].vol;
    memcpy(d + 4, id, l); d[4 + l] = 0;
    manda("CARI", d, 5 + l);
}

static void togli(int n)
{
    UBYTE d[1];
    d[0] = (UBYTE)n;
    manda("TOGL", d, 1);
}

/* ======================================================================================================
 * PROGETTO: SALVA / APRI / APPUNTI (richiesta dell'utente 06/12/2026)
 * Un progetto e' una cartella Nome.vstrack sull'Amiga:
 *   rack.txt      "VSTRACK 1", poi una riga per slot: SLOT numero midi arne volume muto id-del-plugin
 *   slotNN.stato  lo stato del plugin come lo da' AudioGridder (byte opachi), uno per slot
 *   Appunti.txt   le note, scritte con l'editor (EDITOR=, di base Ed)
 * ====================================================================================================== */
static struct Window *win;               /* (definita sotto, col disegno) */

static void avvisa(const char *t)
{
    if (avvisi_shell) { manda_avviso_shell(t); return; }
    strncpy(avviso, t, sizeof(avviso) - 1); avviso[sizeof(avviso) - 1] = 0;
    t_avviso = secondi(); piede_rid = 1;
}

static int finisce_vstrack(const char *t)
{
    int l = strlen(t), i;
    const char *e = ".vstrack";
    if (l < 8) return 0;
    for (i = 0; i < 8; i++) {
        char a = t[l - 8 + i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (a != e[i]) return 0;
    }
    return 1;
}

static void togli_barra(char *t)
{
    int l = strlen(t);
    if (l > 1 && t[l - 1] == '/') t[l - 1] = 0;
}

static void nome_in(char *out, const char *dir, const char *file)       /* out = dir + file (max 256) */
{
    strncpy(out, dir, 255); out[255] = 0;
    AddPart(out, (STRPTR)file, 256);
}

static void file_appunti(char *out)
{
    if (progetto[0]) nome_in(out, progetto, "Appunti.txt");
    else             strcpy(out, "T:VSTRack-Appunti.txt");
}

static LONG grandezza(const char *nome)                                 /* -1 = non c'e' */
{
    BPTR l = Lock((STRPTR)nome, ACCESS_READ);
    struct FileInfoBlock *fib;
    LONG n = -1;
    if (!l) return -1;
    if ((fib = AllocDosObject(DOS_FIB, NULL))) {
        if (Examine(l, fib) && fib->fib_DirEntryType < 0) n = fib->fib_Size;
        FreeDosObject(DOS_FIB, fib);
    }
    UnLock(l);
    return n;
}

static int copia_file(const char *da, const char *a)
{
    static UBYTE b[4096];
    BPTR i, o;
    LONG n;
    int ok = 1;
    if (!(i = Open((STRPTR)da, MODE_OLDFILE))) return 0;
    if (!(o = Open((STRPTR)a, MODE_NEWFILE))) { Close(i); return 0; }
    while ((n = Read(i, b, sizeof(b))) > 0) if (Write(o, b, n) != n) { ok = 0; break; }
    if (n < 0) ok = 0;
    Close(o); Close(i);
    return ok;
}

/* requester ASL: torna 1 e la cartella del progetto in out */
static int chiedi_progetto(int salva, char *out)
{
    struct FileRequester *fr;
    char inizio[256], file_ini[80], pieno[256];
    int ok = 0;
    if (!AslBase) { avvisa("Manca asl.library: non posso chiedere il nome del progetto"); return 0; }
    file_ini[0] = 0;
    if (progetto[0]) {
        strcpy(inizio, progetto); *PathPart(inizio) = 0;
        if (salva) { strncpy(file_ini, FilePart(progetto), sizeof(file_ini) - 1); file_ini[sizeof(file_ini) - 1] = 0; }
    } else strcpy(inizio, dir_progetti);
    if (!(fr = AllocAslRequestTags(ASL_FileRequest, TAG_DONE))) return 0;
    if (AslRequestTags(fr,
            ASLFR_Window, (ULONG)win,
            ASLFR_TitleText, (ULONG)(salva ? "Salva il progetto del rack (scrivi il nome)" : "Apri un progetto del rack (.vstrack)"),
            ASLFR_InitialDrawer, (ULONG)inizio,
            ASLFR_InitialFile, (ULONG)file_ini,
            ASLFR_DoSaveMode, (ULONG)salva,
            ASLFR_RejectIcons, TRUE,
            TAG_DONE)) {
        strncpy(pieno, fr->fr_Drawer, 255); pieno[255] = 0;
        togli_barra(pieno);
        if (fr->fr_File[0]) {
            char con_file[256];
            nome_in(con_file, pieno, fr->fr_File);
            togli_barra(con_file);
            if (finisce_vstrack(con_file) || salva) {
                strcpy(out, con_file);
                if (!finisce_vstrack(out) && strlen(out) < 246) strcat(out, ".vstrack");
                ok = 1;
            } else if (finisce_vstrack(pieno)) {               /* scelto un file dentro il progetto */
                strcpy(out, pieno); ok = 1;
            }
        } else if (finisce_vstrack(pieno)) {
            strcpy(out, pieno); ok = 1;
        }
        if (!ok) avvisa(salva ? "Scrivi il nome del progetto" : "Scegli una cartella .vstrack");
    }
    FreeAslRequest(fr);
    return ok;
}

static void apri_appunti(void)
{
    char f[256], riga[480];
    BPTR h;
    file_appunti(f);
    if (grandezza(f) < 0 && (h = Open((STRPTR)f, MODE_NEWFILE))) Close(h);    /* foglio bianco */
    sprintf(riga, "%s \"%s\"", editor, f);
    lancia(riga);
}

static int salva_progetto(void)                           /* 1 = salvataggio partito */
{
    char dir[256], f[256], vecchi[256], t[200];
    BPTR h, l;
    int i, chiesti = 0;
    if (coll != 2) { avvisa("Bridge non collegato: lo stato dei plugin non si puo' leggere"); return 0; }
    if (spez_attesi) { avvisa("Sto ancora salvando..."); return 0; }
    if (!chiedi_progetto(1, dir)) return 0;
    if ((l = CreateDir((STRPTR)dir))) UnLock(l);
    else if (IoErr() != ERROR_OBJECT_EXISTS) { avvisa("Non riesco a creare la cartella del progetto"); return 0; }
    /* le note seguono il progetto (anche "salva con nome") */
    file_appunti(vecchi);
    nome_in(f, dir, "Appunti.txt");
    {   /* stesso file? (senza utility.library: confronto senza maiuscole fatto qui) */
        const char *x = vecchi, *y = f;
        for (; *x && *y; x++, y++) if ((*x | 32) != (*y | 32)) break;
        if ((*x || *y) && grandezza(vecchi) >= 0) copia_file(vecchi, f);
    }
    nome_in(f, dir, "rack.txt");
    if (!(h = Open((STRPTR)f, MODE_NEWFILE))) { avvisa("Non riesco a scrivere rack.txt"); return 0; }
    FPuts(h, "VSTRACK 1\n");
    strcpy(progetto, dir);
    spez_errori = 0;
    mixer_salva(h);
    for (i = 0; i < TOT; i++) {
        char nf[20];
        sprintf(nf, "slot%02d.stato", i + 1);
        nome_in(f, dir, nf);
        DeleteFile((STRPTR)f);                       /* niente stato vecchio di un altro plugin */
        if (slot[i].stato != 2 || !slot[i].id[0]) continue;
        sprintf(t, "SLOT %d %d %d %d %d %s\n", i + 1, (int)slot[i].midi, (int)slot[i].arne, (int)slot[i].vol,
                (int)slot[i].muto, slot[i].id);
        FPuts(h, t);
        sprintf(t, "# %.60s (%.40s %.12s)\n", slot[i].nome, slot[i].marca, slot[i].formato);
        FPuts(h, t);
        {
            UBYTE d[1];
            d[0] = (UBYTE)i;
            spez_fh[i] = 0;
            manda("LEGG", d, 1);
            chiesti++;
        }
    }
    Close(h);
    spez_attesi = chiesti;
    if (chiesti) sprintf(t, "Salvo %s: leggo lo stato di %d plugin...", FilePart(progetto), chiesti);
    else         sprintf(t, "Progetto salvato: %s (rack vuoto)", FilePart(progetto));
    avvisa(t);
    return 1;
}

/* "SPEZ" slot, esito (0 segue, 1 ultimo, 2 niente), byte: un pezzo dello stato da scrivere nel progetto */
static void stato_arrivato(void)
{
    int n = msg[0], esito = msg[1];
    char f[256], nf[20];
    if (!spez_attesi || !progetto[0]) return;
    sprintf(nf, "slot%02d.stato", n + 1);
    nome_in(f, progetto, nf);
    if (esito == 2) {
        if (spez_fh[n]) { Close(spez_fh[n]); spez_fh[n] = 0; }
        DeleteFile((STRPTR)f);
        spez_errori++;
        spez_attesi--;
    } else {
        if (!spez_fh[n] && !(spez_fh[n] = Open((STRPTR)f, MODE_NEWFILE))) spez_errori++;
        if (spez_fh[n] && msg_len > 2) Write(spez_fh[n], msg + 2, msg_len - 2);
        if (esito == 1) {
            if (spez_fh[n]) { Close(spez_fh[n]); spez_fh[n] = 0; }
            spez_attesi--;
        }
    }
    if (!spez_attesi) {
        char t[120];
        if (spez_errori) sprintf(t, "Salvato %s, ma %d plugin senza stato", FilePart(progetto), spez_errori);
        else             sprintf(t, "Progetto salvato: %s", FilePart(progetto));
        avvisa(t);
    }
}

static void manda_stato_file(int n, const char *f)
{
    static UBYTE b[16002];
    BPTR h;
    LONG k, tot, fatto = 0;
    if ((tot = grandezza(f)) <= 0 || !(h = Open((STRPTR)f, MODE_OLDFILE))) return;
    do {
        k = Read(h, b + 2, 16000);
        if (k < 0) break;
        fatto += k;
        b[0] = (UBYTE)n; b[1] = (UBYTE)(fatto >= tot || k == 0);
        if (!manda_lungo("SCRI", b, 2 + k)) break;
    } while (!b[1]);
    Close(h);
}

static void apri_progetto(void)
{
    char dir[256], f[256], linea[300];
    UBYTE usato[TOT];
    BPTR h;
    int i, quanti = 0;
    if (coll != 2) { avvisa("Bridge non collegato: non posso caricare i plugin"); return; }
    if (spez_attesi) { avvisa("Sto ancora salvando..."); return; }
    if (!chiedi_progetto(0, dir)) return;
    nome_in(f, dir, "rack.txt");
    if (!(h = Open((STRPTR)f, MODE_OLDFILE))) { avvisa("Nel progetto manca rack.txt"); return; }
    if (!FGets(h, linea, sizeof(linea)) || strncmp(linea, "VSTRACK", 7)) { Close(h); avvisa("rack.txt non e' di VSTRack"); return; }
    memset(usato, 0, sizeof(usato));
    mixer_di_serie();                                /* le righe MIXR del progetto (se ci sono) le rimettono */
    {   /* prima le righe, poi si toglie quello che non c'e' nel progetto, poi si carica */
        static struct { int n, midi, arne, vol, muto; char id[104]; } r[TOT];
        int k;
        while (FGets(h, linea, sizeof(linea))) {
            int n, mi, ar, vo, mu, pos = 0, l;
            if (mixer_riga_progetto(linea)) continue;
            if (strncmp(linea, "SLOT ", 5)) continue;
            if (sscanf(linea + 5, "%d %d %d %d %d %n", &n, &mi, &ar, &vo, &mu, &pos) < 5 || !pos) continue;
            if (n < 1 || n > TOT || usato[n - 1] || quanti >= TOT) continue;
            r[quanti].n = n - 1; r[quanti].midi = mi; r[quanti].arne = ar; r[quanti].vol = vo; r[quanti].muto = mu;
            strncpy(r[quanti].id, linea + 5 + pos, 103); r[quanti].id[103] = 0;
            l = strlen(r[quanti].id);
            while (l && (r[quanti].id[l - 1] == '\n' || r[quanti].id[l - 1] == '\r')) r[quanti].id[--l] = 0;
            if (!l) continue;
            usato[n - 1] = 1; quanti++;
        }
        Close(h);
        for (i = 0; i < TOT; i++) if (!usato[i] && slot[i].stato) togli(i);
        manda_mixer_tutto();
        mix_rid = 1;
        for (k = 0; k < quanti; k++) {
            char nf[20];
            int n = r[k].n;
            slot[n].midi = (UBYTE)(r[k].midi & 31); slot[n].vol = (UBYTE)(r[k].vol > 200 ? 200 : r[k].vol);
            slot[n].arne = (UBYTE)(r[k].arne >= 4 && r[k].arne <= 15 ? r[k].arne : 14);
            carica(n, r[k].id);
            sprintf(nf, "slot%02d.stato", n + 1);
            nome_in(f, dir, nf);
            manda_stato_file(n, f);
            if (r[k].muto) imposta(n, slot[n].midi, slot[n].arne, slot[n].vol, 1);
            if (coll != 2) break;
        }
    }
    strcpy(progetto, dir);
    sprintf(linea, "Aperto %s: %d plugin si caricano", FilePart(progetto), quanti);
    avvisa(linea);
    nome_in(f, dir, "Appunti.txt");
    if (grandezza(f) > 0) apri_appunti();
}

/* ======================================================================================================
 * DISEGNO (skin di base). Tutto in buf (RGB24), poi WritePixelArray; il testo sopra con le penne.
 * ====================================================================================================== */
#define W        720
#define TESTA    28
#define RIGA     42
#define SPAZIO   4
#define PIEDE    24
#define BARRA    30                      /* barra dei tasti del progetto, sotto il piede (scelta dell'utente) */
#define BARRE    2                       /* 0.20 (utente 09/12/2026): due barre, sopra TUTTI i tasti, sotto il nome del
                                          * progetto largo quanto il rack (col tasto FX in piu' il nome non aveva posto) */
#define H        (TESTA + SLOT_VIS * (RIGA + SPAZIO) + PIEDE + BARRE * BARRA)
#define Y_PIEDE  (H - BARRE * BARRA - PIEDE)
#define Y_BARRA  (H - BARRE * BARRA)
#define BORDO    16                      /* "orecchie" del rack, con le viti */

static struct Window *win = NULL;
static UBYTE *buf = NULL;
static struct Process *io_proc = NULL;   /* 0.23: il nostro processo e il suo pr_WindowPtr di partenza */
static APTR wptr_prima = NULL;
static LONG penna[6] = {-1, -1, -1, -1, -1, -1};
enum { P_BIANCO, P_GRIGIO, P_AMBRA, P_SCURO, P_VERDE, P_ROSSO };
static const ULONG colore_penna[6] = {0xEEEEEE, 0x9A9DA3, 0xF0A030, 0x101010, 0x40D060, 0xE04040};

/* zone cliccabili, rifatte a ogni disegno */
enum { A_NIENTE, A_CARICA, A_TOGLI, A_MIDI_M, A_MIDI_P, A_ARNE_M, A_ARNE_P, A_VOL_M, A_VOL_P, A_MUTO, A_GUI,
       A_SALVA, A_APRI, A_APPUNTI, A_MIXER, A_REC, A_TASTIERA, A_FX, A_BPM_M, A_BPM_P, A_BPM_N, A_CLOCK,
       A_MIDI_N, A_ARNE_N, A_VOL_N };    /* 0.26: clic sul numero = lo si scrive a mano */
struct Zona { WORD x, y, w, h; UBYTE azione, n; };
static struct Zona zona[SLOT_VIS * 16];   /* 0.26: 13 zone per modulo (con i numeri da scrivere) + le altre */
static int n_zone = 0;

static int zone_si = 1;                  /* 0 = disegno parziale: le zone cliccabili restano quelle di prima */
static void zona_nuova(int x, int y, int w, int h, int azione, int n)
{
    if (zone_si && n_zone < (int)(sizeof(zona) / sizeof(zona[0]))) {
        struct Zona *z = &zona[n_zone++];
        z->x = x; z->y = y; z->w = w; z->h = h; z->azione = (UBYTE)azione; z->n = (UBYTE)n;
    }
}

/* TELA: buffer e finestra dove disegnano punto/rett/sfumato/tasto/scrivi... Di solito il rack; il MIXER ha la sua.
 * Ogni funzione che disegna sceglie la sua tela all'inizio (su_rack / su_mixer). */
static UBYTE *tela;
static int tela_w = W, tela_h = H;
static struct Window *tela_win;
static void su_rack(void) { tela = buf; tela_w = W; tela_h = H; tela_win = win; }

static void punto(int x, int y, ULONG c)
{
    UBYTE *p;
    if (x < 0 || y < 0 || x >= tela_w || y >= tela_h) return;
    p = tela + (y * tela_w + x) * 3;
    p[0] = (UBYTE)(c >> 16); p[1] = (UBYTE)(c >> 8); p[2] = (UBYTE)c;
}

/* 0.23: prima chiamava punto() per ogni punto (controlli e moltiplicazione ogni volta: ~700 mila per un rack intero).
 * Ora si taglia una volta sola e si scrive a righe, 4 punti = 3 ULONG (68020+: gli indirizzi dispari vanno bene). */
static void rett(int x, int y, int w, int h, ULONG c)
{
    union { UBYTE b[12]; ULONG l[3]; } m;
    UBYTE *riga;
    int i, passo = tela_w * 3;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > tela_w) w = tela_w - x;
    if (y + h > tela_h) h = tela_h - y;
    if (w <= 0 || h <= 0) return;
    for (i = 0; i < 12; i += 3) { m.b[i] = (UBYTE)(c >> 16); m.b[i + 1] = (UBYTE)(c >> 8); m.b[i + 2] = (UBYTE)c; }
    for (riga = tela + y * passo + x * 3; h > 0; h--, riga += passo) {
        ULONG *q = (ULONG *)riga;
        UBYTE *p;
        for (i = w >> 2; i > 0; i--) { *q++ = m.l[0]; *q++ = m.l[1]; *q++ = m.l[2]; }
        p = (UBYTE *)q;
        for (i = w & 3; i > 0; i--) { *p++ = m.b[0]; *p++ = m.b[1]; *p++ = m.b[2]; }
    }
}

static ULONG mescola(ULONG a, ULONG b, int k, int n)      /* da a verso b, k su n */
{
    ULONG r, g, bl;
    if (n <= 0) return a;
    r  = (((a >> 16) & 255) * (n - k) + ((b >> 16) & 255) * k) / n;
    g  = (((a >> 8) & 255) * (n - k) + ((b >> 8) & 255) * k) / n;
    bl = ((a & 255) * (n - k) + (b & 255) * k) / n;
    return (r << 16) | (g << 8) | bl;
}

static void sfumato(int x, int y, int w, int h, ULONG su, ULONG giu)
{
    int j;
    for (j = 0; j < h; j++) rett(x, y + j, w, 1, mescola(su, giu, j, h > 1 ? h - 1 : 1));
}

static void rilievo(int x, int y, int w, int h, ULONG chiaro, ULONG scuro)
{
    rett(x, y, w, 1, chiaro); rett(x, y, 1, h, chiaro);
    rett(x, y + h - 1, w, 1, scuro); rett(x + w - 1, y, 1, h, scuro);
}

static void cerchio(int cx, int cy, int r, ULONG c, ULONG centro)
{
    int i, j;
    for (j = -r; j <= r; j++)
        for (i = -r; i <= r; i++) {
            int d = i * i + j * j;
            if (d <= r * r) punto(cx + i, cy + j, mescola(centro, c, d, r * r));
        }
}

static void vite(int cx, int cy)
{
    cerchio(cx, cy, 4, 0x55585E, 0xB0B4BA);
    rett(cx - 3, cy, 7, 1, 0x2A2C30);
}

static void tasto(int x, int y, int w, int h, int premuto)
{
    sfumato(x, y, w, h, premuto ? 0x2A2C30 : 0x60646B, premuto ? 0x3A3D42 : 0x404349);
    rilievo(x, y, w, h, premuto ? 0x202226 : 0x80848B, premuto ? 0x70747A : 0x1C1D20);
}

/* testo sopra il buffer gia' mandato */
static void scrivi(int x, int y, int penna_n, const char *t, int largo_max)
{
    struct RastPort *rp = tela_win->RPort;
    struct TextExtent te;
    ULONG l = strlen(t), n;
    if (!l) return;
    n = largo_max > 0 ? TextFit(rp, (STRPTR)t, l, &te, NULL, 1, largo_max, 200) : l;
    SetAPen(rp, penna[penna_n] >= 0 ? penna[penna_n] : 1);
    Move(rp, tela_win->BorderLeft + x, tela_win->BorderTop + y + rp->TxBaseline);
    Text(rp, (STRPTR)t, n);
}

static void scrivi_centro(int x, int y, int w, int h, int penna_n, const char *t)
{
    struct RastPort *rp = tela_win->RPort;
    int l = TextLength(rp, (STRPTR)t, strlen(t));
    scrivi(x + (w - l) / 2, y + (h - rp->TxHeight) / 2, penna_n, t, w);
}

/* due LED in testata (richiesta dell'utente 06/12/2026): "Bridge" (il programma ponte, oggi sul Mac, domani forse
 * su un PC: niente nome del computer) e "AGS" (AudioGridderServer), ognuno con la sua versione */
static int led_bridge(void) { return coll == 2 && secondi() - t_serv < 5; }
static int led_ags(void)    { return led_bridge() && ag_acceso; }
static int stato_led(void)  { return led_bridge() * 2 + led_ags(); }
#define X_LED_BR  (W - BORDO - 236)        /* piu' a sinistra: col carattere dell'utente "Bridge 0.9" si tagliava a "0" */
#define X_LED_AGS (W - BORDO - 96)
/* barra in basso: il nome del progetto a sinistra, i tasti SALVA, APRI, APPUNTI al centro */
/* tasti della barra: larghi quanto il loro nome nel carattere del Workbench (con quello dell'utente le misure fisse
 * tagliavano le scritte), messi a destra; a sinistra il nome del progetto. misura_barra() li calcola. */
#define N_TASTI 7
static const char *nome_tasto[N_TASTI] = {"SALVA", "APRI", "APPUNTI", "TASTIERA", "MIXER", "FX", "REC"};
static const UBYTE azione_tasto[N_TASTI] = {A_SALVA, A_APRI, A_APPUNTI, A_TASTIERA, A_MIXER, A_FX, A_REC};
static const UBYTE fila_tasto[N_TASTI] = {0, 0, 0, 0, 0, 0, 0};    /* 0.20: in quale barra (la 1 = nome del progetto) */
static int x_t[N_TASTI], l_t[N_TASTI], y_t[N_TASTI];
static int x_bpm, x_eti_bpm, x_clock, l_clock, x_chi, l_chi;       /* 0.24: sezione BPM, a destra nella barra del progetto */
static void misura_barra(void)
{
    int i, x[BARRE], f;
    for (f = 0; f < BARRE; f++) x[f] = W - BORDO - 10;
    for (i = N_TASTI - 1; i >= 0; i--) {
        f = fila_tasto[i];
        l_t[i] = TextLength(win->RPort, (STRPTR)nome_tasto[i], strlen(nome_tasto[i])) + 18;
        if (l_t[i] < 44) l_t[i] = 44;
        x[f] -= l_t[i];
        x_t[i] = x[f];
        y_t[i] = Y_BARRA + f * BARRA + 6;
        x[f] -= 6;
    }
    l_clock = TextLength(win->RPort, (STRPTR)"CLOCK", 5) + 18;
    x_clock = W - BORDO - 10 - l_clock;
    l_chi = TextLength(win->RPort, (STRPTR)"ESTERNO", 7) + 12;       /* 0.25: INTERNO / ESTERNO */
    x_chi = x_clock - 6 - l_chi;
    x_bpm = x_chi - 6 - 88;
    x_eti_bpm = x_bpm - 8 - TextLength(win->RPort, (STRPTR)"BPM", 3);
}
#define Y_PROG      (Y_BARRA + BARRA + 6)       /* 0.20: il nome del progetto, nella barra di sotto */
#define X_PROGETTO  (BORDO + 12)

/* posizioni dentro una riga di slot (x assolute) */
#define X_NUM   24
#define X_LED   60
#define X_NOME  74
#define L_NOME  236
#define X_MIDI  320                      /* 0.20: valori larghi 48 (era 40: "Tutti" perdeva una lettera col carattere dell utente) */
#define X_ARNE  410
#define X_VOL   500
#define X_MUTO  590
#define X_GUI   640
#define X_TOGLI 682

/* LED MIDI a sinistra della scritta "MIDI": giallo quando lo slot riceve note */
#define X_LED_MIDI (X_MIDI + 12)
#define Y_LED_MIDI 9
static void led_midi_colore(int i, int y)
{
    if (led_midi_acceso & (1UL << i)) cerchio(X_LED_MIDI, y + Y_LED_MIDI, 3, 0xC8B010, 0xFFFFB0);
    else                              cerchio(X_LED_MIDI, y + Y_LED_MIDI, 3, 0x26282B, 0x45484E);
}

/* Si puo' disegnare nella finestra? Mentre l'utente trascina una finestra o tiene aperto un menu, Intuition blocca
 * il disegno su tutto lo schermo: chi disegna resta FERMO fino alla fine. Il rack in quel tempo non leggeva le note
 * di OctaMED ("pausa e poi play", utente 07/12/2026). Ora si prova senza aspettare: se e' bloccato si salta e si
 * ridisegna dopo. Se torna 1 bisogna chiamare UnlockLayerRom(tela_win->WLayer). */
static ULONG led_da_rifare = 0;          /* LED MIDI non disegnati perche' lo schermo era bloccato */
static int strato_libero(void)
{
    return AttemptLockLayerRom(tela_win->WLayer) ? 1 : 0;     /* la finestra della tela scelta (rack o MIXER) */
}

/* 0.23: prima di preparare un'immagine intera si guarda soltanto se lo schermo e' libero (bloccato = niente lavoro a
 * vuoto); il blocco vero si prende dopo, solo per copia e testo. */
static int strato_prova(void)
{
    if (!strato_libero()) return 0;
    UnlockLayerRom(tela_win->WLayer);
    return 1;
}

/* 0.26 (utente 23/12/2026: "rimbalza il refresh su MUTE, su GUI, su tutto... deve essere professionale e leggerissima"):
 * REGOLA DI TUTTE LE FINESTRE: un clic ridisegna SOLO il pezzo che cambia. Ricopiare un'area grande del disegno (che
 * non ha scritte) e poi riscrivere tutti i testi fa lampeggiare tutto quello che c'e' dentro. Qui: un riquadro del
 * disegno della tela sullo schermo (va chiamato con lo schermo bloccato, dopo strato_libero). */
static void pezzo_copia(int x, int y, int w, int h)
{
    __WritePixelArray(CyberGfxBase, tela, x, y, tela_w * 3, tela_win->RPort, tela_win->BorderLeft + x, tela_win->BorderTop + y,
                      w, h, RECTFMT_RGB);
}
static void casella(int x, int y, int w, int h)        /* il riquadro scuro dei valori */
{
    rett(x, y, w, h, 0x101418); rilievo(x, y, w, h, 0x050607, 0x50545A);
}

/* solo il LED: un quadratino di 9x9 punti, senza ridisegnare tutto il rack */
static void disegna_led_midi(int i, int acceso)
{
    int y = TESTA + i * (RIGA + SPAZIO);
    if (acceso) led_midi_acceso |= 1UL << i; else led_midi_acceso &= ~(1UL << i);
    if (!win || !buf || i >= SLOT_VIS) return;
    su_rack();
    led_midi_colore(i, y);
    if (!strato_libero()) { led_da_rifare |= 1UL << i; return; }   /* solo questo LED, dopo: NON tutto il rack */
    led_da_rifare &= ~(1UL << i);
    __WritePixelArray(CyberGfxBase, buf, X_LED_MIDI - 4, y + Y_LED_MIDI - 4, W * 3, win->RPort,
                      win->BorderLeft + X_LED_MIDI - 4, win->BorderTop + y + Y_LED_MIDI - 4, 9, 9, RECTFMT_RGB);
    UnlockLayerRom(win->WLayer);
}

static ULONG led_slot(struct Slot *s)
{
    return s->stato == 2 ? (s->muto ? 0x806010 : 0x20C050) : s->stato == 1 ? 0xE0A020 : s->stato == 3 ? 0xD03030 : 0x303236;
}

static void gruppo_valore(int x, int y, int az_meno, int n)
{
    tasto(x, y + 18, 18, 18, 0);
    rett(x + 20, y + 18, 48, 18, 0x101418); rilievo(x + 20, y + 18, 48, 18, 0x050607, 0x50545A);
    tasto(x + 70, y + 18, 18, 18, 0);
    zona_nuova(x, y + 18, 18, 18, az_meno, n);
    zona_nuova(x + 70, y + 18, 18, 18, az_meno + 1, n);
}

/* Un modulo del rack nel buffer (senza testo). Con zone_si = 0 non rifa' le zone cliccabili (disegno parziale). */
static void modulo_buf(int i)
{
    struct Slot *s = &slot[i];
    int y = TESTA + i * (RIGA + SPAZIO);
    ULONG led = led_slot(s);
    if (s->stato) sfumato(BORDO + 2, y, W - 2 * BORDO - 4, RIGA, 0x45484E, 0x2B2D31);
    else          sfumato(BORDO + 2, y, W - 2 * BORDO - 4, RIGA, 0x2A2C30, 0x222326);
    rilievo(BORDO + 2, y, W - 2 * BORDO - 4, RIGA, 0x5E6269, 0x141517);
    cerchio(X_LED, y + RIGA / 2, 5, led, s->stato ? 0xFFFFFF : 0x505257);
    if (s->stato == 0) {
        tasto(X_NOME, y + 11, 200, 20, 0);
        zona_nuova(X_NOME, y + 11, 200, 20, A_CARICA, i);
    }
    gruppo_valore(X_MIDI, y, A_MIDI_M, i);
    led_midi_colore(i, y);
    gruppo_valore(X_ARNE, y, A_ARNE_M, i);
    gruppo_valore(X_VOL, y, A_VOL_M, i);
    zona_nuova(X_MIDI + 20, y + 18, 48, 18, A_MIDI_N, i);
    if (!uscita) zona_nuova(X_ARNE + 20, y + 18, 48, 18, A_ARNE_N, i);     /* con AHI il canale non conta */
    zona_nuova(X_VOL + 20, y + 18, 48, 18, A_VOL_N, i);
    if (s->stato == 2) {
        tasto(X_MUTO, y + 11, 44, 20, s->muto);   zona_nuova(X_MUTO, y + 11, 44, 20, A_MUTO, i);
        tasto(X_GUI, y + 11, 36, 20, 0);          zona_nuova(X_GUI, y + 11, 36, 20, A_GUI, i);
    }
    if (s->stato) { tasto(X_TOGLI, y + 11, 20, 20, 0); zona_nuova(X_TOGLI, y + 11, 20, 20, A_TOGLI, i); }
}

/* 0.26: i pezzi di un modulo che si ridisegnano da soli */
static UBYTE pezzi_rid[SLOT_VIS];        /* pezzi saltati perche' lo schermo era bloccato: si rifanno al giro dopo */

static int pezzi_in_sospeso(void) { int i; for (i = 0; i < SLOT_VIS; i++) if (pezzi_rid[i]) return 1; return 0; }

static void valore_testo(int i, int quali)  /* i numeri MIDI / ARNE / VOL di un modulo */
{
    char t[16];
    struct Slot *s = &slot[i];
    int y = TESTA + i * (RIGA + SPAZIO);
    if (quali & PZ_MIDI) {
        if (val_scrivo == A_MIDI_N && val_slot == i) sprintf(t, "%s_", val_testo);
        else if (s->midi) sprintf(t, "%d", (int)s->midi); else strcpy(t, "Tutti");
        scrivi_centro(X_MIDI + 20, y + 18, 48, 18, val_scrivo == A_MIDI_N && val_slot == i ? P_BIANCO : P_AMBRA, t);
    }
    if (quali & PZ_ARNE) {
        if (val_scrivo == A_ARNE_N && val_slot == i) sprintf(t, "%s_", val_testo);
        else if (uscita) strcpy(t, "AHI"); else sprintf(t, "%d", (int)s->arne);
        scrivi_centro(X_ARNE + 20, y + 18, 48, 18, val_scrivo == A_ARNE_N && val_slot == i ? P_BIANCO : uscita ? P_GRIGIO : P_AMBRA, t);
    }
    if (quali & PZ_VOL) {
        if (val_scrivo == A_VOL_N && val_slot == i) sprintf(t, "%s_", val_testo);
        else sprintf(t, "%d%%", (int)s->vol);
        scrivi_centro(X_VOL + 20, y + 18, 48, 18, val_scrivo == A_VOL_N && val_slot == i ? P_BIANCO : P_AMBRA, t);
    }
}

/* solo i riquadri che cambiano (48x18 ciascuno), MAI il modulo intero: niente lampeggio su MUTE, GUI, nome... */
static void ridisegna_pezzi(int i, int quali)
{
    struct Slot *s = &slot[i];
    int y = TESTA + i * (RIGA + SPAZIO);
    if (!win || !buf || i < 0 || i >= SLOT_VIS || !quali) return;
    if (da_ridisegnare) return;                      /* arriva comunque il disegno intero */
    su_rack();
    if (quali & PZ_MIDI) casella(X_MIDI + 20, y + 18, 48, 18);
    if (quali & PZ_ARNE) casella(X_ARNE + 20, y + 18, 48, 18);
    if (quali & PZ_VOL)  casella(X_VOL + 20, y + 18, 48, 18);
    if (quali & PZ_MUTO) {
        cerchio(X_LED, y + RIGA / 2, 5, led_slot(s), s->stato ? 0xFFFFFF : 0x505257);
        if (s->stato == 2) tasto(X_MUTO, y + 11, 44, 20, s->muto);
    }
    if (quali & PZ_ARNE) piede_rid = 1;              /* il conto dei canali in fondo */
    if (!strato_libero()) { pezzi_rid[i] |= (UBYTE)quali; return; }
    pezzi_rid[i] &= (UBYTE)~quali;
    if (quali & PZ_MIDI) pezzo_copia(X_MIDI + 20, y + 18, 48, 18);
    if (quali & PZ_ARNE) pezzo_copia(X_ARNE + 20, y + 18, 48, 18);
    if (quali & PZ_VOL)  pezzo_copia(X_VOL + 20, y + 18, 48, 18);
    if (quali & PZ_MUTO) {
        pezzo_copia(X_LED - 5, y + RIGA / 2 - 5, 11, 11);
        if (s->stato == 2) pezzo_copia(X_MUTO, y + 11, 44, 20);
    }
    SetDrMd(win->RPort, JAM1);
    valore_testo(i, quali);
    if ((quali & PZ_MUTO) && s->stato == 2) scrivi_centro(X_MUTO, y + 11, 44, 20, s->muto ? P_AMBRA : P_BIANCO, "MUTE");
    UnlockLayerRom(win->WLayer);
}

/* 0.26: solo il nome e la riga sotto (marca o "si carica..."), non il modulo intero */
static void ridisegna_nome(int i)
{
    struct Slot *s = &slot[i];
    int y = TESTA + i * (RIGA + SPAZIO);
    char t[120];
    if (!win || !buf || i < 0 || i >= SLOT_VIS || da_ridisegnare) return;
    if (s->stato == 0) { ridisegna_modulo(i); return; }  /* slot vuoto: c'e' il tasto CARICA, cambia tutto */
    su_rack();
    zone_si = 0; modulo_buf(i); zone_si = 1;          /* nel disegno (memoria): sullo schermo solo il riquadro del nome */
    if (!strato_libero()) { da_ridisegnare = 1; return; }
    pezzo_copia(X_NOME, y + 3, L_NOME, RIGA - 6);
    SetDrMd(win->RPort, JAM1);
    scrivi(X_NOME, y + 6, P_BIANCO, s->nome, L_NOME);
    if (s->stato == 2) sprintf(t, "%s  %s", s->marca, s->formato); else strcpy(t, s->msg);
    scrivi(X_NOME, y + 22, s->stato == 3 ? P_ROSSO : P_GRIGIO, t, L_NOME);
    UnlockLayerRom(win->WLayer);
}

/* il testo di un modulo, sopra l'immagine */
static void modulo_testo(int i)
{
    char t[120];
    struct Slot *s = &slot[i];
    int y = TESTA + i * (RIGA + SPAZIO);
    sprintf(t, "%02d", i + 1);
    scrivi(X_NUM, y + (RIGA - win->RPort->TxHeight) / 2, P_GRIGIO, t, 0);
    if (s->stato == 0) {
        scrivi_centro(X_NOME, y + 11, 200, 20, P_BIANCO, "+ CARICA PLUGIN");
    } else {
        scrivi(X_NOME, y + 6, P_BIANCO, s->nome, L_NOME);
        if (s->stato == 2) sprintf(t, "%s  %s", s->marca, s->formato);
        else               strcpy(t, s->msg);
        scrivi(X_NOME, y + 22, s->stato == 3 ? P_ROSSO : P_GRIGIO, t, L_NOME);
    }
    scrivi(X_MIDI + 20, y + 3, P_GRIGIO, "MIDI", 0);
    scrivi(X_ARNE + 20, y + 3, P_GRIGIO, uscita ? "AHI" : "ARNE", 0);    /* 0.26: con AHI c'e' scritto AHI */
    scrivi(X_VOL + 20, y + 3, P_GRIGIO, "VOL", 0);
    scrivi_centro(X_MIDI, y + 18, 18, 18, P_BIANCO, "<"); scrivi_centro(X_MIDI + 70, y + 18, 18, 18, P_BIANCO, ">");
    scrivi_centro(X_ARNE, y + 18, 18, 18, P_BIANCO, "<"); scrivi_centro(X_ARNE + 70, y + 18, 18, 18, P_BIANCO, ">");
    scrivi_centro(X_VOL, y + 18, 18, 18, P_BIANCO, "-");  scrivi_centro(X_VOL + 70, y + 18, 18, 18, P_BIANCO, "+");
    valore_testo(i, PZ_MIDI | PZ_ARNE | PZ_VOL);
    if (s->stato == 2) {
        scrivi_centro(X_MUTO, y + 11, 44, 20, s->muto ? P_AMBRA : P_BIANCO, "MUTE");
        scrivi_centro(X_GUI, y + 11, 36, 20, P_BIANCO, "GUI");
    }
    if (s->stato) scrivi_centro(X_TOGLI, y + 11, 20, 20, P_BIANCO, "x");
}

/* la riga in fondo: rete audio, MIDI, avvisi */
static void piede_testo(void)
{
    char t[120];
    int canali = 0, c, k;
    /* rete: un suono per ogni canale Arne usato */
    for (c = 4; c <= 15; c++) {
        if (cana_ok) { if ((cana >> c) & 1) canali++; continue; }
        for (k = 0; k < SLOT_MAX; k++) if (slot[k].stato == 2 && slot[k].arne == c) { canali++; break; }
    }
    if (uscita) {                                    /* AHI: un suono solo, alla frequenza scelta */
        for (k = 0, canali = 0; k < SLOT_MAX; k++) if (slot[k].stato == 2) canali = 1;
    }
    if (avviso[0]) strcpy(t, avviso);
    else if (uscita) sprintf(t, "Rete audio ~%ld KB/s (AHI %ld Hz)%s%s%s", canali ? (LONG)(ahi_freq * 4 / 1024) : 0L, (LONG)ahi_freq,
                           midi_stato[0] || midi_seriale ? "   -   " : "", midi_stato[0] ? midi_stato : (midi_seriale ? "MIDI:" : ""),
                           !midi_seriale ? "" : med_via ? " + MED (cavo)" : med_dati ? " + MED" : " + MED (aspetto OctaMED)");
    else           sprintf(t, "Rete audio ~%d KB/s (%d canali Arne)%s%s%s", canali * 188, canali,
                           midi_stato[0] || midi_seriale ? "   -   " : "", midi_stato[0] ? midi_stato : (midi_seriale ? "MIDI:" : ""),
                           !midi_seriale ? "" : med_via ? " + MED (cavo)" : med_dati ? " + MED" : " + MED (aspetto OctaMED)");
    /* la riga in fondo e' tutta per lo stato e gli avvisi; i crediti stanno a destra nella barra del progetto */
    scrivi(BORDO + 12, Y_PIEDE + (PIEDE - win->RPort->TxHeight) / 2, avviso[0] ? P_AMBRA : P_GRIGIO, t, W - 2 * BORDO - 24);
}

/* Ridisegna SOLO un modulo (e il piede): dopo un clic su MIDI/ARNE/VOL/MUTE il valore cambia subito,
 * senza aspettare il Mac e senza ridisegnare tutto il rack (richiesta dell'utente 06/12/2026: "il lag e' interessante"). */
static void ridisegna_modulo(int i)
{
    int y = TESTA + i * (RIGA + SPAZIO);
    if (!win || !buf || i >= SLOT_VIS) return;
    su_rack();
    zone_si = 0;
    modulo_buf(i);
    sfumato(BORDO, Y_PIEDE, W - 2 * BORDO, PIEDE, 0x26282B, 0x1A1B1E);
    zone_si = 1;
    if (!strato_libero()) { da_ridisegnare = 1; return; }
    __WritePixelArray(CyberGfxBase, buf, BORDO + 2, y, W * 3, win->RPort, win->BorderLeft + BORDO + 2, win->BorderTop + y,
                      W - 2 * BORDO - 4, RIGA, RECTFMT_RGB);
    __WritePixelArray(CyberGfxBase, buf, BORDO, Y_PIEDE, W * 3, win->RPort, win->BorderLeft + BORDO, win->BorderTop + Y_PIEDE,
                      W - 2 * BORDO, PIEDE, RECTFMT_RGB);
    SetDrMd(win->RPort, JAM1);
    modulo_testo(i);
    piede_testo();
    UnlockLayerRom(win->WLayer);
}

/* Solo la riga in fondo (avvisi, stato della rete): ~1/20 del rack. */
static void disegna_piede(void)
{
    if (!win || !buf) return;
    su_rack();
    zone_si = 0;
    sfumato(BORDO, Y_PIEDE, W - 2 * BORDO, PIEDE, 0x26282B, 0x1A1B1E);
    zone_si = 1;
    if (!strato_libero()) return;                    /* resta piede_rid: si riprova al giro dopo */
    __WritePixelArray(CyberGfxBase, buf, BORDO, Y_PIEDE, W * 3, win->RPort, win->BorderLeft + BORDO, win->BorderTop + Y_PIEDE,
                      W - 2 * BORDO, PIEDE, RECTFMT_RGB);
    SetDrMd(win->RPort, JAM1);
    piede_testo();
    piede_rid = 0;
    UnlockLayerRom(win->WLayer);
}

/* ---- AVVISI IN UNA FINESTRELLA SHELL (richiesta dell'utente 08/12/2026) ----
 * Scrive un processo a parte ("VSTRack avvisi"): se l'utente trascina la finestrella o la tiene ferma, chi aspetta e'
 * lui, non il rack (che deve leggere le note di OctaMED). Finestrella CON: larga quanto il primo messaggio, 4 righe,
 * sotto il rack, INACTIVE (non ruba la tastiera), AUTO+CLOSE (chiusa, si riapre al messaggio dopo).
 * Messaggi senza risposta (li libera il processo); quello vuoto con risposta = chiudi. */
struct MsgAvviso { struct Message m; char t[124]; };
static struct MsgPort *avv_porta = NULL;         /* del processo: la crea lui */
static struct Process *avv_proc = NULL;
static char avv_con[160];

static void processo_avvisi(void)
{
    struct MsgPort *p = CreateMsgPort();
    struct MsgAvviso *m;
    BPTR fh = 0;
    int fine = 0;
    avv_porta = p;
    Signal((struct Task *)FindTask(NULL)->tc_UserData, SIGBREAKF_CTRL_E);     /* "sono pronto" al rack */
    if (!p) return;
    while (!fine) {
        WaitPort(p);
        while ((m = (struct MsgAvviso *)GetMsg(p))) {
            if (!m->t[0]) { fine = 1; ReplyMsg(&m->m); continue; }
            if (!fh) fh = Open((STRPTR)avv_con, MODE_NEWFILE);
            if (fh) {
                struct DateStamp d;
                char r[150];
                DateStamp(&d);
                sprintf(r, "%02ld:%02ld:%02ld  %s\n", d.ds_Minute / 60, d.ds_Minute % 60, d.ds_Tick / TICKS_PER_SECOND, m->t);
                Write(fh, r, strlen(r));
            }
            FreeMem(m, sizeof(*m));
        }
    }
    if (fh) Close(fh);
    Forbid();
    avv_porta = NULL;
    while ((m = (struct MsgAvviso *)GetMsg(p))) FreeMem(m, sizeof(*m));
    DeleteMsgPort(p);                 /* il processo finisce dentro Forbid: il rack non lo vede a meta' */
}

static void manda_avviso_shell(const char *t)
{
    struct MsgAvviso *m;
    if (!avv_proc) {
        struct Screen *sc = win ? win->WScreen : NULL;
        int l = strlen(t) + 12, fw = win ? win->RPort->TxWidth : 8, fh = win ? win->RPort->TxHeight : 8;
        LONG w = l * fw + 40, h = fh * 4 + 24, x = win ? win->LeftEdge : 0, y = win ? win->TopEdge + win->Height + 2 : 0;
        if (w < 320) w = 320;
        if (sc) {
            if (w > sc->Width) w = sc->Width;
            if (x + w > sc->Width) x = sc->Width - w;
            if (y + h > sc->Height) y = (win ? win->TopEdge : sc->Height) - h - 2;
            if (y < sc->BarHeight + 1) y = sc->BarHeight + 1;
        }
        if (x < 0) x = 0;
        sprintf(avv_con, "CON:%ld/%ld/%ld/%ld/VSTRack - avvisi/AUTO/CLOSE/INACTIVE%s", x, y, w, h,
                mio_schermo ? "/SCREEN" NOME_SCHERMO : "");
        SetSignal(0, SIGBREAKF_CTRL_E);
        Forbid();
        if ((avv_proc = CreateNewProcTags(NP_Entry, (ULONG)processo_avvisi, NP_Name, (ULONG)"VSTRack avvisi",
                                          NP_StackSize, 8192, NP_Priority, 0, NP_Output, 0, NP_Input, 0,
                                          NP_WindowPtr, 0, TAG_DONE)))
            avv_proc->pr_Task.tc_UserData = FindTask(NULL);
        Permit();
        if (!avv_proc) return;
        Wait(SIGBREAKF_CTRL_E);                      /* la sua porta esiste (o e' fallita) */
        if (!avv_porta) { avv_proc = NULL; return; }
    }
    if (!avv_porta || !(m = AllocMem(sizeof(*m), MEMF_PUBLIC | MEMF_CLEAR))) return;
    m->m.mn_Length = sizeof(*m);
    strncpy(m->t, t, sizeof(m->t) - 1);
    if (!m->t[0]) strcpy(m->t, " ");
    PutMsg(avv_porta, &m->m);
}

static void chiudi_avvisi_shell(void)
{
    struct MsgAvviso m;
    struct MsgPort *r;
    if (!avv_proc || !avv_porta || !(r = CreateMsgPort())) return;
    memset(&m, 0, sizeof(m));
    m.m.mn_ReplyPort = r; m.m.mn_Length = sizeof(m);
    PutMsg(avv_porta, &m.m);
    WaitPort(r); GetMsg(r);
    while (avv_porta) Delay(1);                      /* il processo ha chiuso la sua finestrella */
    DeleteMsgPort(r);
    avv_proc = NULL;
}

/* Solo il tasto REC della barra (rosso mentre registra): all'inizio e alla fine della registrazione NON si ridisegna
 * tutto il rack (~1 MB), che fermerebbe la lettura di OctaMED proprio quando parte il REC. */
static int rec_tasto_rid = 0;
static void disegna_tasto_rec(void)
{
    int i;
    if (!win || !buf) return;
    for (i = 0; i < N_TASTI; i++) if (azione_tasto[i] == A_REC) break;
    if (i >= N_TASTI || !l_t[i]) { rec_tasto_rid = 0; da_ridisegnare = 1; return; }
    su_rack();
    if (!strato_libero()) return;                    /* resta rec_tasto_rid: si riprova al giro dopo */
    tasto(x_t[i], y_t[i], l_t[i], 18, reg_stato == 1);
    __WritePixelArray(CyberGfxBase, buf, x_t[i], y_t[i], W * 3, win->RPort, win->BorderLeft + x_t[i], win->BorderTop + y_t[i],
                      l_t[i], 18, RECTFMT_RGB);
    SetDrMd(win->RPort, JAM1);
    scrivi_centro(x_t[i], y_t[i], l_t[i], 18, reg_stato == 1 ? P_ROSSO : P_BIANCO, nome_tasto[i]);
    rec_tasto_rid = 0;
    UnlockLayerRom(win->WLayer);
}

/* SEZIONE BPM: [-] numero [+], chi comanda (INTERNO / ESTERNO) e CLOCK. Ambra = il rack, verde = il clock di fuori;
 * ESTERNO grigio = il clock e' fermo e si tiene il suo ultimo BPM */
static void bpm_buf(void)
{
    gruppo_valore(x_bpm, Y_PROG - 18, A_BPM_M, 0);
    zona_nuova(x_bpm + 20, Y_PROG, 48, 18, A_BPM_N, 0);
    rett(x_chi, Y_PROG, l_chi, 18, 0x101418); rilievo(x_chi, Y_PROG, l_chi, 18, 0x050607, 0x50545A);
    tasto(x_clock, Y_PROG, l_clock, 18, !tempo_solo_rack);
    zona_nuova(x_clock, Y_PROG, l_clock, 18, A_CLOCK, 0);
}
static void bpm_scritte(int q)                  /* 0.26: q = quali pezzi (BR_...); 8 = anche "-" "+" (disegno intero) */
{
    char t[16];
    int vivo = tempo_vivo && coll == 2;
    if (bpm_scrivo)                   sprintf(t, "%s_", bpm_testo);
    else if (!vivo)                   sprintf(t, "%d", bpm_rack);
    else if (tempo_decimi % 10)       sprintf(t, "%d.%d", tempo_decimi / 10, tempo_decimi % 10);
    else                              sprintf(t, "%d", tempo_decimi / 10);
    if (q & 8) { scrivi_centro(x_bpm, Y_PROG, 18, 18, P_BIANCO, "-"); scrivi_centro(x_bpm + 70, Y_PROG, 18, 18, P_BIANCO, "+"); }
    if (q & BR_NUM) scrivi_centro(x_bpm + 20, Y_PROG, 48, 18, bpm_scrivo ? P_BIANCO : vivo ? P_VERDE : P_AMBRA, t);
    if (q & BR_CHI) scrivi_centro(x_chi, Y_PROG, l_chi, 18, vivo ? (tempo_arriva ? P_VERDE : P_GRIGIO) : P_AMBRA, vivo ? "ESTERNO" : "INTERNO");
    if (q & BR_CLOCK) scrivi_centro(x_clock, Y_PROG, l_clock, 18, tempo_solo_rack ? P_GRIGIO : vivo && tempo_arriva ? P_VERDE : P_BIANCO, "CLOCK");
}
static void disegna_bpm(void)
{
    if (!win || !buf) return;
    if (!l_clock) { bpm_rid = 0; da_ridisegnare = 1; return; }      /* rack non ancora disegnato */
    su_rack();
    zone_si = 0; bpm_buf(); zone_si = 1;
    if (!strato_libero()) return;                    /* resta bpm_rid: si riprova al giro dopo */
    /* 0.26: si copiano SOLO i pezzi che cambiano, mai i tasti - + */
    if (bpm_rid & BR_NUM)   pezzo_copia(x_bpm + 20, Y_PROG, 48, 18);
    if (bpm_rid & BR_CHI)   pezzo_copia(x_chi, Y_PROG, l_chi, 18);
    if (bpm_rid & BR_CLOCK) pezzo_copia(x_clock, Y_PROG, l_clock, 18);
    SetDrMd(win->RPort, JAM1);
    bpm_scritte(bpm_rid);
    bpm_rid = 0;
    UnlockLayerRom(win->WLayer);
}

static int cpu_x0(void);                        /* 0.27: cpu.c */
static void cpu_buf(int xc, int w);
static void cpu_scritta(int xc, int w);
static void disegna_rack(void)
{
    int i, j;
    if (!win || !buf) return;
    su_rack();
    if (!strato_prova()) return;                     /* schermo bloccato: si riprova al prossimo giro */
    n_zone = 0;
    /* fondo e orecchie del rack */
    rett(0, 0, W, H, 0x1B1C1F);
    for (j = 0; j < 2; j++) {
        int x = j ? W - BORDO : 0;
        sfumato(x, 0, BORDO, H, 0x4A4D53, 0x34363B);
        rilievo(x, 0, BORDO, H, 0x6A6E75, 0x202226);
        for (i = 0; i < SLOT_VIS; i++) vite(x + BORDO / 2, TESTA + i * (RIGA + SPAZIO) + RIGA / 2);
    }
    /* testata: titolo e i due LED (Bridge, AGS) */
    sfumato(BORDO, 0, W - 2 * BORDO, TESTA - 4, 0x34373C, 0x222327);
    rilievo(BORDO, 0, W - 2 * BORDO, TESTA - 4, 0x575B62, 0x111214);
    cerchio(X_LED_BR, (TESTA - 4) / 2, 5, led_bridge() ? 0x139040 : 0x901818, led_bridge() ? 0x90FFB0 : 0xFF9090);
    cerchio(X_LED_AGS, (TESTA - 4) / 2, 5, led_ags() ? 0x139040 : 0x901818, led_ags() ? 0x90FFB0 : 0xFF9090);
    {   int xc = cpu_x0(), w = X_LED_BR - 16 - xc; if (w >= 40) cpu_buf(xc, w); }     /* 0.27: CPU e LED */
    /* moduli */
    for (i = 0; i < SLOT_VIS; i++) modulo_buf(i);
    /* piede */
    sfumato(BORDO, Y_PIEDE, W - 2 * BORDO, PIEDE, 0x26282B, 0x1A1B1E);
    /* barra del progetto */
    for (i = 0; i < BARRE; i++) {
        sfumato(BORDO, Y_BARRA + i * BARRA, W - 2 * BORDO, BARRA, 0x34373C, 0x222327);
        rilievo(BORDO, Y_BARRA + i * BARRA, W - 2 * BORDO, BARRA, 0x575B62, 0x111214);
    }
    misura_barra();
    for (i = 0; i < N_TASTI; i++) {
        int giu = (azione_tasto[i] == A_SALVA && spez_attesi != 0) || (azione_tasto[i] == A_REC && reg_stato == 1);
        tasto(x_t[i], y_t[i], l_t[i], 18, giu);         zona_nuova(x_t[i], y_t[i], l_t[i], 18, azione_tasto[i], 0);
    }

    bpm_buf();
    if (!strato_libero()) return;                    /* 0.23: bloccato proprio adesso: da_ridisegnare resta, si riprova */
    __WritePixelArray(CyberGfxBase, buf, 0, 0, W * 3, win->RPort, win->BorderLeft, win->BorderTop, W, H, RECTFMT_RGB);

    /* ---- testo ---- */
    SetDrMd(win->RPort, JAM1);
    {
        char t[120];
        scrivi(BORDO + 12, (TESTA - 4 - win->RPort->TxHeight) / 2, P_AMBRA, "AMIGA VST RACK", 0);
        {
            int yt = (TESTA - 4 - win->RPort->TxHeight) / 2;
            sprintf(t, "Bridge %s", led_bridge() ? ver_bridge : "");
            scrivi(X_LED_BR + 10, yt, led_bridge() ? P_BIANCO : P_GRIGIO, t, X_LED_AGS - X_LED_BR - 18);
            sprintf(t, "AGS %s", led_ags() ? ver_ags : "");
            scrivi(X_LED_AGS + 10, yt, led_ags() ? P_BIANCO : P_GRIGIO, t, 76);
            int yb = Y_PROG + (18 - win->RPort->TxHeight) / 2;
            for (i = 0; i < N_TASTI; i++)
                scrivi_centro(x_t[i], y_t[i], l_t[i], 18, azione_tasto[i] == A_REC && reg_stato == 1 ? P_ROSSO : P_BIANCO, nome_tasto[i]);
            if (progetto[0]) {
                strncpy(t, FilePart(progetto), sizeof(t) - 1); t[sizeof(t) - 1] = 0;
                if (finisce_vstrack(t)) t[strlen(t) - 8] = 0;              /* il nome senza .vstrack */
                scrivi(X_PROGETTO, yb, P_AMBRA, t, x_eti_bpm - 12 - X_PROGETTO);
            } else scrivi(X_PROGETTO, yb, P_GRIGIO, "(nessun progetto)", x_eti_bpm - 12 - X_PROGETTO);
            scrivi(x_eti_bpm, yb, P_GRIGIO, "BPM", 0);
            bpm_scritte(BR_TUTTO | 8);
        }
        for (i = 0; i < SLOT_VIS; i++) modulo_testo(i);
        piede_testo();
        {   /* 0.27: al posto dei crediti (ora nel titolo della finestra) la CPU dell'Amiga */
            int xc = cpu_x0(), w = X_LED_BR - 16 - xc;
            if (w >= 40) cpu_scritta(xc, w);
        }
    }
    da_ridisegnare = 0;
    bpm_rid = 0;
    led_da_rifare = 0;                               /* i LED sono appena stati disegnati tutti */
    memset(pezzi_rid, 0, sizeof(pezzi_rid));         /* 0.26: e i pezzi dei moduli */
    UnlockLayerRom(win->WLayer);
}

/* ======================================================================================================
 * ELENCO DEI PLUGIN (finestra a parte): si scrive per cercare, frecce/rotella per scorrere, clic = carica
 * ====================================================================================================== */
#define EW       560
#define EH       440
#define E_TESTA  26
#define E_RIGA   18
#define E_RIGHE  ((EH - E_TESTA - 22) / E_RIGA)
#define GRUPPI_MAX 2000
/* barra di scorrimento a destra (regola dell'utente 06/12/2026: non tutti hanno la rotella) */
#define SB       14
#define X_SB     (EW - SB - 2)
#define Y_SB     E_TESTA
#define H_SB     (E_RIGHE * E_RIGA)

/* L'elenco arriva dal Bridge gia' in ordine: sezioni AU, VST, VST3; dentro per marca, poi per nome.
 * Righe dell'elenco: sezione (apri/chiudi), marca (apri/chiudi), plugin (clic = carica). Con "Cerca" si vedono
 * solo i plugin che corrispondono, con le loro marche aperte. (richiesta dell'utente 06/12/2026) */
enum { R_SEZ, R_MARCA, R_PLUG };
struct Gruppo { UWORD primo, quanti; UBYTE fmt, aperto; };
struct Riga { UBYTE tipo; UWORD idx; };

static struct Window *ewin = NULL;
static int   e_slot = 0;                 /* lo slot che riceve il plugin */
static char  filtro[40];
static struct Gruppo gruppo[GRUPPI_MAX];
static int   n_gruppi = 0;
static UBYTE sez_aperta[4] = {1, 1, 1, 1};
static struct Riga riga[EFF_MAX + GRUPPI_MAX + 4];
static int   n_righe = 0, e_primo = 0, e_sel = 0;
static char  e_titolo[60];
static int   sb_trascina = -1;           /* >= 0: si trascina la barra; e' la distanza dal punto preso all'inizio della manopola */
static const char *nome_sez[4] = {"VST3", "VST", "AU", "Altri"};    /* per codice formato: 0 VST3, 1 VST, 2 AU */

static int contiene(const char *s, const char *f)          /* f dentro s, senza maiuscole */
{
    int i, j;
    if (!*f) return 1;
    for (i = 0; s[i]; i++) {
        for (j = 0; f[j] && s[i + j]; j++) {
            char a = s[i + j], b = f[j];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) break;
        }
        if (!f[j]) return 1;
    }
    return 0;
}

static int stessa_marca(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return *a == *b;
}

/* gruppi = pezzi consecutivi con lo stesso formato e la stessa marca (l'elenco arriva ordinato) */
static void fai_gruppi(void)
{
    LONG i;
    n_gruppi = 0;
    for (i = 0; i < n_plug; i++) {
        struct Gruppo *g = n_gruppi ? &gruppo[n_gruppi - 1] : NULL;
        if (g && g->fmt == plug[i].fmt && stessa_marca(plug[g->primo].marca, plug[i].marca)) { g->quanti++; continue; }
        if (n_gruppi >= GRUPPI_MAX) break;
        g = &gruppo[n_gruppi++];
        g->primo = (UWORD)i; g->quanti = 1; g->fmt = plug[i].fmt < 4 ? plug[i].fmt : 3; g->aperto = 0;
    }
}

static void riga_nuova(int tipo, int idx)
{
    if (n_righe < (int)(sizeof(riga) / sizeof(riga[0]))) { riga[n_righe].tipo = (UBYTE)tipo; riga[n_righe].idx = (UWORD)idx; n_righe++; }
}

static int passa(LONG i)
{
    return contiene(plug[i].nome, filtro) || contiene(plug[i].marca, filtro);
}

static void fai_righe(void)
{
    int g, k, fmt_prima = -1;
    n_righe = 0;
    for (g = 0; g < n_gruppi; g++) {
        struct Gruppo *q = &gruppo[g];
        int quanti = 0;
        if (filtro[0]) {
            for (k = 0; k < q->quanti; k++) if (passa(q->primo + k)) quanti++;
            if (!quanti) continue;
        }
        if (q->fmt != fmt_prima) { riga_nuova(R_SEZ, q->fmt); fmt_prima = q->fmt; }
        if (!filtro[0] && !sez_aperta[q->fmt]) continue;
        riga_nuova(R_MARCA, g);
        if (filtro[0] || q->aperto)
            for (k = 0; k < q->quanti; k++) if (!filtro[0] || passa(q->primo + k)) riga_nuova(R_PLUG, q->primo + k);
    }
    if (e_sel >= n_righe) e_sel = n_righe ? n_righe - 1 : 0;
    if (e_sel < e_primo) e_primo = e_sel;
    if (e_sel >= e_primo + E_RIGHE) e_primo = e_sel - E_RIGHE + 1;
    if (e_primo < 0) e_primo = 0;
}

static void e_scrivi(int x, int y, int p, const char *t, int largo)
{
    struct RastPort *rp = ewin->RPort;
    struct TextExtent te;
    ULONG l = strlen(t), n;
    if (!l) return;
    n = largo > 0 ? TextFit(rp, (STRPTR)t, l, &te, NULL, 1, largo, 200) : l;
    SetAPen(rp, penna[p] >= 0 ? penna[p] : 1);
    Move(rp, ewin->BorderLeft + x, ewin->BorderTop + y + rp->TxBaseline);
    Text(rp, (STRPTR)t, n);
}

static int conta_sez(int fmt)
{
    int g, n = 0;
    for (g = 0; g < n_gruppi; g++) if (gruppo[g].fmt == fmt) n += gruppo[g].quanti;
    return n;
}

/* manopola della barra: dove comincia e quanto e' alta (in pixel dentro la barra) */
static void sb_manopola(int *y0, int *h)
{
    int tot = n_righe > E_RIGHE ? n_righe : E_RIGHE, scorri = n_righe - E_RIGHE;
    *h = H_SB * E_RIGHE / tot;
    if (*h < 16) *h = 16;
    if (*h > H_SB) *h = H_SB;
    *y0 = scorri > 0 ? (H_SB - *h) * e_primo / scorri : 0;
}

/* la vista comincia da 'primo'; la riga scelta resta dentro la vista */
static void sb_vai(int primo)
{
    int massimo = n_righe - E_RIGHE;
    if (primo > massimo) primo = massimo;
    if (primo < 0) primo = 0;
    e_primo = primo;
    if (e_sel < e_primo) e_sel = e_primo;
    if (e_sel >= e_primo + E_RIGHE) e_sel = e_primo + E_RIGHE - 1;
    if (e_sel >= n_righe) e_sel = n_righe ? n_righe - 1 : 0;
}

static void disegna_barra(void)
{
    struct RastPort *rp = ewin->RPort;
    int x = ewin->BorderLeft + X_SB, y = ewin->BorderTop + Y_SB, y0, h;
    LONG chiara = penna[P_GRIGIO] >= 0 ? penna[P_GRIGIO] : 2;
    sb_manopola(&y0, &h);
    SetAPen(rp, chiara);                                   /* binario: solo il contorno */
    Move(rp, x, y); Draw(rp, x + SB - 1, y); Draw(rp, x + SB - 1, y + H_SB - 1); Draw(rp, x, y + H_SB - 1); Draw(rp, x, y);
    if (n_righe > E_RIGHE || sb_trascina >= 0) {
        SetAPen(rp, sb_trascina >= 0 ? (penna[P_AMBRA] >= 0 ? penna[P_AMBRA] : 3) : chiara);
        RectFill(rp, x + 2, y + y0 + 2, x + SB - 3, y + y0 + h - 3);
    }
}

static void disegna_elenco(void)
{
    struct RastPort *rp;
    char t[100];
    int i;
    if (!ewin) return;
    rp = ewin->RPort;
    SetDrMd(rp, JAM1);
    SetAPen(rp, penna[P_SCURO] >= 0 ? penna[P_SCURO] : 1);
    RectFill(rp, ewin->BorderLeft, ewin->BorderTop, ewin->BorderLeft + EW - 1, ewin->BorderTop + EH - 1);
    sprintf(t, "Cerca: %s_", filtro);
    e_scrivi(8, 5, P_AMBRA, t, 0);
    if (!elenco_pronto) {
        e_scrivi(8, E_TESTA + 4, P_GRIGIO, coll != 2 ? "Bridge non collegato" : e_eff ?
                 "Chiedo l'elenco degli effetti al Bridge (serve il Bridge 0.9)..." : "Chiedo l'elenco al Bridge...", 0);
    } else {
        sprintf(t, e_eff ? "%ld effetti" : "%ld strumenti", (long)n_plug);
        e_scrivi(EW - 8 - TextLength(rp, (STRPTR)t, strlen(t)), 5, P_GRIGIO, t, 0);
        for (i = 0; i < E_RIGHE && e_primo + i < n_righe; i++) {
            struct Riga *r = &riga[e_primo + i];
            int y = E_TESTA + i * E_RIGA, sel = e_primo + i == e_sel;
            if (sel) {
                SetAPen(rp, penna[P_GRIGIO] >= 0 ? penna[P_GRIGIO] : 2);
                RectFill(rp, ewin->BorderLeft + 2, ewin->BorderTop + y, ewin->BorderLeft + X_SB - 3, ewin->BorderTop + y + E_RIGA - 2);
            }
            if (r->tipo == R_SEZ) {
                sprintf(t, "%s %s  (%d)", (filtro[0] || sez_aperta[r->idx]) ? "-" : "+", nome_sez[r->idx], conta_sez(r->idx));
                e_scrivi(8, y + 2, sel ? P_SCURO : P_AMBRA, t, X_SB - 12);
            } else if (r->tipo == R_MARCA) {
                struct Gruppo *g = &gruppo[r->idx];
                const char *m = plug[g->primo].marca[0] ? plug[g->primo].marca : "(senza marca)";
                sprintf(t, "%s %.60s  (%d)", (filtro[0] || g->aperto) ? "-" : "+", m, (int)g->quanti);
                e_scrivi(28, y + 2, sel ? P_SCURO : P_BIANCO, t, X_SB - 32);
            } else {
                e_scrivi(52, y + 2, sel ? P_SCURO : P_GRIGIO, plug[r->idx].nome, X_SB - 56);
            }
        }
        disegna_barra();
    }
    e_scrivi(8, EH - 18, P_GRIGIO, "Scrivi per cercare  -  Invio o clic carica  -  Esc chiude", EW - 16);
    lista_cambiata = 0;
}

static void chiudi_elenco(void)
{
    if (ewin) { el_x = ewin->LeftEdge; el_y = ewin->TopEdge; CloseWindow(ewin); ewin = NULL; }   /* si riapre li' */
}

static void apri_elenco(int n)
{
    struct Screen *scr;
    chiudi_elenco();
    e_slot = n; filtro[0] = 0; e_primo = e_sel = 0; sb_trascina = -1;
    n_righe = 0; n_gruppi = 0;
    e_eff = n >= EFF_BASE;
    if (e_eff) {                                             /* effetti: ~3700, si chiedono una volta sola */
        if (!plug_e && !(plug_e = AllocVec(sizeof(struct Plug) * EFF_MAX, MEMF_ANY | MEMF_CLEAR))) {
            avvisa("Memoria insufficiente per l'elenco degli effetti"); return;
        }
        if (!pronto_e && !chiesti_e) { n_e = 0; manda("ELEF", NULL, 0); chiesti_e = 1; }
        sprintf(e_titolo, "FX riga %d: scegli l'effetto %d", (n - EFF_BASE) / POSTI_MIX + 1, (n - EFF_BASE) % POSTI_MIX + 1);
    } else {
        pronto_s = 0; n_s = 0;
        manda("ELEN", NULL, 0);                              /* sempre fresco: i plugin possono cambiare */
        sprintf(e_titolo, "Scegli il plugin per lo slot %02d", n + 1);
    }
    vista_elenco();
    if (elenco_pronto) { fai_gruppi(); fai_righe(); }
    if (!(scr = blocca_schermo())) return;
    ewin = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr,
        WA_Left, el_x >= 0 ? el_x : (win ? win->LeftEdge + 40 : 40), WA_Top, el_y >= 0 ? el_y : (win ? win->TopEdge + 30 : 30),
        WA_InnerWidth, EW, WA_InnerHeight, EH,
        WA_Title, (ULONG)e_titolo,
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
        WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_SmartRefresh, TRUE, WA_AutoAdjust, TRUE,
        WA_ReportMouse, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_VANILLAKEY | IDCMP_RAWKEY | IDCMP_MOUSEMOVE,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    disegna_elenco();
}

/* Invio o clic sulla riga scelta: apre/chiude sezione o marca, oppure carica il plugin. 1 = finestra chiusa */
static int usa_riga(void)
{
    struct Riga *r;
    if (!elenco_pronto || e_sel >= n_righe) return 0;
    r = &riga[e_sel];
    if (r->tipo == R_PLUG) {
        carica(e_slot, plug[r->idx].id);
        chiudi_elenco();
        return 1;
    }
    if (!filtro[0]) {
        if (r->tipo == R_SEZ) sez_aperta[r->idx] = !sez_aperta[r->idx];
        else                  gruppo[r->idx].aperto = !gruppo[r->idx].aperto;
        fai_righe();
        disegna_elenco();
    }
    return 0;
}

static void eventi_elenco(void)
{
    struct IntuiMessage *im;
    int chiudi = 0, cambiato = 0, filtro_cambiato = 0, vista = 0;
    if (!ewin) return;
    while ((im = (struct IntuiMessage *)GetMsg(ewin->UserPort))) {
        ULONG cl = im->Class;
        UWORD code = im->Code;
        int y = im->MouseY - ewin->BorderTop, x = im->MouseX - ewin->BorderLeft;
        ReplyMsg((struct Message *)im);
        if (cl == IDCMP_CLOSEWINDOW) chiudi = 1;
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTUP && sb_trascina >= 0) { sb_trascina = -1; vista = 1; }
        else if (cl == IDCMP_MOUSEMOVE && sb_trascina >= 0) {
            int y0, h, scorri = n_righe - E_RIGHE;
            sb_manopola(&y0, &h);
            if (scorri > 0 && H_SB > h) sb_vai(((y - Y_SB - sb_trascina) * scorri + (H_SB - h) / 2) / (H_SB - h));
            vista = 1;
        }
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN && x >= X_SB && x < X_SB + SB && y >= Y_SB && y < Y_SB + H_SB) {
            int y0, h;
            sb_manopola(&y0, &h);
            if (n_righe <= E_RIGHE) continue;
            if (y - Y_SB < y0)          sb_vai(e_primo - E_RIGHE);       /* sopra la manopola: una pagina su */
            else if (y - Y_SB >= y0 + h) sb_vai(e_primo + E_RIGHE);      /* sotto: una pagina giu' */
            else sb_trascina = y - Y_SB - y0;                            /* sulla manopola: si trascina */
            vista = 1;
        }
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN && x < X_SB && y >= E_TESTA && y < E_TESTA + E_RIGHE * E_RIGA) {
            int r = e_primo + (y - E_TESTA) / E_RIGA;
            if (r < n_righe) { e_sel = r; if (usa_riga()) return; disegna_elenco(); }
        } else if (cl == IDCMP_VANILLAKEY) {
            int l = strlen(filtro);
            if (code == 27) chiudi = 1;
            else if (code == 13) { if (usa_riga()) return; }
            else if (code == 8) { if (l) filtro[l - 1] = 0; e_sel = e_primo = 0; filtro_cambiato = 1; }
            else if (code >= 32 && code < 127 && l < (int)sizeof(filtro) - 1) {
                filtro[l] = (char)code; filtro[l + 1] = 0; e_sel = e_primo = 0; filtro_cambiato = 1;
            }
        } else if (cl == IDCMP_RAWKEY && !(code & 0x80)) {
            if (code == 0x4C && e_sel > 0) e_sel--;                         /* freccia su */
            else if (code == 0x4D && e_sel + 1 < n_righe) e_sel++;          /* freccia giu' */
            else if (code == 0x7A) { e_sel -= 3; if (e_sel < 0) e_sel = 0; }                 /* rotella */
            else if (code == 0x7B) { e_sel += 3; if (e_sel >= n_righe) e_sel = n_righe ? n_righe - 1 : 0; }
            cambiato = 1;
        }
    }
    if (chiudi) { chiudi_elenco(); return; }
    if (filtro_cambiato || cambiato) { fai_righe(); disegna_elenco(); }
    else if (vista) disegna_elenco();                       /* barra: la vista si e' spostata, fai_righe la riporterebbe indietro */
}

/* ======================================================================================================
 * MIXER (finestra a parte, VSTRack 0.16)
 * ====================================================================================================== */
#include "mixer.c"
#include "fader.c"
#include "registra.c"
#include "cpu.c"

/* ======================================================================================================
 * PREFERENZE E POSIZIONI DELLE FINESTRE
 * ====================================================================================================== */
static void leggi_prefs(void)
{
    char riga[300], *v;
    BPTR h = Open("ENV:VSTRack.prefs", MODE_OLDFILE);
    if (!h) h = Open("ENVARC:VSTRack.prefs", MODE_OLDFILE);
    if (!h) return;
    while (FGets(h, riga, sizeof(riga))) {
        int l = strlen(riga);
        LONG n;
        while (l && (riga[l - 1] == '\n' || riga[l - 1] == '\r')) riga[--l] = 0;
        if (!(v = strchr(riga, '='))) continue;
        *v++ = 0;
        if (!strcmp(riga, "BRIDGE"))   { strncpy(testo_mac, v, sizeof(testo_mac) - 1); testo_mac[sizeof(testo_mac) - 1] = 0; }
        else if (!strcmp(riga, "PORTA"))    { if (StrToLong(v, &n) > 0 && n > 0 && n < 65536) porta_regia = (UWORD)n; }
        else if (!strcmp(riga, "EDITOR"))   { if (*v) { strncpy(editor, v, sizeof(editor) - 1); editor[sizeof(editor) - 1] = 0; } }
        else if (!strcmp(riga, "PROGETTI")) { if (*v) { strncpy(dir_progetti, v, sizeof(dir_progetti) - 1); dir_progetti[sizeof(dir_progetti) - 1] = 0; } }
        else if (!strcmp(riga, "MIDI_LIB")) midi_lib = !strcmp(v, "NESSUNA") ? LIB_NESSUNA : !strcmp(v, "ALTRA") ? LIB_ALTRA : LIB_CAMD;
        else if (!strcmp(riga, "MIDI_LIB_NOME")) { if (*v) { strncpy(midi_lib_nome, v, sizeof(midi_lib_nome) - 1); midi_lib_nome[sizeof(midi_lib_nome) - 1] = 0; } }
        else if (!strcmp(riga, "SCHERMO"))  schermo_proprio = !strcmp(v, "PROPRIO");
        else if (!strcmp(riga, "MIDI_SERIALE")) midi_seriale = (*v == '1');
        else if (!strcmp(riga, "MED_VIA"))      med_via = !strcmp(v, "CAVO");
        else if (!strcmp(riga, "MED_CLOCK"))    med_clock = strcmp(v, "NO") != 0;
        else if (!strcmp(riga, "USCITA"))       uscita = !strcmp(v, "AHI");
        else if (!strcmp(riga, "AHI_MODO"))     { ULONG x = 0; char *q = v; while (*q) { int d = *q >= '0' && *q <= '9' ? *q - '0' : (*q | 32) >= 'a' && (*q | 32) <= 'f' ? (*q | 32) - 'a' + 10 : -1; if (d < 0) break; x = x * 16 + d; q++; } ahi_modo = x; }
        else if (!strcmp(riga, "RETE_VELOCE"))  rete_veloce = (*v != '0');
        else if (!strcmp(riga, "TEMPO_DA"))     tempo_solo_rack = !strcmp(v, "RACK");
        else if (!strcmp(riga, "AVVISI_IN"))    avvisi_shell = !strcmp(v, "SHELL");
        else if (!strcmp(riga, "RISERVA"))      { int k; for (k = 0; k < RIS_N; k++) if (!strcmp(v, riserva_nome[k])) riserva = k; }
        else if (!strcmp(riga, "REG_FORMATO"))  reg_formato = !strcmp(v, "AIFF");
        else if (!strcmp(riga, "REG_DOVE"))     reg_dove = !strcmp(v, "AMIGA");
        else if (!strcmp(riga, "REG_MAC"))      { strncpy(reg_mac, v, sizeof(reg_mac) - 1); reg_mac[sizeof(reg_mac) - 1] = 0; }
        else if (!strcmp(riga, "REG_AMIGA"))    { strncpy(reg_amiga, v, sizeof(reg_amiga) - 1); reg_amiga[sizeof(reg_amiga) - 1] = 0; }
        else if (!strcmp(riga, "MIDI_IN"))  { strncpy(midi_in, v, sizeof(midi_in) - 1); midi_in[sizeof(midi_in) - 1] = 0; }
        else if (StrToLong(v, &n) > 0) {
            if (!strcmp(riga, "AHI_FREQ")) { if (n >= 8000 && n <= 96000) ahi_freq = (ULONG)n; }
            else if (!strcmp(riga, "BPM")) { if (n >= 20 && n <= 300) bpm_rack = (int)n; }
            else if (!strcmp(riga, "RACK_X")) rack_x = n;       else if (!strcmp(riga, "RACK_Y")) rack_y = n;
            else if (!strcmp(riga, "ELENCO_X")) el_x = n;  else if (!strcmp(riga, "ELENCO_Y")) el_y = n;
            else if (!strcmp(riga, "FINESTRA_X")) fin_x = n; else if (!strcmp(riga, "FINESTRA_Y")) fin_y = n;
            else if (!strcmp(riga, "MIXER_X")) mix_x = n;  else if (!strcmp(riga, "MIXER_Y")) mix_y = n;
            else if (!strcmp(riga, "FADER_X")) fad_x = n;  else if (!strcmp(riga, "FADER_Y")) fad_y = n;
            else if (!strcmp(riga, "REGISTRA_X")) reg_x = n; else if (!strcmp(riga, "REGISTRA_Y")) reg_y = n;
        }
    }
    Close(h);
}

static int scrivi_prefs(const char *nome)
{
    static char t[720];                 /* editor 200 + cartella 256 + il resto: 320 non bastavano */
    BPTR h = Open((STRPTR)nome, MODE_NEWFILE);
    if (!h) return 0;
    sprintf(t, "BRIDGE=%s\nPORTA=%ld\nEDITOR=%s\nPROGETTI=%s\nMIDI_LIB=%s\nMIDI_IN=%s\nMIDI_SERIALE=%d\nMED_VIA=%s\nRETE_VELOCE=%d\nRISERVA=%s\nUSCITA=%s\nAHI_MODO=%08lx\nAHI_FREQ=%lu\n", testo_mac,
            (long)porta_regia, editor, dir_progetti, midi_lib == LIB_NESSUNA ? "NESSUNA" : midi_lib == LIB_ALTRA ? "ALTRA" : "CAMD", midi_in, midi_seriale, med_via ? "CAVO" : "MEMORIA", rete_veloce, riserva_nome[riserva], uscita ? "AHI" : "ARNE", ahi_modo, ahi_freq);
    FPuts(h, t);
    sprintf(t, "RACK_X=%ld\nRACK_Y=%ld\nELENCO_X=%ld\nELENCO_Y=%ld\nFINESTRA_X=%ld\nFINESTRA_Y=%ld\nMIXER_X=%ld\nMIXER_Y=%ld\n",
            (long)rack_x, (long)rack_y, (long)el_x, (long)el_y, (long)fin_x, (long)fin_y, (long)mix_x, (long)mix_y);
    FPuts(h, t);
    sprintf(t, "REG_FORMATO=%s\nREG_DOVE=%s\nREG_MAC=%s\nREG_AMIGA=%s\nREGISTRA_X=%ld\nREGISTRA_Y=%ld\nAVVISI_IN=%s\n", reg_formato ? "AIFF" : "WAV",
            reg_dove ? "AMIGA" : "MAC", reg_mac, reg_amiga, (long)reg_x, (long)reg_y, avvisi_shell ? "SHELL" : "PIEDE");
    FPuts(h, t);
    sprintf(t, "MIDI_LIB_NOME=%s\nSCHERMO=%s\nFADER_X=%ld\nFADER_Y=%ld\nBPM=%d\nTEMPO_DA=%s\nMED_CLOCK=%s\n", midi_lib_nome, schermo_proprio ? "PROPRIO" : "WB",
            (long)fad_x, (long)fad_y, bpm_rack, tempo_solo_rack ? "RACK" : "CLOCK", med_clock ? "SI" : "NO");
    FPuts(h, t);
    Close(h);
    return 1;
}

static void salva_prefs_zitto(void)      /* senza avviso nel piede (scelte del MIXER) */
{
    scrivi_prefs("ENV:VSTRack.prefs");
    scrivi_prefs("ENVARC:VSTRack.prefs");
}

static void salva_prefs(void)
{
    int ok = scrivi_prefs("ENV:VSTRack.prefs");               /* ENV: subito (RackFinestra la legge da li') */
    ok &= scrivi_prefs("ENVARC:VSTRack.prefs");               /* ENVARC: resta dopo il riavvio */
    avvisa(ok ? "Preferenze salvate" : "Non riesco a scrivere VSTRack.prefs in ENV: o ENVARC:");
}

/* dove sta adesso la finestra del plugin (RackFinestra, un altro programma): la si cerca fra le finestre dello schermo */
static void posizione_finestra_plugin(void)
{
    struct Task *t;
    struct Window *w;
    ULONG lock;
    Forbid(); t = FindTask("RackFinestra"); Permit();
    if (!t || !win) return;
    lock = LockIBase(0);
    for (w = win->WScreen->FirstWindow; w; w = w->NextWindow)
        if (w->UserPort && w->UserPort->mp_SigTask == t) { fin_x = w->LeftEdge; fin_y = w->TopEdge; break; }
    UnlockIBase(lock);
}

static void salva_posizioni(void)
{
    if (win) { rack_x = win->LeftEdge; rack_y = win->TopEdge; }
    if (ewin) { el_x = ewin->LeftEdge; el_y = ewin->TopEdge; }
    if (mwin) { mix_x = mwin->LeftEdge; mix_y = mwin->TopEdge; }
    if (fwin) { fad_x = fwin->LeftEdge; fad_y = fwin->TopEdge; }
    if (rwin) { reg_x = rwin->LeftEdge; reg_y = rwin->TopEdge; }
    posizione_finestra_plugin();
    salva_prefs();
    avvisa("Posizione delle finestre salvata");
}

static void posizioni_di_serie(void)
{
    rack_x = rack_y = el_x = el_y = fin_x = fin_y = mix_x = mix_y = reg_x = reg_y = fad_x = fad_y = -1;
    salva_prefs();
    avvisa("Posizioni di serie: valgono alla prossima apertura");
}

/* ======================================================================================================
 * INGRESSO MIDI (richiesta dell'utente 06/12/2026): una tastiera collegata all'Amiga suona i plugin.
 * VSTRack ascolta un cluster CAMD e manda i messaggi al Bridge sulla regia ("MIDI" + messaggi completi).
 * Cosi' non serve il driver CAMD "udp" di prova (amiditools, GPL), che non entra nel Rack.
 * ====================================================================================================== */
#define CLUSTER_MAX 16
static char  cluster[CLUSTER_MAX][64];
static int   n_cluster = 0;
static struct MidiNode *mnodo = NULL;
static struct MidiLink *mlink = NULL;    /* dalla tastiera (ingresso scelto) */
static struct MidiLink *mlink_nostro = NULL;   /* dai programmi (OctaMED...): cluster "VSTRack" */
static BYTE  midisig = -1;                /* 0.25: libreria, nodo, collegamenti e segnale sono TUTTI del lavoratore delle note */
static volatile int nl_vivo = 0, nl_cambiato = 0;/* dal lavoratore: vivo; OctaMED o MIDI cambiati (piede da rifare) */
static volatile int nl_midi_rifai = 0;   /* dal ciclo principale: riapri CAMD con le scelte di adesso */
static volatile int nl_midi_ok = 0;      /* dal lavoratore: la libreria e' aperta (gli ingressi si possono elencare) */
static volatile int nl_midi_fatto = 0;   /* dal lavoratore: finito di aprire (menu da rifare) */

/* confronto "naturale": mmp.in.2 prima di mmp.in.10 (richiesta dell'utente: ingressi in ordine, per non sbagliare) */
static int confronta_nomi(const char *a, const char *b)
{
    while (*a && *b) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
            LONG x = 0, y = 0;
            while (*a >= '0' && *a <= '9') x = x * 10 + (*a++ - '0');
            while (*b >= '0' && *b <= '9') y = y * 10 + (*b++ - '0');
            if (x != y) return x < y ? -1 : 1;
            continue;
        }
        {
            char p = *a, q = *b;
            if (p >= 'A' && p <= 'Z') p += 32;
            if (q >= 'A' && q <= 'Z') q += 32;
            if (p != q) return p < q ? -1 : 1;
        }
        a++; b++;
    }
    return *a ? 1 : (*b ? -1 : 0);
}

#define CLUSTER_NOSTRO "VSTRack"         /* ingresso fisso per OctaMED e gli altri programmi: si sceglie come USCITA li' */

static void elenca_cluster(void)
{
    struct Library *b = NULL;
    APTR lock;
    struct MidiCluster *mc;
    int corta, i, c_e = 0;
    n_cluster = 0;
    if (midi_lib == LIB_NESSUNA) return;
    /* 0.25: solo se il lavoratore l'ha gia' aperta (qui OpenLibrary conta e basta): la finestra non aspetta mai un driver */
    if (nl_midi_ok) b = apri_lib_midi(&corta);
    if (b) lock = __LockCAMD(b, CD_Linkages);
    if (b) for (mc = __NextCluster(b, NULL); mc && n_cluster < CLUSTER_MAX; mc = __NextCluster(b, mc)) {
        if (!mc->mcl_Node.ln_Name || !strcmp(mc->mcl_Node.ln_Name, CLUSTER_NOSTRO)) continue;
        strncpy(cluster[n_cluster], mc->mcl_Node.ln_Name, 63); cluster[n_cluster][63] = 0;
        n_cluster++;
    }
    if (b) { __UnlockCAMD(b, lock); CloseLibrary(b); }
    for (i = 0; i < n_cluster; i++) if (!strcmp(cluster[i], midi_in)) c_e = 1;
    if (midi_in[0] && !c_e && n_cluster < CLUSTER_MAX) strcpy(cluster[n_cluster++], midi_in);   /* scelto ma non c'e' ancora */
    {   /* in ordine (pochi nomi: basta lo scambio semplice) */
        int j;
        char t[64];
        for (i = 0; i < n_cluster; i++)
            for (j = i + 1; j < n_cluster; j++)
                if (confronta_nomi(cluster[j], cluster[i]) < 0) { strcpy(t, cluster[i]); strcpy(cluster[i], cluster[j]); strcpy(cluster[j], t); }
    }
}

/* ---- da qui a apri_midi: gira SOLO nel lavoratore delle note (0.25) ---- */
static void chiudi_midi(void)
{
    nl_midi_ok = 0;
    if (mlink) { __RemoveMidiLink(CamdBase, mlink); mlink = NULL; }
    if (mlink_nostro) { __RemoveMidiLink(CamdBase, mlink_nostro); mlink_nostro = NULL; }
    if (mnodo) { __DeleteMidi(CamdBase, mnodo); mnodo = NULL; }
    if (midisig >= 0) { FreeSignal(midisig); midisig = -1; }
    if (CamdBase) { CloseLibrary(CamdBase); CamdBase = NULL; }
}
static void midi_dillo(const char *t) { Forbid(); strcpy(midi_stato, t); Permit(); }    /* lo legge il piede */

static void apri_midi(void)
{
    struct TagItem tn[5], tl[3];
    static char in[64], st[80], lib[64];                 /* static: fuori dalla pila del lavoratore */
    int corta, nessuna;
    chiudi_midi();
    Forbid();                                            /* le scelte le cambia il ciclo principale */
    strcpy(in, midi_in); strcpy(lib, nome_lib_midi()); nessuna = midi_lib == LIB_NESSUNA;
    Permit();
    midi_dillo("");
    if (nessuna) return;                                 /* con CAMD il nodo c'e' sempre: l'ingresso "VSTRack" resta aperto */
    midi_dillo("MIDI: si apre...");
    nl_cambiato = 1;
    if (!(CamdBase = apri_lib_midi(&corta))) {
        sprintf(st, corta ? "MIDI: %.36s non e' come camd" : "MIDI: manca %.40s", lib); midi_dillo(st); return;
    }
    if ((midisig = AllocSignal(-1)) < 0) { chiudi_midi(); midi_dillo("MIDI: manca un segnale"); return; }
    tn[0].ti_Tag = MIDI_Name;       tn[0].ti_Data = (ULONG)"VSTRack";
    tn[1].ti_Tag = MIDI_RecvSignal; tn[1].ti_Data = midisig;
    tn[2].ti_Tag = MIDI_MsgQueue;   tn[2].ti_Data = 512;
    tn[3].ti_Tag = MIDI_SysExSize;  tn[3].ti_Data = 1024;
    tn[4].ti_Tag = TAG_DONE;
    if (!(mnodo = __CreateMidiA(CamdBase, tn))) { chiudi_midi(); midi_dillo("MIDI: CAMD non apre il nodo"); return; }
    tl[0].ti_Tag = MLINK_Location; tl[0].ti_Data = (ULONG)CLUSTER_NOSTRO;
    tl[1].ti_Tag = MLINK_Comment;  tl[1].ti_Data = (ULONG)"Amiga VST Rack";
    tl[2].ti_Tag = TAG_DONE;
    mlink_nostro = __AddMidiLinkA(CamdBase, mnodo, MLTYPE_Receiver, tl);
    strcpy(st, mlink_nostro ? "MIDI: VSTRack" : "MIDI: ingresso VSTRack non si apre");
    if (in[0]) {
        tl[0].ti_Data = (ULONG)in;
        tl[1].ti_Data = (ULONG)"Amiga VST Rack (tastiera)";
        mlink = __AddMidiLinkA(CamdBase, mnodo, MLTYPE_Receiver, tl);
        sprintf(st + strlen(st), mlink ? " + %.30s" : " (%.30s non si apre)", in);
    }
    midi_dillo(st);
    nl_midi_ok = 1;
}

/* byte di un messaggio dal suo stato; 0 = non lo mandiamo (sistema, sysex, clock: ai plugin non serve) */
static int lunghezza_midi(UBYTE st)
{
    if (st < 0x80 || st >= 0xF0) return 0;
    if ((st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0) return 2;
    return 3;
}

/* ---- TASTIERA (VSTKeys, programma a parte): le sue note arrivano qui, senza camd.library ----
 * Porta pubblica "VSTRack.tastiera" (dal 0.17 la apre il LAVORATORE DELLE NOTE). VSTKeys manda messaggi SENZA risposta: struct Message + u8 n + byte MIDI
 * (MEMF_PUBLIC, mn_Length = misura); chi riceve li libera con FreeMem. Chiudendo: RemPort sotto Forbid e si liberano
 * quelli rimasti, cosi' VSTKeys (che cerca la porta sotto Forbid) non manda mai a una porta che non c'e' piu'. */
#define PORTA_TASTIERA "VSTRack.tastiera"
struct MsgTasti { struct Message m; UBYTE n; UBYTE b[3 * 20]; };
/* Uscita dal rack: VSTKeys riceve Ctrl-C (la sua porta "VSTKeys" dice qual e' il suo task) */
static void ferma_tastiera(void)
{
    struct MsgPort *p;
    Forbid();
    if ((p = FindPort((STRPTR)"VSTKeys")) && p->mp_SigTask) Signal((struct Task *)p->mp_SigTask, SIGBREAKF_CTRL_C);
    Permit();
}

/* Tasto TASTIERA / menu: VSTKeys sta accanto a VSTRack. Se e' gia' aperto, Ctrl-F lo porta davanti. */
static void apri_tastiera(void)
{
    struct MsgPort *p;
    char riga[300];
    BPTR l;
    Forbid();
    if ((p = FindPort((STRPTR)"VSTKeys")) && p->mp_SigTask) Signal((struct Task *)p->mp_SigTask, SIGBREAKF_CTRL_F);
    Permit();
    if (p) return;
    sprintf(riga, "%sVSTKeys", cartella);
    if (!(l = Lock((STRPTR)riga, ACCESS_READ))) { avvisa("Manca VSTKeys accanto a VSTRack"); return; }
    UnLock(l);
    sprintf(riga, "\"%sVSTKeys\"", cartella);
    lancia(riga);
}

/* ======================================================================================================
 * OCTAMED SENZA CAVO (scoperto 06/12/2026 su OctaMED SoundStudio): con "MIDI Active" OctaMED mette il suo gestore
 * nell'interrupt seriale TBE (exec IntVects[0]). iv_Data punta al suo blocco: +0 dove scrive il prossimo byte, +4 dove
 * legge l'interrupt, +8 quanti ne restano (word). La coda e' l'anello di 256 byte subito PRIMA di iv_Data.
 * Noi leggiamo soltanto: ogni 4 ms si copiano i byte nuovi (fra l'ultimo "scrivi" visto e quello attuale) e si
 * mandano al Bridge come "MIDI", come la tastiera. Il gestore si riconosce dalle sue prime istruzioni (firma).
 * ====================================================================================================== */
static const UWORD firma_med[] = {0x317C, 0x4000, 0x009A, 0x317C, 0x0001, 0x009C, 0x4A69, 0x000C, 0x662E,
                                  0x3029, 0x0008, 0x6720, 0x2A69, 0x0004, 0x323C, 0x0100, 0x121D, 0x3141, 0x0030};
static UBYTE *med_letto;                 /* fin dove abbiamo letto nell'anello */
static UBYTE med_st, med_buf[2], med_n;  /* messaggio a meta' (lo "stato corrente" di OctaMED si rimette sempre) */

/* 0.13: VSTRack a priorita' 0 aspettava il suo turno dietro gli altri programmi a 0 (RackFinestra che decodifica la
 * grafica, Workbench...): il turno dura fino a ~80 ms e la nota arrivava in ritardo "ogni tanto". Mentre legge OctaMED
 * dalla memoria sale a 12 (sopra i dischi, sotto rete e RackA1 a 21); per il resto torna com'era.
 * 0.15: a 12 non basta. Spostando la finestra del rack (grande, 24 bit) input.device a 20 copia la finestra a ogni passo
 * del mouse e il rack restava senza turno: note in ritardo finche' si trascina (utente 07/12/2026). Ora 21, come rete e
 * RackA1: il rack aspetta quasi sempre in WaitSelect, e se lo schermo e' bloccato non disegna (strato_libero). */
#define PRI_MED 12                       /* 21 provato e TOLTO: rubava tempo a RackA1 e rete, scoppiettii (utente 07/12/2026) */
static int pri_nostra = -200;            /* priorita' di partenza (-200 = non ancora letta) */


static void leggi_med(void)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    UBYTE *code, *dati, *anello, *scrive, b[256];
    int n = 0;
    if (!midi_seriale || med_via != 0) { med_dati = NULL; return; }
    Disable();
    code = (UBYTE *)eb->IntVects[0].iv_Code; dati = (UBYTE *)eb->IntVects[0].iv_Data;
    Enable();
    if (!code || !dati || memcmp(code, firma_med, sizeof(firma_med))) {        /* OctaMED chiuso o MIDI spento */
        if (med_dati) { med_dati = NULL; da_ridisegnare = 1; }
        return;
    }
    anello = dati - 0x100;
    scrive = *(UBYTE * volatile *)dati;
    if (scrive == dati) scrive = anello;                                       /* in fondo all'anello = all'inizio */
    if (scrive < anello || scrive >= dati) return;                             /* non e' come ce lo aspettiamo */
    if (dati != med_dati) {                                                    /* appena trovato: si parte da adesso */
        med_dati = dati; med_letto = scrive; med_st = 0; med_n = 0; da_ridisegnare = 1;
        return;
    }
    while (med_letto != scrive) {
        UBYTE x = *med_letto++;
        if (med_letto >= dati) med_letto = anello;
        if (x >= 0xF8) continue;                         /* tempo reale (active sensing): ai plugin non serve */
        if (x >= 0xF0) { med_st = 0; continue; }         /* sistema / sysex: si salta fino al prossimo stato */
        if (x >= 0x80) { med_st = x; med_n = 0; continue; }
        if (!med_st) continue;
        med_buf[med_n++] = x;
        if (med_n == lunghezza_midi(med_st) - 1) {
            b[n++] = med_st; b[n++] = med_buf[0];
            if (med_n == 2) b[n++] = med_buf[1];
            med_n = 0;
            if (n > 240) { manda("MIDI", b, n); n = 0; }
        }
    }
    if (n) manda("MIDI", b, n);
}

/* timer.device (UNIT_MICROHZ) per svegliarsi ogni 4 ms mentre OctaMED c'e': senza header di timer.h
 * (la sua struct timeval litiga con quella della rete) */
struct Sveglia { struct IORequest io; ULONG secs, micro; };
static struct MsgPort *sv_porta = NULL;
static struct Sveglia *sv = NULL;
static int sv_in_volo = 0;

static void apri_sveglia(void)
{
    if (!(sv_porta = CreateMsgPort())) return;
    if (!(sv = (struct Sveglia *)CreateIORequest(sv_porta, sizeof(struct Sveglia)))) return;
    if (OpenDevice((STRPTR)"timer.device", 0 /* UNIT_MICROHZ */, (struct IORequest *)sv, 0)) {
        DeleteIORequest((struct IORequest *)sv); sv = NULL;
    }
}

static void chiudi_sveglia(void)
{
    if (sv) {
        if (sv_in_volo) { AbortIO((struct IORequest *)sv); WaitIO((struct IORequest *)sv); }
        CloseDevice((struct IORequest *)sv); DeleteIORequest((struct IORequest *)sv); sv = NULL;
    }
    if (sv_porta) { DeleteMsgPort(sv_porta); sv_porta = NULL; }
}

static void dillo(const char *t);

/* ======================================================================================================
 * LAVORATORE DELLE NOTE (VSTRack 0.17, 08/12/2026)
 * Un processo a parte, priorita' PRI_MED, legge la coda di OctaMED ogni 4 ms e le note di VSTKeys e le manda
 * al Bridge da solo, in UDP ("MIDI" + byte) sulla porta della regia. Prima lo faceva il ciclo principale: mentre il
 * rack disegnava (MIXER, elenco degli effetti, REGISTRA, avvisi) le note aspettavano -> "lagga" (utente 08/12/2026).
 * Ha la SUA bsdsocket.library (ogni processo deve aprirla da se') e la sua sveglia di timer.device.
 * Il ciclo principale gli dice solo se c'e' la rete e se OctaMED va letto (nl_rete, nl_med) e lo sveglia con Ctrl-F.
 * ====================================================================================================== */
LONG __n_socket(__reg("a6") struct Library *b, __reg("d0") LONG d, __reg("d1") LONG t, __reg("d2") LONG p) = "\tjsr\t-30(a6)";
LONG __n_sendto(__reg("a6") struct Library *b, __reg("d0") LONG s, __reg("a0") APTR buf, __reg("d1") LONG len,
                __reg("d2") LONG fl, __reg("a1") struct sockaddr *to, __reg("d3") LONG tolen) = "\tjsr\t-60(a6)";
LONG __n_close(__reg("a6") struct Library *b, __reg("d0") LONG s) = "\tjsr\t-120(a6)";

static volatile int nl_rete = 0, nl_med = 0;     /* dal ciclo principale */
static struct Task *nl_task = NULL, *nl_padre = NULL;

struct Pacchetto { struct Library *sb; LONG so; UBYTE b[4 + 256]; int n; };

static void nl_manda(struct Pacchetto *p)
{
    struct sockaddr_in a;
    if (p->n > 4 && p->so >= 0 && nl_rete && ip_mac) {
        memset(&a, 0, sizeof(a));
        a.sin_len = sizeof(a); a.sin_family = AF_INET; a.sin_port = porta_regia; a.sin_addr.s_addr = ip_mac;
        __n_sendto(p->sb, p->so, p->b, p->n, 0, (struct sockaddr *)&a, sizeof(a));
    }
    p->n = 4;
}

static void nl_metti(struct Pacchetto *p, const UBYTE *m, int l)
{
    if (p->n + l > (int)sizeof(p->b)) nl_manda(p);
    memcpy(p->b + p->n, m, l); p->n += l;
}

/* ======================================================================================================
 * 0.26: IL CLOCK DI OCTAMED (scoperto 23/12/2026 leggendo la memoria con OctaMED SoundStudio 1.03c in Play)
 * Il clock NON passa dall'anello: OctaMED accende un byte (suo blocco +$0D) e il suo gestore TBE, prima di ogni byte
 * in coda, scrive F8 direttamente nella porta seriale e lo spegne (~0,3 ms dopo). Ogni 4 ms non lo si vede mai.
 * Quindi ci si mette DAVANTI al suo gestore (SetIntVector), come una deviazione: il nostro pezzetto guarda il byte,
 * conta il colpo, sveglia il lavoratore con Signal() e salta al codice di OctaMED con i suoi registri: OctaMED
 * non viene toccato e fa esattamente quello che faceva. Si disattiva nelle Preferenze ("Clock di OctaMED").
 * Sicurezza:
 *  - ci si aggancia solo se nel vettore c'e' il gestore di OctaMED (firma) e ci si toglie solo se c'e' ancora il nostro;
 *  - se OctaMED rimette il suo vettore (MIDI spento, uscita) siamo fuori da soli: lo si vede e basta;
 *  - se il codice di OctaMED sparisce mentre siamo dentro, il pezzetto diventa "fermo": spegne l'interrupt TBE ed esce,
 *    senza saltare in memoria liberata;
 *  - il blocco (pezzetto + dati) non si libera mai (~90 byte): nessuno puo' trovarsi a chiamare memoria restituita.
 * Il pezzetto (68000, scritto a mano; a1 = nostri dati, a0 = chip, a6 = exec, come li da' exec):
 *      tst.w   20(a1)              ; fermo?
 *      bne.s   .fermo
 *      movem.l d0-d1/a0-a1,-(sp)
 *      movea.l (a1),a0             ; blocco di OctaMED
 *      tst.b   13(a0)              ; colpo di clock da mandare?
 *      beq.s   .via
 *      addq.l  #1,16(a1)           ; colpi
 *      move.l  12(a1),d0           ; segnale del lavoratore (0 = nessuno)
 *      beq.s   .via
 *      movea.l 8(a1),a1            ; task del lavoratore
 *      jsr     -324(a6)            ; Signal()
 * .via movem.l (sp)+,d0-d1/a0-a1
 *      movea.l 4(a1),a5            ; codice di OctaMED
 *      movea.l (a1),a1             ; dati di OctaMED
 *      jmp     (a5)
 * .fermo move.w #$0001,$9c(a0)     ; spegne la richiesta TBE...
 *      move.w  #$0001,$9a(a0)      ; ...e l'interrupt TBE
 *      rts
 * ====================================================================================================== */
static const UWORD tbe_pezzetto[] = {
    0x4A69, 0x0014, 0x662A,
    0x48E7, 0xC0C0, 0x2051, 0x4A28, 0x000D, 0x6712, 0x52A9, 0x0010, 0x2029, 0x000C, 0x6708, 0x2269, 0x0008, 0x4EAE, 0xFEBC,
    0x4CDF, 0x0303, 0x2A69, 0x0004, 0x2251, 0x4ED5,
    0x317C, 0x0001, 0x009C, 0x317C, 0x0001, 0x009A, 0x4E75};
struct TbeDati {                         /* gli scarti li usa il pezzetto: non spostare */
    APTR med_dati;                       /* +0  */
    APTR med_codice;                     /* +4  */
    struct Task *task;                   /* +8  */
    volatile ULONG segnale;              /* +12 */
    volatile ULONG colpi;                /* +16 */
    volatile UWORD fermo;                /* +20 */
};
struct TbeBlocco { struct Interrupt in; struct TbeDati d; UWORD codice[sizeof(tbe_pezzetto) / 2]; };
static struct TbeBlocco *tbe = NULL;     /* del lavoratore; mai liberato (vedi sopra) */
static struct Interrupt *tbe_prima = NULL;
static int tbe_su = 0;                   /* 1 = il nostro pezzetto e' nel vettore */
static ULONG tbe_letti = 0;              /* colpi gia' mandati al Bridge */
static BYTE tbe_sig = -1;                /* segnale del lavoratore per i colpi */

/* ci si mette davanti al gestore di OctaMED (il controllo e lo scambio dentro Disable) */
static void tbe_aggancia(UBYTE *codice, UBYTE *dati)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    if (tbe_su || tbe_sig < 0) return;
    if (!tbe) {
        if (!(tbe = (struct TbeBlocco *)AllocMem(sizeof(struct TbeBlocco), MEMF_PUBLIC | MEMF_CLEAR))) return;
        memcpy(tbe->codice, tbe_pezzetto, sizeof(tbe_pezzetto));
        CacheClearU();                   /* il pezzetto e' stato scritto come dati: la cache delle istruzioni deve saperlo */
        tbe->in.is_Node.ln_Type = NT_INTERRUPT; tbe->in.is_Node.ln_Name = (char *)"VSTRack clock di OctaMED";
        tbe->in.is_Code = (void (*)())tbe->codice; tbe->in.is_Data = &tbe->d;
    }
    Disable();
    if ((UBYTE *)eb->IntVects[0].iv_Code == codice && (UBYTE *)eb->IntVects[0].iv_Data == dati) {
        tbe->d.med_dati = dati; tbe->d.med_codice = codice; tbe->d.task = FindTask(NULL);
        tbe->d.segnale = 1UL << tbe_sig; tbe->d.fermo = 0;
        tbe_letti = tbe->d.colpi;
        tbe_prima = SetIntVector(0 /* INTB_TBE */, &tbe->in);
        tbe_su = 1;
    }
    Enable();
}

/* ci si toglie solo se nel vettore c'e' ancora il nostro pezzetto */
static void tbe_togli(void)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    if (!tbe) return;
    Disable();
    tbe->d.segnale = 0;                  /* nessuno da svegliare, d'ora in poi */
    if (eb->IntVects[0].iv_Node == (struct Node *)&tbe->in) SetIntVector(0, tbe_prima);
    tbe_su = 0;
    Enable();
}

/* ogni giro del lavoratore: siamo ancora dentro? OctaMED c'e' ancora? */
static void tbe_controlla(void)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    int nostro;
    if (!tbe_su) return;
    Disable();
    nostro = eb->IntVects[0].iv_Node == (struct Node *)&tbe->in;
    Enable();
    if (!nostro) { tbe->d.segnale = 0; tbe_su = 0; return; }           /* OctaMED ha rimesso il suo: siamo fuori */
    if (memcmp(tbe->d.med_codice, firma_med, sizeof(firma_med))) {      /* il suo codice non c'e' piu': fermi */
        tbe->d.fermo = 1; tbe->d.segnale = 0; tbe_su = 0;
        tbe = NULL;                      /* resta nel vettore, innocuo; il prossimo aggancio usa un blocco nuovo */
    }
}

/* i colpi contati dal pezzetto vanno al Bridge come F8, come quelli di CAMD */
static void tbe_colpi(struct Pacchetto *p)
{
    UBYTE f8 = 0xF8;
    ULONG c;
    int n;
    if (!tbe) return;
    c = tbe->d.colpi;
    n = (int)(c - tbe_letti);
    if (n > 24) n = 24;                  /* dopo una pausa lunga del lavoratore non si recupera un temporale */
    while (n-- > 0) nl_metti(p, &f8, 1);
    tbe_letti = c;
}

/* la coda di OctaMED (come leggi_med, che resta per chi la chiamasse ma non e' piu' usata dal ciclo) */
static void nl_leggi_med(struct Pacchetto *p)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    UBYTE *code, *dati, *anello, *scrive, m[3];
    tbe_controlla();
    Disable();
    code = (UBYTE *)eb->IntVects[0].iv_Code; dati = (UBYTE *)eb->IntVects[0].iv_Data;
    if (tbe_su) { code = (UBYTE *)tbe->d.med_codice; dati = (UBYTE *)tbe->d.med_dati; }    /* 0.26: davanti c'e' il nostro */
    Enable();
    if (!code || !dati || memcmp(code, firma_med, sizeof(firma_med))) {
        if (med_dati) { med_dati = NULL; nl_cambiato = 1; }
        return;
    }
    if (med_clock && !tbe_su) tbe_aggancia(code, dati);                  /* 0.26: il clock di OctaMED */
    else if (!med_clock && tbe_su) tbe_togli();
    tbe_colpi(p);
    anello = dati - 0x100;
    scrive = *(UBYTE * volatile *)dati;
    if (scrive == dati) scrive = anello;
    if (scrive < anello || scrive >= dati) return;
    if (dati != med_dati) { med_dati = dati; med_letto = scrive; med_st = 0; med_n = 0; nl_cambiato = 1; return; }
    while (med_letto != scrive) {
        UBYTE x = *med_letto++;
        if (med_letto >= dati) med_letto = anello;
        if (x == 0xF8 || (x >= 0xFA && x <= 0xFC)) { nl_metti(p, &x, 1); continue; }   /* 0.22: clock e Start/Stop al Bridge */
        if (x >= 0xF8) continue;
        if (x == 0xF2) { med_st = x; med_n = 0; continue; }                            /* 0.24: posizione nel brano */
        if (x >= 0xF0) { med_st = 0; continue; }
        if (x >= 0x80) { med_st = x; med_n = 0; continue; }
        if (!med_st) continue;
        med_buf[med_n++] = x;
        if (med_n == (med_st == 0xF2 ? 2 : lunghezza_midi(med_st) - 1)) {
            m[0] = med_st; m[1] = med_buf[0]; m[2] = med_buf[1];
            nl_metti(p, m, med_n + 1);
            med_n = 0;
            if (med_st == 0xF2) med_st = 0;              /* dopo un messaggio di sistema niente "stato corrente" */
        }
    }
}

/* 0.25: note e clock da CAMD (programmi sull'ingresso "VSTRack", tastiera): prima li leggeva il ciclo principale */
static void nl_leggi_camd(struct Pacchetto *p)
{
    MidiMsg m;
    int l;
    if (!mnodo) return;
    while (__GetMidi(CamdBase, mnodo, &m)) {
        UBYTE st = m.mm_Status;
        if (st == MS_SysEx) { __SkipSysEx(CamdBase, mnodo); continue; }
        if (st == 0xF8 || (st >= 0xFA && st <= 0xFC)) l = 1;      /* tempo */
        else if (st == 0xF2) l = 3;                                /* posizione nel brano */
        else if (!(l = lunghezza_midi(st))) continue;
        if (l == 1) nl_metti(p, &st, 1); else nl_metti(p, m.mm_Data, l);
    }
}

static void lavoratore_note(void)
{
    static struct Pacchetto p;                   /* static: niente 260 byte sulla pila */
    struct MsgPort *svp = NULL, *tp = NULL;
    struct Sveglia *svr = NULL;
    int volo = 0, fine = 0, pubblica = 0;
    struct MsgTasti *mt;
    memset(&p, 0, sizeof(p)); p.so = -1; memcpy(p.b, "MIDI", 4); p.n = 4;
    if ((p.sb = OpenLibrary("bsdsocket.library", 3))) p.so = __n_socket(p.sb, AF_INET, SOCK_DGRAM, 0);
    if ((tp = CreateMsgPort())) {                /* porta di VSTKeys: ora e' del lavoratore */
        Forbid();
        if (!FindPort((STRPTR)PORTA_TASTIERA)) { tp->mp_Node.ln_Name = (char *)PORTA_TASTIERA; tp->mp_Node.ln_Pri = 0; AddPort(tp); pubblica = 1; }
        Permit();
    }
    if ((svp = CreateMsgPort()) && (svr = (struct Sveglia *)CreateIORequest(svp, sizeof(struct Sveglia))))
        if (OpenDevice((STRPTR)"timer.device", 0, (struct IORequest *)svr, 0)) { DeleteIORequest((struct IORequest *)svr); svr = NULL; }
    tbe_sig = AllocSignal(-1);                   /* 0.26: il pezzetto del clock di OctaMED sveglia con questo */
    nl_vivo = 1;
    Signal(nl_padre, SIGBREAKF_CTRL_E);          /* "ci sono" */
    while (!fine) {
        ULONG w, s;
        if (nl_midi_rifai) {                     /* aprire CAMD puo' caricare driver dal disco: a priorita' normale */
            struct Task *io = FindTask(NULL);
            nl_midi_rifai = 0;
            SetTaskPri(io, 0);
            apri_midi();
            SetTaskPri(io, PRI_MED);
            nl_cambiato = 1; nl_midi_fatto = 1;
        }
        w = SIGBREAKF_CTRL_C | SIGBREAKF_CTRL_F | (tp ? 1UL << tp->mp_SigBit : 0) | (midisig >= 0 ? 1UL << midisig : 0)
            | (tbe_sig >= 0 ? 1UL << tbe_sig : 0);
        if (svr && nl_med && nl_rete && !volo) {
            svr->io.io_Command = 9 /* TR_ADDREQUEST */; svr->secs = 0; svr->micro = med_dati ? 4000 : 100000;   /* 0.25: OctaMED non c'e': basta cercarlo ogni tanto */
            SendIO((struct IORequest *)svr); volo = 1;
        }
        if (volo) w |= 1UL << svp->mp_SigBit;
        s = Wait(w);
        if (s & SIGBREAKF_CTRL_C) fine = 1;
        if (volo && CheckIO((struct IORequest *)svr)) { WaitIO((struct IORequest *)svr); volo = 0; }
        if (tp)
            while ((mt = (struct MsgTasti *)GetMsg(tp))) {
                if (mt->n <= sizeof(mt->b)) nl_metti(&p, mt->b, mt->n);
                FreeMem(mt, mt->m.mn_Length);
            }
        nl_leggi_camd(&p);
        if (nl_med && nl_rete) nl_leggi_med(&p);
        else {
            if (tbe_su) tbe_togli();             /* 0.26: niente OctaMED da leggere: niente aggancio */
            if (med_dati) { med_dati = NULL; nl_cambiato = 1; }    /* rete giu': al ritorno si riparte da adesso */
        }
        nl_manda(&p);
    }
    tbe_togli();                                 /* 0.26: prima di sparire, fuori dal vettore */
    if (tbe_sig >= 0) { FreeSignal(tbe_sig); tbe_sig = -1; }
    chiudi_midi();
    if (volo) { AbortIO((struct IORequest *)svr); WaitIO((struct IORequest *)svr); }
    if (svr) { CloseDevice((struct IORequest *)svr); DeleteIORequest((struct IORequest *)svr); }
    if (svp) DeleteMsgPort(svp);
    if (p.so >= 0) __n_close(p.sb, p.so);
    if (p.sb) CloseLibrary(p.sb);
    Forbid();
    if (tp) {
        struct Message *m;
        if (pubblica) RemPort(tp);
        while ((m = GetMsg(tp))) FreeMem(m, m->mn_Length);
        DeleteMsgPort(tp);
    }
    nl_vivo = 0;                                 /* finisce dentro Forbid: il padre non lo vede a meta' */
}

static void avvia_lavoratore(void)
{
    nl_padre = FindTask(NULL);
    SetSignal(0, SIGBREAKF_CTRL_E);
    Forbid();
    nl_task = (struct Task *)CreateNewProcTags(NP_Entry, (ULONG)lavoratore_note, NP_Name, (ULONG)"VSTRack note",
                                              NP_StackSize, 16384, NP_Priority, PRI_MED, NP_Output, 0, NP_Input, 0,
                                              NP_WindowPtr, (ULONG)-1, TAG_DONE);   /* mai una richiesta che ferma le note */
    Permit();
    if (nl_task) Wait(SIGBREAKF_CTRL_E);
    else dillo("Il lavoratore delle note non parte: le note (CAMD, OctaMED, VSTKeys) non arriveranno");
}

static void ferma_lavoratore(void)
{
    if (!nl_task) return;
    Signal(nl_task, SIGBREAKF_CTRL_C);
    {   int n = 0;                                       /* il suo codice sta nel nostro programma: si deve aspettare */
        while (nl_vivo) {
            Delay(1);
            if (++n == 250) dillo("Un driver MIDI (DEVS:Midi) non risponde: il rack si chiude appena si sblocca");
        }
    }
    nl_task = NULL;
}

/* dal ciclo principale: dice al lavoratore cosa fare, e rifa' il piede se OctaMED e' stato trovato o perso */
static void fai_menu(void);
static void note_segui(void)
{
    int rete = coll == 2, med = midi_seriale && med_via == 0;
    if (nl_task && (rete != nl_rete || med != nl_med)) { nl_rete = rete; nl_med = med; Signal(nl_task, SIGBREAKF_CTRL_F); }
    if (nl_cambiato) { nl_cambiato = 0; piede_rid = 1; }
    if (nl_midi_fatto) { nl_midi_fatto = 0; fai_menu(); }          /* gli ingressi adesso si possono elencare */
}

/* ======================================================================================================
 * CLIC SUL RACK
 * ====================================================================================================== */
/* 0.24: BPM dal pannello. Vale subito; sul disco ci va 2 s dopo l'ultimo tocco (bpm_tempo) */
static int bpm_visto(void)                               /* 0.25: - e + partono dal numero che si vede (clock esterno fermo) */
{
    return tempo_vivo && !tempo_arriva && coll == 2 ? (tempo_decimi + 5) / 10 : bpm_rack;
}
static void bpm_metti(int b)
{
    if (b < 20) b = 20;
    if (b > 300) b = 300;
    bpm_rid |= BR_NUM;
    if (b != bpm_rack) { bpm_rack = b; t_bpm_salva = secondi(); }
    manda_tempo(1);                                      /* anche se il numero e' lo stesso: riprende il comando */
    if (tempo_vivo && tempo_arriva && coll == 2) {
        char t[110];
        sprintf(t, "BPM del rack: %d, ma adesso comanda il clock ESTERNO. Per usare il rack: spegni CLOCK", bpm_rack);
        avvisa(t);
    }
}
static void bpm_tasto(UWORD c)                           /* si sta scrivendo: cifre, Canc, Invio, Esc */
{
    int l = strlen(bpm_testo), b;
    if (c >= '0' && c <= '9') { if (l < 3) { bpm_testo[l] = (char)c; bpm_testo[l + 1] = 0; } }
    else if (c == 8 || c == 127) { if (l) bpm_testo[l - 1] = 0; }
    else if (c == 27) bpm_scrivo = 0;
    else if (c == 13 || c == 10) {
        b = atoi(bpm_testo);
        if (l && (b < 20 || b > 300)) { DisplayBeep(win->WScreen); bpm_testo[0] = 0; }   /* da 20 a 300: si riscrive */
        else { bpm_scrivo = 0; if (l) bpm_metti(b); }
    }
    bpm_rid |= BR_NUM;
}
/* 0.26: si sta scrivendo MIDI (0 = Tutti, 1-16), ARNE (4-15) o VOL (0-200) di uno slot: cifre, Canc, Invio, Esc */
static int val_pezzo(int az) { return az == A_MIDI_N ? PZ_MIDI : az == A_ARNE_N ? PZ_ARNE : PZ_VOL; }
static void val_lascia(void) { int n = val_slot, q = val_pezzo(val_scrivo); val_scrivo = 0; ridisegna_pezzi(n, q); }
static void val_tasto(UWORD c)
{
    int l = strlen(val_testo), v, n = val_slot, lo, hi;
    struct Slot *s = &slot[n];
    if (c >= '0' && c <= '9') { if (l < 3) { val_testo[l] = (char)c; val_testo[l + 1] = 0; } }
    else if (c == 8 || c == 127) { if (l) val_testo[l - 1] = 0; }
    else if (c == 27) { val_lascia(); return; }
    else if (c == 13 || c == 10) {
        if (!l) { val_lascia(); return; }                /* niente scritto: resta com'era */
        v = atoi(val_testo);
        lo = val_scrivo == A_ARNE_N ? 4 : 0;
        hi = val_scrivo == A_MIDI_N ? 16 : val_scrivo == A_ARNE_N ? 15 : 200;
        int q = val_pezzo(val_scrivo);
        if (v < lo || v > hi) { DisplayBeep(win->WScreen); val_testo[0] = 0; ridisegna_pezzi(n, q); return; }   /* fuori misura: si riscrive */
        if (val_scrivo == A_MIDI_N) s->midi = (UBYTE)v;
        else if (val_scrivo == A_ARNE_N) s->arne = (UBYTE)v;
        else s->vol = (UBYTE)v;
        val_scrivo = 0;
        s->in_volo++;
        imposta(n, s->midi, s->arne, s->vol, s->muto);
        ridisegna_pezzi(n, q);
        if (q == PZ_VOL) fader_segna_vol(n);
        return;
    }
    ridisegna_pezzi(n, val_pezzo(val_scrivo));
}
static void bpm_tempo(int subito)
{
    if (t_bpm_salva && (subito || secondi() - t_bpm_salva >= 2)) { t_bpm_salva = 0; salva_prefs_zitto(); }
}

static void clic(int x, int y, UWORD qual)
{
    int i, grande = (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0;   /* 0.26: Shift = passi grandi */
    if (bpm_scrivo) { bpm_scrivo = 0; bpm_rid |= BR_NUM; }   /* 0.24: clic altrove = numero lasciato com'era */
    if (val_scrivo) val_lascia();                        /* 0.26: lo stesso per i numeri degli slot */
    for (i = 0; i < n_zone; i++) {
        struct Zona *z = &zona[i];
        struct Slot *s;
        int midi, arne, vol;
        if (x < z->x || y < z->y || x >= z->x + z->w || y >= z->y + z->h) continue;
        s = &slot[z->n];
        midi = s->midi; arne = s->arne; vol = s->vol;
        switch (z->azione) {
        case A_CARICA: apri_elenco(z->n); return;
        case A_SALVA:  (void)salva_progetto(); return;
        case A_APRI:   apri_progetto(); return;
        case A_APPUNTI: apri_appunti(); return;
        case A_MIXER:  apri_fader(); return;            /* 0.20: MIXER = i fader; le righe con gli effetti = FX */
        case A_FX:     apri_mixer(); return;
        case A_REC:    apri_registra(); return;
        case A_TASTIERA: apri_tastiera(); return;
        case A_BPM_M:  bpm_metti(bpm_visto() - 1); return;
        case A_BPM_P:  bpm_metti(bpm_visto() + 1); return;
        case A_BPM_N:  bpm_scrivo = 1; bpm_testo[0] = 0; bpm_rid |= BR_NUM; return;
        case A_CLOCK:  tempo_solo_rack = !tempo_solo_rack; manda_tempo(1); t_bpm_salva = secondi(); bpm_rid |= BR_TUTTO; return;
        case A_TOGLI:  togli(z->n); return;
        case A_GUI:    apri_gui(z->n); return;
        case A_MUTO:   s->muto = !s->muto; s->in_volo++; imposta(z->n, midi, arne, vol, s->muto); ridisegna_pezzi(z->n, PZ_MUTO); fader_segna_vol(z->n); return;
        case A_MIDI_M: midi = midi ? midi - 1 : 16; break;
        case A_MIDI_P: midi = midi < 16 ? midi + 1 : 0; break;
        case A_ARNE_M: arne = arne > 4 ? arne - 1 : 15; break;
        case A_ARNE_P: arne = arne < 15 ? arne + 1 : 4; break;
        case A_VOL_M:  vol = vol_passo(vol, 0, grande); break;              /* 0.26: di 1; con Shift di 5 (da 57: 55 / 60) */
        case A_VOL_P:  vol = vol_passo(vol, 1, grande); break;
        case A_MIDI_N: case A_ARNE_N: case A_VOL_N:
            val_scrivo = z->azione; val_slot = z->n; val_testo[0] = 0; ridisegna_pezzi(z->n, val_pezzo(z->azione)); return;
        default: return;
        }
        /* il valore nuovo si vede SUBITO (solo il suo riquadro); il Mac conferma con "SLOT" */
        {
            int q = (midi != s->midi ? PZ_MIDI : 0) | (arne != s->arne ? PZ_ARNE : 0) | (vol != s->vol ? PZ_VOL : 0);
            s->midi = midi; s->arne = arne; s->vol = vol; s->in_volo++;
            imposta(z->n, midi, arne, vol, s->muto);
            ridisegna_pezzi(z->n, q);
            if (q & PZ_VOL) fader_segna_vol(z->n);
        }
        return;
    }
}

/* ======================================================================================================
 * MENU E PREFERENZE (richiesta dell'utente 06/12/2026)
 * ====================================================================================================== */
enum { M_APRI = 1, M_SALVA, M_APPUNTI, M_INFO, M_ESCI, M_POS_SALVA, M_POS_SERIE, M_MIDI_AGGIORNA, M_PREFS, M_SERIALE, M_MIXER, M_REGISTRA,
       M_TASTIERA, M_AVVISI_SHELL, M_SCHERMO, M_FADER,
       M_MIDI_SPENTO = 100 };                            /* M_MIDI_SPENTO + 1 + i = cluster i */
static APTR  vi = NULL;                                  /* VisualInfo di GadTools */
static struct Menu *menu = NULL;

static void voce(struct NewMenu *nm, int *k, UBYTE tipo, const char *nome, const char *tasto, UWORD flag, LONG escl, int codice)
{
    struct NewMenu *v = &nm[(*k)++];
    v->nm_Type = tipo; v->nm_Label = (STRPTR)nome; v->nm_CommKey = (STRPTR)tasto;
    v->nm_Flags = flag; v->nm_MutualExclude = escl; v->nm_UserData = (APTR)codice;
}

static void fai_menu(void)
{
    static struct NewMenu nm[80];
    int k = 0, i, n_midi, scelto = 0;
    if (!win || !vi || !GadToolsBase) return;
    if (menu) { ClearMenuStrip(win); FreeMenus(menu); menu = NULL; }
    elenca_cluster();
    for (i = 0; i < n_cluster; i++) if (midi_lib != LIB_NESSUNA && !strcmp(cluster[i], midi_in)) scelto = i + 1;
    voce(nm, &k, NM_TITLE, "Progetto", NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "Apri...", "A", 0, 0, M_APRI);
    voce(nm, &k, NM_ITEM, "Salva...", "S", 0, 0, M_SALVA);
    voce(nm, &k, NM_ITEM, "Appunti", "N", 0, 0, M_APPUNTI);
    voce(nm, &k, NM_ITEM, NM_BARLABEL, NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "Informazioni...", "?", 0, 0, M_INFO);
    voce(nm, &k, NM_ITEM, NM_BARLABEL, NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "Esci", "Q", 0, 0, M_ESCI);
    voce(nm, &k, NM_TITLE, "Finestre", NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "Salva posizione delle finestre", NULL, 0, 0, M_POS_SALVA);
    voce(nm, &k, NM_ITEM, "Posizioni di serie", NULL, 0, 0, M_POS_SERIE);
    voce(nm, &k, NM_ITEM, NM_BARLABEL, NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "MIXER (fader)...", "X", 0, 0, M_FADER);
    voce(nm, &k, NM_ITEM, "FX (effetti)...", "F", 0, 0, M_MIXER);
    voce(nm, &k, NM_ITEM, "Registra...", "R", 0, 0, M_REGISTRA);
    voce(nm, &k, NM_ITEM, "Tastiera (VSTKeys)...", "K", 0, 0, M_TASTIERA);
    voce(nm, &k, NM_TITLE, "MIDI", NULL, 0, 0, 0);
    n_midi = n_cluster + 1;                              /* "spento" + un ingresso per cluster, uno solo scelto */
    for (i = 0; i < n_midi; i++) {
        LONG escl = ((1L << n_midi) - 1) & ~(1L << i);
        voce(nm, &k, NM_ITEM, i ? cluster[i - 1] : "Ingresso MIDI spento", NULL,
             CHECKIT | (i == scelto ? CHECKED : 0), escl, M_MIDI_SPENTO + i);
    }
    voce(nm, &k, NM_ITEM, NM_BARLABEL, NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "Cerca di nuovo gli ingressi", NULL, 0, 0, M_MIDI_AGGIORNA);
    voce(nm, &k, NM_ITEM, NM_BARLABEL, NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "Attiva MED (note di OctaMED ai plugin)", NULL, CHECKIT | MENUTOGGLE | (midi_seriale ? CHECKED : 0), 0, M_SERIALE);
    voce(nm, &k, NM_TITLE, "Impostazioni", NULL, 0, 0, 0);
    voce(nm, &k, NM_ITEM, "Preferenze...", "P", 0, 0, M_PREFS);
    voce(nm, &k, NM_ITEM, "Avvisi in una finestrella Shell", NULL, CHECKIT | MENUTOGGLE | (avvisi_shell ? CHECKED : 0), 0, M_AVVISI_SHELL);
    voce(nm, &k, NM_ITEM, "Schermo proprio (dal prossimo avvio)", NULL, CHECKIT | MENUTOGGLE | (schermo_proprio ? CHECKED : 0), 0, M_SCHERMO);
    voce(nm, &k, NM_END, NULL, NULL, 0, 0, 0);
    if ((menu = CreateMenus(nm, GTMN_FullMenu, TRUE, TAG_DONE))) {
        if (LayoutMenus(menu, vi, GTMN_NewLookMenus, TRUE, TAG_DONE)) SetMenuStrip(win, menu);
        else { FreeMenus(menu); menu = NULL; }
    }
}

static void informazioni(void)
{
    struct EasyStruct es;
    APTR a[1];
    es.es_StructSize = sizeof(es); es.es_Flags = 0;
    es.es_Title = (UBYTE *)"Informazioni";
    es.es_TextFormat = (UBYTE *)"Amiga VST Rack %s\n\nI plugin VST e AU del Mac, suonati e comandati dall'Amiga\n"
                                "(Bridge + AudioGridderServer sul Mac, Arne sulla Vampire V4).\n\nSkIzZoLFs / LfsCrew";
    es.es_GadgetFormat = (UBYTE *)"OK";
    a[0] = (APTR)VERSIONE;
    EasyRequestArgs(win, &es, NULL, a);
}

/* cambia l'ingresso MIDI (dal menu o dalle Preferenze) */
static void scegli_midi(int lib, const char *in)
{
    char nuovo[64];
    strncpy(nuovo, in, sizeof(nuovo) - 1); nuovo[sizeof(nuovo) - 1] = 0;     /* "in" sta in cluster[], che fai_menu rifa' */
    Forbid(); midi_lib = lib; strcpy(midi_in, nuovo); Permit();
    nl_midi_ok = 0;
    nl_midi_rifai = 1;                                   /* lo fa il lavoratore; poi nl_midi_fatto rifa' il menu */
    if (nl_task) Signal(nl_task, SIGBREAKF_CTRL_F);
    da_ridisegnare = 1;
}

/* ---- finestra Preferenze (GadTools): Bridge, porta, editor, cartella dei progetti, libreria e ingresso MIDI ---- */
enum { G_BRIDGE, G_PORTA, G_EDITOR, G_PROGETTI, G_LIB, G_LIB_NOME, G_INGRESSO, G_SERIALE, G_MEDCLOCK, G_BPM, G_TEMPO_DA, G_RISERVA, G_USCITA, G_AHI_NOME, G_SCHERMO,
       G_AHI, G_SALVA, G_USA, G_ANNULLA, G_N };                 /* fino a G_SCHERMO: una riga ciascuno, nell'ordine */

static void dillo(const char *t);

/* ---- AHI: solo per il requester dei modi e il loro nome (l'audio lo suona RackAHI) ---- */
struct AHIAudioModeRequester *__AHI_AllocAudioRequestA(__reg("a6") struct Library *b, __reg("a0") struct TagItem *t) = "\tjsr\t-120(a6)";
BOOL  __AHI_AudioRequestA(__reg("a6") struct Library *b, __reg("a0") struct AHIAudioModeRequester *r, __reg("a1") struct TagItem *t) = "\tjsr\t-126(a6)";
void  __AHI_FreeAudioRequest(__reg("a6") struct Library *b, __reg("a0") struct AHIAudioModeRequester *r) = "\tjsr\t-132(a6)";
BOOL  __AHI_GetAudioAttrsA(__reg("a6") struct Library *b, __reg("d0") ULONG id, __reg("a2") APTR c, __reg("a1") struct TagItem *t) = "\tjsr\t-108(a6)";

static struct MsgPort *ahi_porta = NULL;
static struct AHIRequest *ahi_req = NULL;
static struct Library *AHIBase_rack = NULL;

static int apri_ahi(void)
{
    if (AHIBase_rack) return 1;
    if (!(ahi_porta = CreateMsgPort())) return 0;
    if (!(ahi_req = (struct AHIRequest *)CreateIORequest(ahi_porta, sizeof(struct AHIRequest)))) return 0;
    ahi_req->ahir_Version = 4;
    if (OpenDevice((STRPTR)AHINAME, AHI_NO_UNIT, (struct IORequest *)ahi_req, 0)) {
        DeleteIORequest((struct IORequest *)ahi_req); ahi_req = NULL; return 0;
    }
    AHIBase_rack = (struct Library *)ahi_req->ahir_Std.io_Device;
    return 1;
}

static void chiudi_ahi(void)
{
    if (AHIBase_rack) { CloseDevice((struct IORequest *)ahi_req); AHIBase_rack = NULL; }
    if (ahi_req) { DeleteIORequest((struct IORequest *)ahi_req); ahi_req = NULL; }
    if (ahi_porta) { DeleteMsgPort(ahi_porta); ahi_porta = NULL; }
}

static void nome_modo_ahi(ULONG id, ULONG freq, char *t, int l)
{
    char nome[80];
    nome[0] = 0;
    if (!id) strcpy(nome, "modo di serie di AHI");
    else if (apri_ahi()) {
        struct TagItem tg[] = {{AHIDB_Name, 0}, {AHIDB_BufferLen, 80}, {TAG_DONE, 0}};
        tg[0].ti_Data = (ULONG)nome;
        if (!__AHI_GetAudioAttrsA(AHIBase_rack, id, NULL, tg)) strcpy(nome, "modo non trovato");
    } else strcpy(nome, "AHI non c'e'");
    snprintf(t, l, "%s, %lu Hz", nome, freq);
}

/* 1 = scelto un modo (in *id e *freq) */
static int scegli_modo_ahi(struct Window *pw, ULONG *id, ULONG *freq)
{
    struct AHIAudioModeRequester *r;
    int ok = 0;
    if (!apri_ahi()) { DisplayBeep(pw->WScreen); return 0; }
    {
        struct TagItem tg[] = {{AHIR_TitleText, (ULONG)"Uscita audio del rack"}, {AHIR_Window, 0}, {AHIR_SleepWindow, TRUE},
                               {AHIR_DoMixFreq, TRUE}, {AHIR_InitialAudioID, 0}, {AHIR_InitialMixFreq, 0}, {TAG_DONE, 0}};
        tg[1].ti_Data = (ULONG)pw; tg[4].ti_Data = *id; tg[5].ti_Data = *freq;
        if (!(r = __AHI_AllocAudioRequestA(AHIBase_rack, NULL))) return 0;
        if (__AHI_AudioRequestA(AHIBase_rack, r, tg)) {
            *id = r->ahiam_AudioID;
            if (r->ahiam_MixFreq >= 8000 && r->ahiam_MixFreq <= 96000) *freq = r->ahiam_MixFreq;
            ok = 1;
        }
        __AHI_FreeAudioRequest(AHIBase_rack, r);
    }
    if (ok) {                                            /* trappola vista sulla V4: un modo che salva su file non suona */
        char t[100];
        nome_modo_ahi(*id, *freq, t, sizeof(t));
        if (!strncmp(t, "Filesave", 8)) dillo("Attenzione: questo modo di AHI SALVA SU FILE, non suona.\n"
                                               "Scegli il modo della tua scheda audio (es. Paula, Toccata...).");
    }
    return ok;
}

static void preferenze(void)
{
    static const char *nomi_lib[] = {"CAMD (camd.library)", "Nessuna", "Altra (nome qui sotto)", NULL};
    static const char *nomi_scr[] = {"Workbench", "Schermo proprio", NULL};
    int scr_p = schermo_proprio;
    static const char *nomi_ser[] = {"No", "Si', senza cavo (dalla memoria)", "Si', dal cavo FTDI", NULL};
    static const char *nomi_ris[] = {"Minima ~21 ms", "Cortissima ~32 ms", "Corta ~43 ms (dal vivo)", "Media ~64 ms",
                                     "Lunga ~85 ms (anche col disco)", "Automatica (da ~43 ms, cresce)", NULL};
    static const char *nomi_tempo[] = {"Il clock (OctaMED, DAW) se arriva", "Sempre il BPM del rack", NULL};
    static const char *nomi_usc[] = {"Canali Arne (Vampire V4)", "AHI (qualunque scheda audio)", NULL};
    static const char *nomi_mclk[] = {"Si', aggancio alla porta seriale", "No, solo le note", NULL};
    int mclk = med_clock ? 0 : 1;
    static char nome_ahi[100];
    ULONG modo_n = ahi_modo, freq_n = ahi_freq;
    int usc = uscita, tda = tempo_solo_rack;
    static const char *nomi_in[CLUSTER_MAX + 2];
    struct Gadget *lista = NULL, *g, *gad[G_N];
    struct NewGadget ng;
    struct Window *pw;
    struct Screen *scr = win->WScreen;
    int fh = scr->Font->ta_YSize, riga = fh + 8, eti = 170, larg = 330, i, fatto = 0, lib = midi_lib, ing = 0, ris = riserva;
    int top = scr->WBorTop + fh + 1 + 8, pw_w = eti + larg + 24, ser = midi_seriale ? 1 + med_via : 0;
    elenca_cluster();
    nomi_in[0] = "Spento";
    for (i = 0; i < n_cluster; i++) { nomi_in[i + 1] = cluster[i]; if (!strcmp(cluster[i], midi_in)) ing = i + 1; }
    nomi_in[n_cluster + 1] = NULL;
    if (!(g = CreateContext(&lista))) return;
    memset(&ng, 0, sizeof(ng));
    ng.ng_TextAttr = scr->Font; ng.ng_VisualInfo = vi; ng.ng_Flags = PLACETEXT_LEFT;
    ng.ng_LeftEdge = scr->WBorLeft + 12 + eti; ng.ng_Width = larg; ng.ng_Height = fh + 6;
#define CAMPO(n, tipo, etichetta, ...) \
    ng.ng_TopEdge = top + (n) * riga; ng.ng_GadgetText = (UBYTE *)(etichetta); ng.ng_GadgetID = (n); \
    gad[n] = g = CreateGadget(tipo, g, &ng, __VA_ARGS__);
    CAMPO(G_BRIDGE, STRING_KIND, "Bridge (indirizzo)", GTST_String, (ULONG)testo_mac, GTST_MaxChars, 39, TAG_DONE)
    CAMPO(G_PORTA, INTEGER_KIND, "Porta della regia", GTIN_Number, (ULONG)porta_regia, GTIN_MaxChars, 5, TAG_DONE)
    CAMPO(G_EDITOR, STRING_KIND, "Editor degli appunti", GTST_String, (ULONG)editor, GTST_MaxChars, 199, TAG_DONE)
    CAMPO(G_PROGETTI, STRING_KIND, "Cartella dei progetti", GTST_String, (ULONG)dir_progetti, GTST_MaxChars, 255, TAG_DONE)
    CAMPO(G_LIB, CYCLE_KIND, "Libreria MIDI", GTCY_Labels, (ULONG)nomi_lib, GTCY_Active, (ULONG)lib, TAG_DONE)
    CAMPO(G_LIB_NOME, STRING_KIND, "Nome della libreria", GTST_String, (ULONG)midi_lib_nome, GTST_MaxChars, 63,
          GA_Disabled, lib != LIB_ALTRA, TAG_DONE)
    CAMPO(G_INGRESSO, CYCLE_KIND, "Ingresso MIDI", GTCY_Labels, (ULONG)nomi_in, GTCY_Active, (ULONG)ing, TAG_DONE)
    CAMPO(G_SERIALE, CYCLE_KIND, "Attiva MED", GTCY_Labels, (ULONG)nomi_ser, GTCY_Active, (ULONG)ser, TAG_DONE)
    CAMPO(G_MEDCLOCK, CYCLE_KIND, "Clock di OctaMED", GTCY_Labels, (ULONG)nomi_mclk, GTCY_Active, (ULONG)mclk,
          GA_Disabled, ser != 1, TAG_DONE)          /* 0.26: solo senza cavo (col cavo il clock lo legge il Bridge) */
    CAMPO(G_BPM, INTEGER_KIND, "BPM del rack", GTIN_Number, (ULONG)bpm_rack, GTIN_MaxChars, 3, TAG_DONE)
    CAMPO(G_TEMPO_DA, CYCLE_KIND, "Tempo dei plugin", GTCY_Labels, (ULONG)nomi_tempo, GTCY_Active, (ULONG)tda, TAG_DONE)
    CAMPO(G_RISERVA, CYCLE_KIND, "Riserva audio", GTCY_Labels, (ULONG)nomi_ris, GTCY_Active, (ULONG)ris, TAG_DONE)
    CAMPO(G_USCITA, CYCLE_KIND, "Uscita audio", GTCY_Labels, (ULONG)nomi_usc, GTCY_Active, (ULONG)usc, TAG_DONE)
    nome_modo_ahi(modo_n, freq_n, nome_ahi, sizeof(nome_ahi));
    ng.ng_Width = larg - 92;
    CAMPO(G_AHI_NOME, TEXT_KIND, "Modo AHI", GTTX_Text, (ULONG)nome_ahi, GTTX_Border, TRUE, GA_Disabled, !usc, TAG_DONE)
    ng.ng_Width = larg;
    CAMPO(G_SCHERMO, CYCLE_KIND, "Schermo", GTCY_Labels, (ULONG)nomi_scr, GTCY_Active, (ULONG)scr_p, TAG_DONE)
#undef CAMPO
    ng.ng_Flags = PLACETEXT_IN; ng.ng_LeftEdge = scr->WBorLeft + 12 + eti + larg - 86; ng.ng_Width = 86;
    ng.ng_TopEdge = top + G_AHI_NOME * riga;
    ng.ng_GadgetText = (UBYTE *)"Scegli..."; ng.ng_GadgetID = G_AHI;
    gad[G_AHI] = g = CreateGadget(BUTTON_KIND, g, &ng, GA_Disabled, !usc, TAG_DONE);
    ng.ng_Flags = PLACETEXT_IN; ng.ng_Width = 100; ng.ng_TopEdge = top + (G_SCHERMO + 1) * riga + 10;
    ng.ng_LeftEdge = scr->WBorLeft + 12;                  ng.ng_GadgetText = (UBYTE *)"Salva";   ng.ng_GadgetID = G_SALVA;
    gad[G_SALVA] = g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = scr->WBorLeft + 12 + (pw_w - 24 - 100) / 2; ng.ng_GadgetText = (UBYTE *)"Usa";  ng.ng_GadgetID = G_USA;
    gad[G_USA] = g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = scr->WBorLeft + pw_w - 12 - 100;     ng.ng_GadgetText = (UBYTE *)"Annulla"; ng.ng_GadgetID = G_ANNULLA;
    gad[G_ANNULLA] = g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    if (!g) { FreeGadgets(lista); return; }
    pw = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr, WA_Title, (ULONG)"Preferenze di Amiga VST Rack",
        WA_Left, win->LeftEdge + 60, WA_Top, win->TopEdge + 40,
        WA_Width, pw_w + scr->WBorLeft + scr->WBorRight, WA_Height, ng.ng_TopEdge + ng.ng_Height + 10 + scr->WBorBottom,
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_Activate, TRUE, WA_AutoAdjust, TRUE,
        WA_Gadgets, (ULONG)lista,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | BUTTONIDCMP | STRINGIDCMP | CYCLEIDCMP | INTEGERIDCMP,
        TAG_DONE);
    if (!pw) { FreeGadgets(lista); return; }
    GT_RefreshWindow(pw, NULL);
    while (!fatto) {
        struct IntuiMessage *im;
        WaitPort(pw->UserPort);
        while (!fatto && (im = GT_GetIMsg(pw->UserPort))) {
            ULONG cl = im->Class;
            UWORD code = im->Code;
            struct Gadget *gg = (struct Gadget *)im->IAddress;
            GT_ReplyIMsg(im);
            if (cl == IDCMP_CLOSEWINDOW) fatto = 1;
            else if (cl == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(pw); GT_EndRefresh(pw, TRUE); }
            else if (cl == IDCMP_GADGETUP) {
                if (gg->GadgetID == G_LIB) {
                    lib = code;
                    GT_SetGadgetAttrs(gad[G_LIB_NOME], pw, NULL, GA_Disabled, lib != LIB_ALTRA, TAG_DONE);
                }
                else if (gg->GadgetID == G_SCHERMO) scr_p = code;
                else if (gg->GadgetID == G_INGRESSO) ing = code;
                else if (gg->GadgetID == G_SERIALE) { ser = code; GT_SetGadgetAttrs(gad[G_MEDCLOCK], pw, NULL, GA_Disabled, ser != 1, TAG_DONE); }
                else if (gg->GadgetID == G_MEDCLOCK) mclk = code;
                else if (gg->GadgetID == G_RISERVA) ris = code;
                else if (gg->GadgetID == G_TEMPO_DA) tda = code;
                else if (gg->GadgetID == G_USCITA) {
                    usc = code;
                    GT_SetGadgetAttrs(gad[G_AHI], pw, NULL, GA_Disabled, !usc, TAG_DONE);
                    GT_SetGadgetAttrs(gad[G_AHI_NOME], pw, NULL, GA_Disabled, !usc, TAG_DONE);
                }
                else if (gg->GadgetID == G_AHI) {
                    if (scegli_modo_ahi(pw, &modo_n, &freq_n)) {
                        nome_modo_ahi(modo_n, freq_n, nome_ahi, sizeof(nome_ahi));
                        GT_SetGadgetAttrs(gad[G_AHI_NOME], pw, NULL, GTTX_Text, (ULONG)nome_ahi, TAG_DONE);
                    }
                }
                else if (gg->GadgetID == G_ANNULLA) fatto = 1;
                else if (gg->GadgetID == G_SALVA || gg->GadgetID == G_USA) {
                    const char *ip_t = (const char *)((struct StringInfo *)gad[G_BRIDGE]->SpecialInfo)->Buffer;
                    LONG porta = ((struct StringInfo *)gad[G_PORTA]->SpecialInfo)->LongInt;
                    ULONG ip = leggi_ip(ip_t);
                    LONG bpm = ((struct StringInfo *)gad[G_BPM]->SpecialInfo)->LongInt;
                    if (!ip || porta < 1 || porta > 65535) { DisplayBeep(scr); continue; }   /* indirizzo o porta sbagliati */
                    if (bpm < 20 || bpm > 300) { DisplayBeep(scr); continue; }               /* 0.22: BPM fuori misura */
                    if (bpm != bpm_rack || tda != tempo_solo_rack) { bpm_rack = (int)bpm; tempo_solo_rack = tda; manda_tempo(1); }
                    med_clock = mclk == 0;                 /* 0.26: il lavoratore si aggancia o si toglie al prossimo giro */
                    if (nl_task) Signal(nl_task, SIGBREAKF_CTRL_F);
                    if (ip != ip_mac || porta != porta_regia) {   /* altro Bridge: ci si ricollega */
                        strcpy(testo_mac, ip_t); ip_mac = ip; porta_regia = (UWORD)porta;
                        stacca(); t_prova = 0;
                    }
                    strncpy(editor, (char *)((struct StringInfo *)gad[G_EDITOR]->SpecialInfo)->Buffer, sizeof(editor) - 1);
                    strncpy(dir_progetti, (char *)((struct StringInfo *)gad[G_PROGETTI]->SpecialInfo)->Buffer, sizeof(dir_progetti) - 1);
                    if (usc != uscita || modo_n != ahi_modo || freq_n != ahi_freq) {   /* altra uscita: si riparte */
                        int c;
                        for (c = 4; c <= 15; c++) if (a1_nostro[c]) {
                            char nome[32]; sprintf(nome, "RackA1 canale %d", c);
                            ferma_task(nome); a1_nostro[c] = 0; a1_lanciato[c] = secondi();
                        }
                        if (ahi_nostro) { ferma_task("RackAHI"); ahi_nostro = 0; ahi_lanciato = secondi(); }
                        uscita = usc; ahi_modo = modo_n; ahi_freq = freq_n;
                        manda_seriale();                        /* anche "USCI" al Bridge */
                    }
                    /* 0.18: cambiando la riserva i RackA1 NON si rilanciano piu' (hanno sempre CODA=24, bastano per
                     * tutte le scelte): il cambio e' senza interruzione */
                    if (ser != (midi_seriale ? 1 + med_via : 0) || ris != riserva) {
                        midi_seriale = ser != 0; if (ser) med_via = ser - 1; riserva = ris; manda_seriale();
                    }
                    {   /* libreria scritta a mano: vuota = si torna a camd.library */
                        const char *ln = (const char *)((struct StringInfo *)gad[G_LIB_NOME]->SpecialInfo)->Buffer;
                        int lib_cambia = lib != midi_lib || (lib == LIB_ALTRA && strcmp(ln, midi_lib_nome));
                        if (lib == LIB_ALTRA) {
                            if (!ln[0]) lib = LIB_CAMD;
                            else { strncpy(midi_lib_nome, ln, sizeof(midi_lib_nome) - 1); midi_lib_nome[sizeof(midi_lib_nome) - 1] = 0; }
                        }
                        if (lib_cambia || strcmp(ing ? cluster[ing - 1] : "", midi_in))
                            scegli_midi(lib, ing ? cluster[ing - 1] : "");
                    }
                    if (scr_p != schermo_proprio) {
                        schermo_proprio = scr_p;
                        if (gg->GadgetID != G_SALVA) scrivi_prefs("ENV:VSTRack.prefs");   /* Usa: vale fino allo spegnimento (ENV:) */
                        avvisa(scr_p ? "Schermo proprio: dal prossimo avvio del rack" : "Workbench: dal prossimo avvio del rack");
                    }
                    if (gg->GadgetID == G_SALVA) salva_prefs();
                    fatto = 1;
                }
            }
        }
    }
    CloseWindow(pw);
    FreeGadgets(lista);
    fai_menu();                                          /* elenca_cluster ha rifatto i nomi: il menu si rifa' con loro */
    da_ridisegnare = 1;
}

/* Chiusura con plugin caricati (scelta dell'utente 06/12/2026): chiedere ogni volta, con la possibilita' di salvare.
 * Se il rack si blocca o la rete cade, invece, i plugin restano caricati sul Mac (riaprendo si ritrova tutto). */
static int chiudi_dopo_salva = 0;

static void togli_tutti(void)
{
    int i;
    for (i = 0; i < TOT; i++) if (slot[i].stato) togli(i);
    if (midi_seriale) { UBYTE d[1] = {0}; manda("SERI", d, 1); }   /* rack chiuso: il cavo torna libero per il debug */
}

static int chiedi_chiusura(void)                         /* 1 = chiudere subito */
{
    struct EasyStruct es;
    APTR a[1];
    LONG n = 0, scelta;
    int i;
    for (i = 0; i < TOT; i++) if (slot[i].stato) n++;
    if (!n || coll != 2) return 1;
    es.es_StructSize = sizeof(es); es.es_Flags = 0;
    es.es_Title = (UBYTE *)"Amiga VST Rack";
    es.es_TextFormat = (UBYTE *)"Nel rack ci sono %ld plugin caricati sul Mac.\nChiudendo, cosa faccio?";
    es.es_GadgetFormat = (UBYTE *)"Salva e togli|Togli|Lasciali caricati|Annulla";
    a[0] = (APTR)n;
    scelta = EasyRequestArgs(win, &es, NULL, a);
    if (scelta == 1) {                                   /* chiude quando lo stato di tutti e' arrivato */
        if (salva_progetto()) chiudi_dopo_salva = 1;
        return 0;
    }
    if (scelta == 2) { togli_tutti(); return 1; }
    return scelta == 3;
}

static int eventi_rack(void)                              /* 1 = chiudere il programma */
{
    struct IntuiMessage *im;
    int fine = 0;
    while ((im = (struct IntuiMessage *)GetMsg(win->UserPort))) {
        ULONG cl = im->Class;
        UWORD code = im->Code;
        int x = im->MouseX - win->BorderLeft, y = im->MouseY - win->BorderTop;
        UWORD qual = im->Qualifier;
        ReplyMsg((struct Message *)im);
        if (cl == IDCMP_CLOSEWINDOW) { if (!chiudi_dopo_salva && chiedi_chiusura()) fine = 1; }
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) clic(x, y, qual);
        else if (cl == IDCMP_VANILLAKEY) { if (bpm_scrivo) bpm_tasto(code); else if (val_scrivo) val_tasto(code); }
        else if (cl == IDCMP_INACTIVEWINDOW) { if (bpm_scrivo) { bpm_scrivo = 0; bpm_rid |= BR_NUM; } if (val_scrivo) val_lascia(); }
        else if (cl == IDCMP_MENUPICK) {
            UWORD scelta = code;
            int rifai_menu = 0;
            while (scelta != MENUNULL && menu) {
                struct MenuItem *it = ItemAddress(menu, scelta);
                int c;
                if (!it) break;
                c = (int)GTMENUITEM_USERDATA(it);
                scelta = it->NextSelect;                 /* prima di agire: alcune voci rifanno il menu */
                switch (c) {
                case M_APRI:    apri_progetto(); break;
                case M_SALVA:   (void)salva_progetto(); break;
                case M_APPUNTI: apri_appunti(); break;
                case M_INFO:    informazioni(); break;
                case M_ESCI:    if (!chiudi_dopo_salva && chiedi_chiusura()) fine = 1; break;
                case M_POS_SALVA: salva_posizioni(); break;
                case M_POS_SERIE: posizioni_di_serie(); break;
                case M_MIXER:   apri_mixer(); break;
                case M_FADER:   apri_fader(); break;
                case M_REGISTRA: apri_registra(); break;
                case M_TASTIERA: apri_tastiera(); break;
                case M_AVVISI_SHELL:
                    avvisi_shell = (it->Flags & CHECKED) ? 1 : 0;
                    if (avvisi_shell) { avviso[0] = 0; piede_rid = 1; } else chiudi_avvisi_shell();
                    salva_prefs_zitto();
                    avvisa(avvisi_shell ? "Gli avvisi arrivano qui (il piede del rack resta fermo)" : "Avvisi di nuovo nel piede del rack");
                    break;
                case M_SCHERMO:
                    schermo_proprio = (it->Flags & CHECKED) ? 1 : 0;
                    salva_prefs_zitto();
                    avvisa(schermo_proprio ? "Schermo proprio: dal prossimo avvio del rack" : "Workbench: dal prossimo avvio del rack");
                    break;
                case M_MIDI_AGGIORNA: rifai_menu = 1; break;
                case M_PREFS:   preferenze(); scelta = MENUNULL; break;
                case M_SERIALE:
                    midi_seriale = (it->Flags & CHECKED) ? 1 : 0;   /* MENUTOGGLE: Intuition ha gia' cambiato il segno (via: dalle prefs) */
                    manda_seriale(); salva_prefs(); da_ridisegnare = 1;
                    break;     /* menu rifatto: le voci vecchie non valgono piu' */
                default:
                    if (c >= M_MIDI_SPENTO && c <= M_MIDI_SPENTO + n_cluster) {
                        int i = c - M_MIDI_SPENTO;
                        scegli_midi(i ? (midi_lib == LIB_NESSUNA ? LIB_CAMD : midi_lib) : midi_lib, i ? cluster[i - 1] : "");
                        salva_prefs();                   /* la scelta dell'ingresso resta anche alla prossima apertura */
                        scelta = MENUNULL;
                    }
                }
            }
            if (rifai_menu) fai_menu();
        }
        else if (cl == IDCMP_REFRESHWINDOW) { BeginRefresh(win); EndRefresh(win, TRUE); da_ridisegnare = 1; }
    }
    return fine;
}

/* ======================================================================================================
 * AVVIO
 * ====================================================================================================== */
static ULONG leggi_ip(const char *t)
{
    ULONG a = 0, v = 0;
    int parti = 0;
    for (;; t++) {
        if (*t >= '0' && *t <= '9') { v = v * 10 + (*t - '0'); if (v > 255) return 0; }
        else if (*t == '.' || *t == 0) { a = (a << 8) | v; v = 0; parti++; if (!*t) break; }
        else return 0;
    }
    return parti == 4 ? a : 0;
}

/* messaggio per l'utente: dalla Shell una riga, dal Workbench una richiesta (li' la Shell non c'e') */
static void dillo(const char *t)
{
    if (da_wb && IntuitionBase) {
        struct EasyStruct es;
        APTR a[1];
        es.es_StructSize = sizeof(es); es.es_Flags = 0;
        es.es_Title = (UBYTE *)"Amiga VST Rack"; es.es_TextFormat = (UBYTE *)"%s"; es.es_GadgetFormat = (UBYTE *)"OK";
        a[0] = (APTR)t;
        EasyRequestArgs(NULL, &es, NULL, a);
    } else Printf("VSTRack: %s\n", t);
}

/* lanciato dal Workbench: le impostazioni vengono dai tooltype dell'icona (fra parentesi = spenti)
 *   BRIDGE=indirizzo del Bridge (MAC= vale ancora)   PORTA=porta della regia   EDITOR=programma per gli appunti */
static void leggi_icona(void)
{
    struct WBArg *wa;
    struct DiskObject *dob;
    BPTR vecchia;
    STRPTR v;
    if (!_WBenchMsg || _WBenchMsg->sm_NumArgs < 1) return;
    if (!(IconBase = OpenLibrary("icon.library", 37))) return;
    wa = &_WBenchMsg->sm_ArgList[0];
    vecchia = CurrentDir(wa->wa_Lock);
    dob = GetDiskObject(wa->wa_Name);
    CurrentDir(vecchia);
    if (dob) {
        STRPTR *tt = (STRPTR *)dob->do_ToolTypes;
        if (tt && ((v = FindToolType(tt, "BRIDGE")) || (v = FindToolType(tt, "MAC")))) {
            strncpy(testo_mac, (char *)v, sizeof(testo_mac) - 1); testo_mac[sizeof(testo_mac) - 1] = 0;
        }
        if (tt && (v = FindToolType(tt, "PORTA"))) {
            LONG n;
            if (StrToLong(v, &n) > 0 && n > 0 && n < 65536) porta_regia = (UWORD)n;
        }
        if (tt && (v = FindToolType(tt, "EDITOR"))) {
            strncpy(editor, (char *)v, sizeof(editor) - 1); editor[sizeof(editor) - 1] = 0;
        }
        if (tt && (v = FindToolType(tt, "SCHERMO"))) {                /* SCHERMO=PROPRIO oppure SCHERMO=WB */
            if (MatchToolValue(v, (STRPTR)"PROPRIO")) schermo_proprio = 1;
            else if (MatchToolValue(v, (STRPTR)"WB") || MatchToolValue(v, (STRPTR)"WORKBENCH")) schermo_proprio = 0;
        }
        FreeDiskObject(dob);
    }
    CloseLibrary(IconBase); IconBase = NULL;
}

int main(void)
{
    LONG arg[3] = {0, 0, 0};
    struct RDArgs *rd;
    struct Screen *scr = NULL;
    int rc = 20, i, fine = 0;
    BPTR l;

    strcpy(testo_mac, "192.168.0.92");
    /* la cartella del programma, per lanciare RackA1 e RackFinestra che stanno li' */
    cartella[0] = 0;
    if ((l = GetProgramDir()) && NameFromLock(l, cartella, sizeof(cartella) - 2)) {
        int n = strlen(cartella);
        if (n && cartella[n - 1] != ':' && cartella[n - 1] != '/') strcat(cartella, "/");
    }
    nome_in(dir_progetti, cartella, "Progetti");
    leggi_prefs();                                       /* poi tooltype o argomenti, che vincono */
    da_wb = _WBenchMsg != NULL;
    if (da_wb) {
        leggi_icona();
    } else {
        rd = ReadArgs("BRIDGE=MAC/K,PORTA/N,EDITOR/K", arg, NULL);
        if (!rd) { PrintFault(IoErr(), "VSTRack"); return 10; }
        if (arg[0]) { strncpy(testo_mac, (char *)arg[0], sizeof(testo_mac) - 1); testo_mac[sizeof(testo_mac) - 1] = 0; }
        if (arg[1]) porta_regia = (UWORD)*(LONG *)arg[1];
        if (arg[2]) { strncpy(editor, (char *)arg[2], sizeof(editor) - 1); editor[sizeof(editor) - 1] = 0; }
        FreeArgs(rd);
    }
    if (!(ip_mac = leggi_ip(testo_mac))) {
        char t[80];
        sprintf(t, "Indirizzo del Bridge sbagliato: %.40s", testo_mac);
        dillo(t);
        return 10;
    }

    for (i = 0; i < SLOT_MAX; i++) { slot[i].arne = 14; slot[i].vol = 100; }
    if ((l = CreateDir((STRPTR)dir_progetti))) UnLock(l);
    GadToolsBase = OpenLibrary("gadtools.library", 39);       /* menu e Preferenze */
    AslBase = OpenLibrary("asl.library", 38);                 /* senza: SALVA/APRI lo dicono nel piede */

    if (!(CyberGfxBase = OpenLibrary("cybergraphics.library", 40))) { dillo("cybergraphics.library non c'e'"); goto fine; }
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 3))) { dillo("bsdsocket.library non c'e': rete spenta?"); goto fine; }
    if (!(buf = AllocVec(W * H * 3, MEMF_ANY))) { dillo("memoria insufficiente"); goto fine; }
    if (!(plug_s = AllocVec(sizeof(struct Plug) * PLUG_MAX, MEMF_ANY | MEMF_CLEAR))) { dillo("memoria insufficiente"); goto fine; }
    plug = plug_s;

    if (schermo_proprio) {
        /* uguale al Workbench (che e' RTG): modo, profondita', colori e caratteri. Pubblico, cosi' ci vanno anche
         * VSTKeys e RackFinestra. Se non si apre, si resta sul Workbench. */
        struct Screen *s = OpenScreenTags(NULL, SA_LikeWorkbench, TRUE, SA_PubName, (ULONG)NOME_SCHERMO,
                                          SA_Title, (ULONG)titolo_rack, SA_ShowTitle, TRUE,
                                          SA_SharePens, TRUE, SA_FullPalette, TRUE, TAG_DONE);
        if (s) { PubScreenStatus(s, 0); mio_schermo = 1; schermo_nostro = s; }
    }
    if (!(scr = blocca_schermo())) goto fine;
    if (!__GetCyberMapAttr(CyberGfxBase, scr->RastPort.BitMap, CYBRMATTR_ISCYBERGFX)) {
        dillo(mio_schermo ? "Lo schermo proprio non e' RTG: VSTRack disegna a 24 bit." : "Il Workbench non e' uno schermo RTG: VSTRack disegna a 24 bit.");
        goto fine;
    }
    for (i = 0; i < 6; i++) {
        ULONG c = colore_penna[i];
        penna[i] = ObtainBestPen(scr->ViewPort.ColorMap, ((c >> 16) & 255) * 0x01010101UL, ((c >> 8) & 255) * 0x01010101UL,
                                 (c & 255) * 0x01010101UL, OBP_Precision, PRECISION_EXACT, TAG_DONE);
    }
    if (GadToolsBase) vi = GetVisualInfo(scr, TAG_DONE);
    win = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr,
        rack_x >= 0 && rack_y >= 0 ? WA_Left : TAG_IGNORE, rack_x,
        rack_x >= 0 && rack_y >= 0 ? WA_Top : TAG_IGNORE, rack_y,
        WA_InnerWidth, W, WA_InnerHeight, H,
        WA_Title, (ULONG)titolo_rack,
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
        WA_Activate, TRUE, WA_NewLookMenus, TRUE, WA_SmartRefresh, TRUE, WA_AutoAdjust, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_REFRESHWINDOW | IDCMP_MENUPICK | IDCMP_VANILLAKEY | IDCMP_INACTIVEWINDOW,
        TAG_DONE);
    if (!win) { dillo("La finestra non si apre"); goto fine; }
    io_proc = (struct Process *)FindTask(NULL);       /* 0.23: "inserire il volume..." sullo schermo del rack, non nascosta */
    wptr_prima = io_proc->pr_WindowPtr; io_proc->pr_WindowPtr = (APTR)win;
    if (schermo_proprio && !mio_schermo) avvisa("Lo schermo proprio non si apre: il rack e' sul Workbench");
    nl_midi_rifai = 1;                                   /* 0.25: CAMD la apre il lavoratore */
    avvia_lavoratore();
    avvia_cpu();                                         /* 0.27: il misuratore della CPU */
    apri_sveglia();
    alza_rete();
    fai_menu();
    prepara_finestra();
    if (!da_wb) Printf("VSTRack: Bridge %s porta %ld\n", testo_mac, (LONG)porta_regia);
    rc = 0;
    prova_collegamento();
    disegna_rack();

    while (!fine) {
        fd_set rf, wf;
        struct timeval tv;
        ULONG sigs = SIGBREAKF_CTRL_C | (1UL << win->UserPort->mp_SigBit) | (ewin ? (1UL << ewin->UserPort->mp_SigBit) : 0)
                   | (mwin ? (1UL << mwin->UserPort->mp_SigBit) : 0) | (rwin ? (1UL << rwin->UserPort->mp_SigBit) : 0)
                   | (fwin ? (1UL << fwin->UserPort->mp_SigBit) : 0) | (lwin ? (1UL << lwin->UserPort->mp_SigBit) : 0);
        if (sv_in_volo) sigs |= 1UL << sv_porta->mp_SigBit;
        LONG n;
        int led_prima = stato_led();
        FD_ZERO(&rf); FD_ZERO(&wf);
        if (cs >= 0) { if (coll == 1) FD_SET(cs, &wf); else FD_SET(cs, &rf); }
        if (led_midi_acceso || led_da_rifare || bpm_rid || cpu_rid || pezzi_in_sospeso() || mixer_in_attesa() || fader_in_attesa() || fad_rid_strisce || fad_rid_vol || fad_rid_muto) { tv.tv_sec = 0; tv.tv_usec = 50000; }      /* LED MIDI accesi: si torna presto a spegnerli */
        else                 { tv.tv_sec = 1; tv.tv_usec = 0; }
        n = WaitSelect(cs >= 0 ? cs + 1 : 0, &rf, &wf, NULL, (void *)&tv, &sigs);
        if (sigs & SIGBREAKF_CTRL_C) break;
        if (sv_in_volo && CheckIO((struct IORequest *)sv)) { WaitIO((struct IORequest *)sv); sv_in_volo = 0; }
        note_segui();                                    /* CAMD, OctaMED e VSTKeys: li legge il lavoratore delle note */
        if (n > 0 && cs >= 0) {
            if (coll == 1 && FD_ISSET(cs, &wf)) collegamento_finito();
            else if (coll == 2 && FD_ISSET(cs, &rf)) ricevi();
        }
        if (coll == 1 && secondi() - t_prova > 5) stacca();                 /* il Mac non risponde */
        if (cs < 0 && secondi() - t_prova >= 3) { prova_collegamento(); da_ridisegnare = 1; }
        if (eventi_rack()) fine = 1;
        eventi_elenco();
        eventi_mixer();
        eventi_lista();                                  /* 0.20: lista INGRESSO/USCITA del FX */
        mixer_tempo(0);                                  /* INGRESSO/USCITA del MIXER fermi da 0,6 s: al Bridge */
        eventi_fader();
        fader_tempo();                                   /* trascinando: al Bridge ogni 40 ms; strisce da rifare */
        if (fad_rid && fwin) disegna_fader();
        if (mix_rid && mwin) disegna_mixer();
        eventi_registra();
        if (reg_rid && rwin) disegna_registra();
        else if (reg_rid_stato && rwin) disegna_stato_registra();
        else if (reg_rid_tempo && rwin) disegna_tempo_registra();
        if (lista_cambiata && ewin) { fai_gruppi(); fai_righe(); disegna_elenco(); }
        if (led_prima != stato_led()) da_ridisegnare = 1;
        {   /* 0.20: un RackA1 fermato e richiesto di nuovo entro 5 s non si rilanciava piu' (nessun evento dopo):
             * ogni 2 s si ricontrolla (pochi FindTask, niente disegno) */
            static ULONG t_canali = 0;
            if (coll == 2 && secondi() - t_canali >= 2) { t_canali = secondi(); aggiorna_canali(); }
        }
        if (avviso[0] && !spez_attesi && secondi() - t_avviso > 8) { avviso[0] = 0; piede_rid = 1; }
        if (chiudi_dopo_salva && !spez_attesi) {           /* "Salva e togli": salvato (o rete caduta) */
            if (coll == 2) togli_tutti();
            fine = 1;
        }
        if (da_ridisegnare) { disegna_rack(); rec_tasto_rid = 0; piede_rid = 0; }
        else {
            if (rec_tasto_rid) disegna_tasto_rec();
            if (piede_rid) disegna_piede();
            if (bpm_rid) disegna_bpm();
        }
        bpm_tempo(0);
        cpu_rapporto();                                  /* 0.27: ogni 2 s */
        if (cpu_rid && !da_ridisegnare) disegna_cpu();
        {   static ULONG t_rete = 0;                       /* Miami riavviato? i task nuovi ripartono bassi */
            if (secondi() - t_rete >= 5) { alza_rete(); aggiorna_canali(); t_rete = secondi(); }
        }
        if (led_midi_acceso) {
            ULONG ora = millis();
            for (i = 0; i < SLOT_VIS; i++)
                if ((led_midi_acceso & (1UL << i)) && (LONG)(ora - led_midi_fino[i]) >= 0) disegna_led_midi(i, 0);
        }
        if (!da_ridisegnare)                              /* 0.26: pezzi dei moduli saltati (schermo bloccato) */
            for (i = 0; i < SLOT_VIS; i++) if (pezzi_rid[i]) ridisegna_pezzi(i, pezzi_rid[i]);
        if (led_da_rifare && !da_ridisegnare)             /* LED saltati mentre lo schermo era bloccato */
            for (i = 0; i < SLOT_VIS; i++)
                if (led_da_rifare & (1UL << i)) disegna_led_midi(i, (led_midi_acceso >> i) & 1);
    }

fine:
    bpm_tempo(1);
    chiudi_elenco();
    chiudi_mixer();
    chiudi_fader();
    chiudi_registra();
    for (i = 4; i <= 15; i++) if (a1_nostro[i]) { char nome[32]; sprintf(nome, "RackA1 canale %d", i); ferma_task(nome); }
    /* 0.18 (l'utente 08/12/2026: "esco e rimane la tastiera sul WB"): chiudendo il rack si chiudono anche i suoi
     * compagni con una finestra, VSTKeys e RackFinestra (anche se l'aveva lanciato qualcun altro: e' solo nostro). */
    ferma_tastiera();
    ferma_task("RackFinestra");
    if (pri_nostra != -200) SetTaskPri(FindTask(NULL), pri_nostra);
    chiudi_ahi();
    chiudi_sveglia();
    rimetti_rete();
    ferma_cpu();
    ferma_lavoratore();                                  /* chiude anche CAMD */
    chiudi_avvisi_shell();
    if (io_proc) io_proc->pr_WindowPtr = wptr_prima;     /* prima di chiudere la finestra */
    if (win) { if (menu) ClearMenuStrip(win); CloseWindow(win); }
    if (menu) FreeMenus(menu);
    if (vi) FreeVisualInfo(vi);
    if (scr) {
        for (i = 0; i < 6; i++) if (penna[i] >= 0) ReleasePen(scr->ViewPort.ColorMap, penna[i]);
        UnlockPubScreen(NULL, scr);
    }
    if (schermo_nostro) {
        /* lo schermo si chiude solo vuoto: VSTKeys e RackFinestra hanno avuto Ctrl-C, si aspetta che chiudano
         * (al massimo ~60 s; ogni 10 s un lampo, per far vedere che si aspetta una finestra di un altro programma) */
        int k;
        PubScreenStatus(schermo_nostro, PSNF_PRIVATE);
        for (k = 0; k < 60 && !CloseScreen(schermo_nostro); k++) { if (k % 10 == 9) DisplayBeep(schermo_nostro); Delay(50); }
    }
    if (cs >= 0) CloseSocket(cs);
    if (mbuf) FreeVec(mbuf);
    if (fbuf) FreeVec(fbuf);
    if (rbuf) FreeVec(rbuf);
    if (plug_s) FreeVec(plug_s);
    if (plug_e) FreeVec(plug_e);
    if (buf) FreeVec(buf);
    for (i = 0; i < TOT; i++) if (spez_fh[i]) Close(spez_fh[i]);
    if (AslBase) CloseLibrary(AslBase);
    if (GadToolsBase) CloseLibrary(GadToolsBase);
    if (SocketBase) CloseLibrary(SocketBase);
    if (CyberGfxBase) CloseLibrary(CyberGfxBase);
    (void)versione;
    return rc;
}
