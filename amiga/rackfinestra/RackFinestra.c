/* RackFinestra - AmigaVSTRack Fase A4 (06/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Mostra sull'Amiga la finestra ORIGINALE di un plugin che gira sul Mac (AudioGridder + bridge.py --finestra)
 * e rimanda al Mac i clic del mouse.
 *   - ascolta in TCP (porta 9002); il Mac si collega
 *   - "WIND" apre la finestra sul Workbench (deve essere RTG: si disegna con WritePixelArray RGB24)
 *   - "RECT" rettangolo RGB24, crudo o compresso LZ4 (decodificatore nostro, lo stesso provato in DecompTest)
 *   - etichette sconosciute: si saltano (protocollo aperto per le skin di domani)
 *   - mouse: "MOUS" verso il Mac; chiudere la finestra manda "CHIU" ed esce
 *   - 0.2: finestra ridimensionabile. "SIZE" dice al Mac quanto spazio c'e' (all'inizio lo schermo, poi la finestra):
 *     il Mac rimpicciolisce l'immagine (anche per i plugin che sul Mac non si ridimensionano)
 *   - 0.3: doppio clic (Kontakt: caricare uno strumento dal browser)
 *   - 0.4: per il rack (VSTRack): chiudere la finestra NON chiude il programma (manda "CHIU", stacca il Mac e
 *     aspetta il prossimo plugin); il task si chiama "RackFinestra" (VSTRack lo trova con FindTask)
 *   - 0.6: tastiera. I tasti premuti nella finestra vanno al plugin ("TAST"): si possono scrivere i valori nei campi
 *     (le manopole con il numero sotto, FabFilter...). Il carattere lo fa la keymap dell'Amiga, il Mac lo ribatte
 *     con la sua tastiera. Amiga+C/V/X/A/Z diventano Cmd+... sul Mac (copia, incolla, taglia, tutto, annulla).
 *   - 0.11 (24/12/2026, l'utente: cambio preset "quasi 4 secondi di ritardo, e troppo"): IMMAGINI PIU' LEGGERE.
 *     Il byte 9 dei RECT (prima sempre 0) dice il formato: 0 RGB24, 1 RGB565, 2 indici 8 bit con la tavolozza di
 *     "PALE". Si tiene una seconda copia nel formato di arrivo (il delta XOR e' fatto li'), poi il rettangolo si
 *     converte in RGB24 nella copia di sempre e si disegna come prima. CAPA: bit 1|2|4 + formato voluto (COLORI=).
 * Il protocollo completo e' scritto in Fase_A2/Mac/finestra.py e in BridgeSwift/Sources/AmigaVSTBridge/Finestra.swift.
 *
 * Uso: RackFinestra [PORTA=n] [PRI=n] [COLORI=8|16|24]   (senza COLORI sceglie il Bridge: 8 bit)
 */
#define __ASM__
#define __REG__(r, t) t
#define __CLIB_PROTOTYPE(x) x
#define __STDARGS__
#include <exec/types.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <devices/inputevent.h>
#include <graphics/gfx.h>
#include <utility/tagitem.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/keymap.h>
#include <libraries/bsdsocket.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/filio.h>
#include <netinet/in.h>
#include <string.h>

static const char versione[] = "$VER: RackFinestra 0.11 (24.12.2026) AmigaVSTRack - SkIzZoLFs / LfsCrew";

/* 0.7 / 0.2 (08/12/2026): se il rack ha il suo schermo pubblico "AMIGAVSTRACK" la finestra va li', altrimenti sul Workbench */
static struct Screen *schermo_rack(void)
{
    struct Screen *s = LockPubScreen((STRPTR)"AMIGAVSTRACK");
    return s ? s : LockPubScreen(NULL);
}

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

#define SCORTA     16                    /* byte in piu' in fondo ai buffer: LZ4 copia a gruppi di 4 */
#define MSG_MAX    (8UL * 1024 * 1024)   /* un messaggio piu' grande e' un errore */
#define PER_GIRO   (32L * 1024)          /* byte letti al massimo prima di tornare a guardare il mouse (0.2: era 256 KB, i tasti ritardavano) */

struct Library *SocketBase = NULL;
struct Library *KeymapBase = NULL;

static struct Window *win = NULL;
static UWORD img_w, img_h;
static int sinistro = 0, destro = 0;     /* tasti del mouse premuti dentro la finestra */
static ULONG clic_s = 0, clic_m = 0;     /* ora dell'ultimo clic sinistro (per riconoscere il doppio clic) */
static int  doppio = 0;                  /* il clic in corso e' il secondo di un doppio clic */
static char titolo[80];

static LONG   cs_glob = -1;              /* il collegamento col Mac (per "SIZE" da dentro esegui) */
static UBYTE  hdr[8];
static ULONG  hdr_n;
static UBYTE *msg = NULL;
static ULONG  msg_cap, msg_len, msg_n;
static int    in_corpo;
static UBYTE *pix = NULL;
static ULONG  pix_cap;
static ULONG  n_rect, n_byte;
/* 0.9 (08/12/2026, l'utente: "apre a blocchi", "poco frizzante"): copia dell'immagine in memoria. I RECT si compongono
 * qui (tipo 2 = delta XOR con quella di prima) e si disegnano TUTTI insieme al "QFIN" del Mac (immagine finita).
 * Con un Mac vecchio (nessun QFIN visto) si disegna subito come prima. */
static UBYTE *img = NULL;
static ULONG  img_cap = 0;
static int    qfin_visto = 0;
#define SPORCHI 32
static UWORD  sp_x[SPORCHI], sp_y[SPORCHI], sp_w[SPORCHI], sp_h[SPORCHI];
static int    n_sporchi = 0;
static UWORD  bb_x0, bb_y0, bb_x1, bb_y1;  /* rettangolo che li contiene tutti (se sono troppi) */
/* 0.11: copia nel formato di arrivo (2 byte RGB565 o 1 byte indice per punto) e tavolozza degli indici */
static UBYTE *fimg = NULL;
static ULONG  fimg_cap = 0;
static UBYTE  fimg_bpp = 0;              /* 0 = nessuna copia valida */
static UBYTE  pal[768];
static UBYTE  colori_voluti = 0;         /* CAPA byte 2: 0 = sceglie il Bridge, 1 = 24, 2 = 16, 3 = 8 bit */

/* ---------- LZ4 block (come DecompTest, provato sulla V4) ---------- */
static LONG de_lz4(const UBYTE *s, ULONG ns, UBYTE *d, ULONG nd)
{
    const UBYTE *fs = s + ns;
    UBYTE *d0 = d, *fd = d + nd;
    for (;;) {
        ULONG tok, lit, mat, off;
        UBYTE *m;
        if (s >= fs) return -1;
        tok = *s++;
        lit = tok >> 4;
        if (lit == 15) { UBYTE b; do { if (s >= fs) return -1; b = *s++; lit += b; } while (b == 255); }
        if ((ULONG)(fs - s) < lit || (ULONG)(fd - d) < lit) return -1;
        {
            UBYTE *e = d + lit;
            while (d < e) { *(ULONG *)d = *(const ULONG *)s; d += 4; s += 4; }
            s -= (d - e); d = e;
        }
        if (s >= fs) break;
        if (fs - s < 2) return -1;
        off = (ULONG)s[0] | ((ULONG)s[1] << 8);
        s += 2;
        if (off == 0 || off > (ULONG)(d - d0)) return -1;
        mat = (tok & 15) + 4;
        if ((tok & 15) == 15) { UBYTE b; do { if (s >= fs) return -1; b = *s++; mat += b; } while (b == 255); }
        if ((ULONG)(fd - d) < mat) return -1;
        m = d - off;
        if (off >= 4) {
            UBYTE *e = d + mat;
            while (d < e) { *(ULONG *)d = *(const ULONG *)m; d += 4; m += 4; }
            d = e;
        } else {
            while (mat--) *d++ = *m++;
        }
    }
    return (LONG)(d - d0);
}

/* ---------- buffer che crescono ---------- */
static UBYTE *cresci(UBYTE *p, ULONG *cap, ULONG serve)
{
    ULONG nuovo;
    if (serve + SCORTA <= *cap) return p;
    if (p) FreeMem(p, *cap);
    nuovo = serve + SCORTA;
    if (nuovo < 65536) nuovo = 65536;
    p = AllocMem(nuovo, MEMF_PUBLIC);
    *cap = p ? nuovo : 0;
    return p;
}

static UWORD u16(const UBYTE *p) { return (UWORD)((p[0] << 8) | p[1]); }

/* ---------- finestra ---------- */
/* larghezza/altezza utili adesso (la finestra puo' essere stata stretta da WA_AutoAdjust o dall'utente) */
static int dentro_w(void) { return win->Width - win->BorderLeft - win->BorderRight; }
static int dentro_h(void) { return win->Height - win->BorderTop - win->BorderBottom; }
/* posizione della finestra: quella salvata da VSTRack (menu Finestre > Salva posizione, ENV:VSTRack.prefs,
 * righe FINESTRA_X= e FINESTRA_Y=), poi quella dove l'utente l'ha lasciata l'ultima volta */
static LONG pos_x = -1, pos_y = -1;

static void leggi_posizione(void)
{
    char riga[300];
    BPTR h = Open("ENV:VSTRack.prefs", MODE_OLDFILE);
    if (!h) return;
    while (FGets(h, riga, sizeof(riga))) {
        LONG v;
        if (!strncmp(riga, "FINESTRA_X=", 11) && StrToLong(riga + 11, &v) > 0) pos_x = v;
        if (!strncmp(riga, "FINESTRA_Y=", 11) && StrToLong(riga + 11, &v) > 0) pos_y = v;
    }
    Close(h);
}

static void chiudi_finestra(void)
{
    if (win) { pos_x = win->LeftEdge; pos_y = win->TopEdge; CloseWindow(win); win = NULL; }
}

static void manda(LONG cs, const char *tag, const UBYTE *d, ULONG n);

/* dice al Mac quanto spazio c'e' per l'immagine */
static void manda_spazio(LONG cs, int w, int h)
{
    UBYTE d[4];
    if (w < 32) w = 32;
    if (h < 32) h = 32;
    if (w > 4000) w = 4000;
    if (h > 4000) h = 4000;
    d[0] = (UBYTE)(w >> 8); d[1] = (UBYTE)w; d[2] = (UBYTE)(h >> 8); d[3] = (UBYTE)h;
    manda(cs, "SIZE", d, 4);
}

/* spazio massimo sul Workbench: lo schermo meno bordi, barra del titolo e gadget di ridimensionamento (stima) */
static void spazio_schermo(LONG cs)
{
    struct Screen *scr = schermo_rack();
    if (!scr) return;
    manda_spazio(cs, scr->Width - scr->WBorLeft - 18 - 4,
                 scr->Height - (scr->BarHeight + 1) - (scr->WBorTop + scr->Font->ta_YSize + 1) - 12);
    UnlockPubScreen(NULL, scr);
}

/* la finestra e' gia' aperta: la si porta alla misura nuova senza chiuderla (resta dove l'utente l'ha messa) */
static void adatta_finestra(UWORD w, UWORD h)
{
    struct Screen *scr = win->WScreen;
    LONG nw = (LONG)w + win->BorderLeft + win->BorderRight, nh = (LONG)h + win->BorderTop + win->BorderBottom;
    LONG x = win->LeftEdge, y = win->TopEdge;
    if (dentro_w() == w && dentro_h() == h) return;          /* gia' giusta: niente NEWSIZE, niente rincorse */
    if (nw > scr->Width) nw = scr->Width;
    if (nh > scr->Height) nh = scr->Height;
    if (x + nw > scr->Width) x = scr->Width - nw;
    if (y + nh > scr->Height) y = scr->Height - nh;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    ChangeWindowBox(win, x, y, nw, nh);
}

static int apri_finestra(UWORD w, UWORD h)
{
    struct Screen *scr;
    chiudi_finestra();
    sinistro = destro = 0; doppio = 0; clic_s = clic_m = 0;
    if (!(scr = schermo_rack())) return 0;
    if (!__GetCyberMapAttr(CyberGfxBase, scr->RastPort.BitMap, CYBRMATTR_ISCYBERGFX)) {
        UnlockPubScreen(NULL, scr);
        PutStr("Il Workbench non e' uno schermo RTG: serve per disegnare la finestra del plugin.\n");
        return 0;
    }
    if (pos_x < 0 || pos_y < 0) leggi_posizione();
    win = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr,
        pos_x >= 0 && pos_y >= 0 ? WA_Left : TAG_IGNORE, pos_x,
        pos_x >= 0 && pos_y >= 0 ? WA_Top : TAG_IGNORE, pos_y,
        WA_InnerWidth, w, WA_InnerHeight, h,
        WA_Title, (ULONG)titolo,
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
        WA_SizeGadget, TRUE, WA_SizeBBottom, TRUE,
        WA_MinWidth, 120, WA_MinHeight, 80, WA_MaxWidth, ~0UL, WA_MaxHeight, ~0UL,
        WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_ReportMouse, TRUE, WA_AutoAdjust, TRUE,
        WA_SmartRefresh, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_NEWSIZE | IDCMP_RAWKEY,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    if (!win) { PutStr("La finestra non si apre (schermo troppo piccolo o memoria?)\n"); return 0; }
    SetAPen(win->RPort, 1);
    return 1;
}


/* da img a schermo: un rettangolo, tagliato sulla finestra */
static void mostra_img(UWORD x, UWORD y, UWORD w, UWORD h)
{
    int dw, dh;
    if (!win || !img) return;
    dw = dentro_w() - x; dh = dentro_h() - y;
    if (dw <= 0 || dh <= 0) return;
    if (dw > w) dw = w;
    if (dh > h) dh = h;
    __WritePixelArray(CyberGfxBase, (APTR)img, x, y, (UWORD)(img_w * 3), win->RPort,
                      (UWORD)(win->BorderLeft + x), (UWORD)(win->BorderTop + y), (UWORD)dw, (UWORD)dh, RECTFMT_RGB);
}

static void segna_sporco(UWORD x, UWORD y, UWORD w, UWORD h)
{
    if (!n_sporchi) { bb_x0 = x; bb_y0 = y; bb_x1 = x + w; bb_y1 = y + h; }
    else {
        if (x < bb_x0) bb_x0 = x;
        if (y < bb_y0) bb_y0 = y;
        if (x + w > bb_x1) bb_x1 = x + w;
        if (y + h > bb_y1) bb_y1 = y + h;
    }
    if (n_sporchi < SPORCHI) { sp_x[n_sporchi] = x; sp_y[n_sporchi] = y; sp_w[n_sporchi] = w; sp_h[n_sporchi] = h; }
    n_sporchi++;
}

/* "QFIN": l'immagine e' completa, si mostra tutta insieme */
static void disegna_sporchi(void)
{
    int i;
    if (n_sporchi > SPORCHI) mostra_img(bb_x0, bb_y0, (UWORD)(bb_x1 - bb_x0), (UWORD)(bb_y1 - bb_y0));
    else for (i = 0; i < n_sporchi; i++) mostra_img(sp_x[i], sp_y[i], sp_w[i], sp_h[i]);
    n_sporchi = 0;
}

/* "WIND": copia in memoria della misura nuova, nera */
static void prepara_img(void)
{
    ULONG serve = (ULONG)img_w * img_h * 3;
    n_sporchi = 0;
    fimg_bpp = 0;
    if (!serve) return;
    if (!(img = cresci(img, &img_cap, serve))) { PutStr("memoria insufficiente per la copia dell'immagine: disegno diretto\n"); return; }
    memset(img, 0, serve);
}

/* 0.11: da formato di arrivo a RGB24, un rettangolo della copia fimg dentro img */
static void converti(UWORD x, UWORD y, UWORD w, UWORD h)
{
    ULONG r, k;
    for (r = 0; r < h; r++) {
        UBYTE *d = img + ((ULONG)(y + r) * img_w + x) * 3;
        const UBYTE *s = fimg + ((ULONG)(y + r) * img_w + x) * fimg_bpp;
        if (fimg_bpp == 2) {
            for (k = 0; k < w; k++, s += 2, d += 3) {
                UWORD v = (UWORD)(s[0] << 8 | s[1]);
                UBYTE c;
                c = (UBYTE)(v >> 11);          d[0] = (UBYTE)(c << 3 | c >> 2);
                c = (UBYTE)((v >> 5) & 63);    d[1] = (UBYTE)(c << 2 | c >> 4);
                c = (UBYTE)(v & 31);           d[2] = (UBYTE)(c << 3 | c >> 2);
            }
        } else {
            for (k = 0; k < w; k++, d += 3) {
                const UBYTE *c = pal + s[k] * 3;
                d[0] = c[0]; d[1] = c[1]; d[2] = c[2];
            }
        }
    }
}

static void disegna(const UBYTE *p, ULONG n)
{
    UWORD x, y, w, h;
    UBYTE tipo, fmt, bpp;
    ULONG crudi;
    const UBYTE *dati;
    int dw, dh;
    if (!win || n < 12) return;
    x = u16(p); y = u16(p + 2); w = u16(p + 4); h = u16(p + 6); tipo = p[8]; fmt = p[9];
    if (fmt > 2) return;                          /* formato sconosciuto: si salta */
    bpp = (UBYTE)(fmt == 0 ? 3 : fmt == 1 ? 2 : 1);
    dati = p + 12; n -= 12;
    crudi = (ULONG)w * h * bpp;
    if (!w || !h) return;
    if (tipo == 1 || tipo == 2) {
        if (!(pix = cresci(pix, &pix_cap, crudi))) return;
        if (de_lz4(dati, n, pix, crudi) != (LONG)crudi) { PutStr("rettangolo LZ4 rovinato, saltato\n"); return; }
        dati = pix;
    } else if (tipo != 0 || n < crudi) {
        return;                                   /* tipo sconosciuto o corto: si salta */
    }
    /* 0.11: 16 e 8 bit passano dalla copia nel loro formato, poi diventano RGB24 nella copia di sempre */
    if (fmt != 0) {
        ULONG r, k, rb = (ULONG)w * bpp;
        if (!img || (ULONG)x + w > img_w || (ULONG)y + h > img_h) return;
        if (fimg_bpp != bpp) {
            if (tipo == 2) return;                /* delta senza la copia giusta: il Mac rimanda tutto al prossimo SIZE */
            if (!(fimg = cresci(fimg, &fimg_cap, (ULONG)img_w * img_h * bpp))) { fimg_bpp = 0; return; }
            memset(fimg, 0, (ULONG)img_w * img_h * bpp);
            fimg_bpp = bpp;
        }
        for (r = 0; r < h; r++) {
            UBYTE *d = fimg + ((ULONG)(y + r) * img_w + x) * bpp;
            const UBYTE *s = dati + r * rb;
            if (tipo == 2) {
                for (k = 0; k + 4 <= rb; k += 4) *(ULONG *)(d + k) ^= *(const ULONG *)(s + k);
                for (; k < rb; k++) d[k] ^= s[k];
            }
            else memcpy(d, s, rb);
        }
        converti(x, y, w, h);
        if (qfin_visto) segna_sporco(x, y, w, h); else mostra_img(x, y, w, h);
        n_rect++; n_byte += n;
        return;
    }
    fimg_bpp = 0;                                 /* arrivano di nuovo 24 bit: la copia degli altri formati e' vecchia */
    /* 0.9: nella copia in memoria (XOR o sopra), poi a schermo subito o al QFIN */
    if (img && (ULONG)x + w <= img_w && (ULONG)y + h <= img_h) {
        ULONG r, k, rb = (ULONG)w * 3;
        for (r = 0; r < h; r++) {
            UBYTE *d = img + ((ULONG)(y + r) * img_w + x) * 3;
            const UBYTE *s = dati + r * rb;
            if (tipo == 2) {                      /* 0.10: XOR a 4 byte per volta (68020+: anche a indirizzi dispari) */
                for (k = 0; k + 4 <= rb; k += 4) *(ULONG *)(d + k) ^= *(const ULONG *)(s + k);
                for (; k < rb; k++) d[k] ^= s[k];
            }
            else memcpy(d, s, rb);
        }
        if (qfin_visto) segna_sporco(x, y, w, h); else mostra_img(x, y, w, h);
        n_rect++; n_byte += n;
        return;
    }
    if (tipo == 2) return;                        /* delta senza la copia: impossibile (il Mac rimanda tutto al prossimo SIZE) */
    dw = dentro_w() - x; dh = dentro_h() - y;     /* tagliare quello che esce dalla finestra */
    if (dw <= 0 || dh <= 0) return;
    if (dw > w) dw = w;
    if (dh > h) dh = h;
    __WritePixelArray(CyberGfxBase, (APTR)dati, 0, 0, (UWORD)(w * 3), win->RPort,
                      (UWORD)(win->BorderLeft + x), (UWORD)(win->BorderTop + y), (UWORD)dw, (UWORD)dh, RECTFMT_RGB);
    n_rect++; n_byte += n;
}

/* un messaggio completo: 0 = va bene, -1 = chiudere il collegamento */
static int esegui(void)
{
    if (!memcmp(hdr, "WIND", 4)) {
        ULONG lt;
        if (msg_len < 4) return 0;
        img_w = u16(msg); img_h = u16(msg + 2);
        lt = msg_len - 4; if (lt > sizeof(titolo) - 1) lt = sizeof(titolo) - 1;
        memcpy(titolo, msg + 4, lt); titolo[lt] = 0;
        if (!titolo[0]) strcpy(titolo, "Plugin");
        prepara_img();
        if (win) {
            adatta_finestra(img_w, img_h);
        } else {
            Printf("Finestra del plugin \"%s\": %ld x %ld\n", titolo, (LONG)img_w, (LONG)img_h);
            if (!apri_finestra(img_w, img_h)) return -1;
            /* WA_AutoAdjust puo' averla stretta: il Mac deve saperlo */
            if (dentro_w() < img_w || dentro_h() < img_h) manda_spazio(cs_glob, dentro_w(), dentro_h());
        }
    } else if (!memcmp(hdr, "RECT", 4)) {
        disegna(msg, msg_len);
    } else if (!memcmp(hdr, "PALE", 4)) {        /* 0.11: tavolozza degli indici a 8 bit */
        ULONG nc;
        if (msg_len >= 2) {
            nc = u16(msg);
            if (nc > 256) nc = 256;
            if (msg_len >= 2 + nc * 3) memcpy(pal, msg + 2, nc * 3);
        }
    } else if (!memcmp(hdr, "QFIN", 4)) {        /* 0.9: immagine finita: tutta a schermo insieme */
        qfin_visto = 1;
        disegna_sporchi();
    } else if (!memcmp(hdr, "FINE", 4)) {
        PutStr("Il Mac ha chiuso il plugin.\n");
        return -1;
    }
    return 0;                                     /* sconosciuto: saltato */
}

/* legge quello che c'e' sul socket (non bloccante). 0 = va bene, -1 = collegamento finito */
static int ricevi(LONG cs)
{
    LONG letti = 0, n;
    while (letti < PER_GIRO) {
        if (!in_corpo) {
            n = recv(cs, hdr + hdr_n, 8 - hdr_n, 0);
            if (n == 0) return -1;
            if (n < 0) return Errno() == EWOULDBLOCK ? 0 : -1;
            hdr_n += n; letti += n;
            if (hdr_n < 8) continue;
            msg_len = ((ULONG)hdr[4] << 24) | ((ULONG)hdr[5] << 16) | ((ULONG)hdr[6] << 8) | hdr[7];
            if (msg_len > MSG_MAX) { PutStr("messaggio troppo grande: collegamento rovinato\n"); return -1; }
            if (!(msg = cresci(msg, &msg_cap, msg_len))) { PutStr("memoria insufficiente\n"); return -1; }
            msg_n = 0; in_corpo = 1;
        }
        if (msg_n < msg_len) {
            n = recv(cs, msg + msg_n, msg_len - msg_n, 0);
            if (n == 0) return -1;
            if (n < 0) return Errno() == EWOULDBLOCK ? 0 : -1;
            msg_n += n; letti += n;
            if (msg_n < msg_len) continue;
        }
        in_corpo = 0; hdr_n = 0;
        if (esegui() < 0) return -1;
    }
    return 0;
}

/* ---------- verso il Mac ---------- */
static void manda(LONG cs, const char *tag, const UBYTE *d, ULONG n)
{
    UBYTE b[24];
    if (cs < 0 || n > 16) return;
    memcpy(b, tag, 4);
    b[4] = 0; b[5] = 0; b[6] = 0; b[7] = (UBYTE)n;
    if (n) memcpy(b + 8, d, n);
    send(cs, b, 8 + n, 0);                        /* 16 byte: se il buffer e' pieno si perde un movimento, pazienza */
}

static void manda_mouse_rot(LONG cs, UBYTE tipo, UWORD qual, int x, int y, int rot);
static void manda_mouse(LONG cs, UBYTE tipo, UWORD qual, int x, int y) { manda_mouse_rot(cs, tipo, qual, x, y, 0); }

/* 0.8: rot = rotellina, 120 per scatto (come Windows/JUCE), + su, - giu' */
static void manda_mouse_rot(LONG cs, UBYTE tipo, UWORD qual, int x, int y, int rot)
{
    UBYTE d[8];
    UBYTE tasti = 0;
    if (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) tasti |= 1;
    if (qual & IEQUALIFIER_CONTROL) tasti |= 2;
    if (qual & (IEQUALIFIER_LALT | IEQUALIFIER_RALT)) tasti |= 4;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= img_w) x = img_w - 1;
    if (y >= img_h) y = img_h - 1;
    d[0] = tipo; d[1] = tasti;
    d[2] = (UBYTE)(x >> 8); d[3] = (UBYTE)x; d[4] = (UBYTE)(y >> 8); d[5] = (UBYTE)y;
    d[6] = (UBYTE)((UWORD)rot >> 8); d[7] = (UBYTE)rot;
    manda(cs, "MOUS", d, 8);
}

/* tasto premuto (0.6): "TAST" u8 tipo (0 carattere ISO-8859-1, 1 speciale), u8 valore, u8 mod (1 Shift, 2 Ctrl,
 * 4 Alt, 8 Amiga). Speciali: 1 Return, 2 Enter, 3 Backspace, 4 Del, 5 Tab, 6 Esc, 7 su, 8 giu', 9 destra, 10 sinistra */
static void manda_tasto(LONG cs, UWORD code, UWORD qual, APTR prima)
{
    static const UBYTE spec_raw[] = {0x44, 0x43, 0x41, 0x46, 0x42, 0x45, 0x4C, 0x4D, 0x4E, 0x4F};
    struct InputEvent ie;
    UBYTE d[3], buf[8];
    LONG n, i;
    if (code & IECODE_UP_PREFIX) return;                   /* solo la pressione (la ripetizione si', per Backspace) */
    d[2] = 0;
    if (qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) d[2] |= 1;
    if (qual & IEQUALIFIER_CONTROL) d[2] |= 2;
    if (qual & (IEQUALIFIER_LALT | IEQUALIFIER_RALT)) d[2] |= 4;
    if (qual & (IEQUALIFIER_LCOMMAND | IEQUALIFIER_RCOMMAND)) d[2] |= 8;
    for (i = 0; i < (LONG)sizeof(spec_raw); i++)
        if (code == spec_raw[i]) { d[0] = 1; d[1] = (UBYTE)(i + 1); manda(cs, "TAST", d, 3); return; }
    if (!KeymapBase) return;
    /* il carattere come lo scrive la keymap dell'Amiga: con Shift/Alt/CapsLock, SENZA Ctrl e Amiga
     * (quelli viaggiano a parte: Amiga+C deve dire "C", non un codice di controllo) */
    memset(&ie, 0, sizeof(ie));
    ie.ie_Class = IECLASS_RAWKEY;
    ie.ie_Code = code;
    ie.ie_Qualifier = qual & (d[2] & (2 | 8) ? 0 : (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT | IEQUALIFIER_CAPSLOCK |
                                                    IEQUALIFIER_LALT | IEQUALIFIER_RALT));
    ie.ie_EventAddress = prima ? *(APTR *)prima : NULL;     /* tasti morti (accenti): i tasti precedenti */
    n = MapRawKey(&ie, (STRPTR)buf, sizeof(buf), NULL);
    if (n != 1 || buf[0] < 32 || buf[0] == 127) return;   /* tasto morto, funzione, o niente */
    d[0] = 0; d[1] = buf[0];
    if (!(d[2] & (2 | 8))) d[2] = 0;                       /* Shift e Alt sono gia' dentro il carattere */
    manda(cs, "TAST", d, 3);
}

/* messaggi della finestra. 1 = l'utente l'ha chiusa */
static int finestra_eventi(LONG cs)
{
    struct IntuiMessage *im;
    int mosso = 0, mx = 0, my = 0, chiusa = 0;
    UWORD mq = 0;
    if (!win) return 0;
    while ((im = (struct IntuiMessage *)GetMsg(win->UserPort))) {
        ULONG cl = im->Class, sec = im->Seconds, mic = im->Micros;
        UWORD code = im->Code, qual = im->Qualifier;
        APTR prima = im->IAddress;                         /* RAWKEY: puntatore ai tasti precedenti (tasti morti) */
        int x = im->MouseX - win->BorderLeft, y = im->MouseY - win->BorderTop;
        if (cl == IDCMP_RAWKEY) {                          /* prima del ReplyMsg: IAddress vale solo finche' il messaggio e' nostro */
            if (mosso) { manda_mouse(cs, sinistro ? 3 : destro ? 6 : 0, mq, mx, my); mosso = 0; }
            /* 0.8 ROTELLINA (utente 08/12/2026: "nei VST non e' attivata"): mouse USB della V4 e NewMouse la mandano
             * come tasti 0x7A (su) e 0x7B (giu'); solo sopra l'immagine. Il Mac la gira al plugin (tipo 10). */
            if (code == 0x7A || code == 0x7B) {
                if (x >= 0 && y >= 0 && x < dentro_w() && y < dentro_h()) manda_mouse_rot(cs, 10, qual, x, y, code == 0x7A ? 120 : -120);
            }
            else if (!(code >= 0xFA && code <= 0xFB)) manda_tasto(cs, code, qual, prima);
        }
        ReplyMsg((struct Message *)im);
        if (cl == IDCMP_CLOSEWINDOW) {
            chiusa = 1;
        } else if (cl == IDCMP_NEWSIZE) {
            if (img) mostra_img(0, 0, img_w, img_h);       /* 0.9: subito dalla copia, senza aspettare il Mac */
            manda_spazio(cs, dentro_w(), dentro_h());       /* il Mac rifa' l'immagine per questa misura */
        } else if (cl == IDCMP_MOUSEBUTTONS) {
            int fuori = x < 0 || y < 0 || x >= dentro_w() || y >= dentro_h();
            UBYTE tipo = 255;
            if (mosso) { manda_mouse(cs, sinistro ? 3 : destro ? 6 : 0, mq, mx, my); mosso = 0; }
            if (code == SELECTDOWN && !fuori) {
                sinistro = 1; tipo = 1;
                /* doppio clic: tempo delle Preferenze di Input. Come il plugin di AudioGridder: i due clic normali
                 * e poi, al rilascio del secondo, il messaggio "doppio clic" (11) che sul Mac diventa clickState 2 */
                doppio = (clic_s || clic_m) && DoubleClick(clic_s, clic_m, sec, mic);
                if (doppio) { clic_s = clic_m = 0; } else { clic_s = sec; clic_m = mic; }
            }
            else if (code == SELECTUP && sinistro) { sinistro = 0; tipo = 2; }
            else if (code == MENUDOWN && !fuori) { destro = 1; tipo = 4; }
            else if (code == MENUUP && destro) { destro = 0; tipo = 5; }
            if (tipo != 255) manda_mouse(cs, tipo, qual, x, y);
            if (tipo == 2 && doppio) { doppio = 0; manda_mouse(cs, 11, qual, x, y); }
        } else if (cl == IDCMP_MOUSEMOVE) {
            if (sinistro || destro || (x >= 0 && y >= 0 && x < dentro_w() && y < dentro_h())) {
                mosso = 1; mx = x; my = y; mq = qual;      /* si manda solo l'ultimo movimento del giro */
            }
        }
    }
    if (mosso) manda_mouse(cs, sinistro ? 3 : destro ? 6 : 0, mq, mx, my);
    if (chiusa) { sinistro = destro = 0; manda(cs, "CHIU", NULL, 0); }
    return chiusa;
}

int main(void)
{
    LONG arg[3] = {0, 0, 0};
    struct RDArgs *rd;
    ULONG porta = 9002;
    LONG pri = 0, pri_vecchia;
    LONG ls = -1, cs = -1;
    int rc = 20, uscita = 0;
    struct sockaddr_in me, da;
    struct Task *io = FindTask(NULL);
    char *nome_vecchio = io->tc_Node.ln_Name;

    rd = ReadArgs("PORTA/N,PRI/N,COLORI/N", arg, NULL);
    if (!rd) { PrintFault(IoErr(), "RackFinestra"); return 10; }
    if (arg[0]) porta = *(LONG *)arg[0];
    if (arg[1]) pri = *(LONG *)arg[1];
    if (arg[2]) { LONG c = *(LONG *)arg[2]; colori_voluti = (UBYTE)(c == 24 ? 1 : c == 16 ? 2 : c == 8 ? 3 : 0); }
    FreeArgs(rd);
    if (pri < -5) pri = -5;
    if (pri > 5) pri = 5;
    pri_vecchia = SetTaskPri(io, pri);
    io->tc_Node.ln_Name = "RackFinestra";          /* 0.4: VSTRack lo trova con FindTask("RackFinestra") */

    if (!(CyberGfxBase = OpenLibrary("cybergraphics.library", 40))) { PutStr("cybergraphics.library non c'e'\n"); goto fine; }
    KeymapBase = OpenLibrary("keymap.library", 37);   /* senza: solo i tasti speciali (Return, frecce...) */
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 3))) { PutStr("bsdsocket.library non c'e': rete spenta?\n"); goto fine; }
    ls = socket(AF_INET, SOCK_STREAM, 0);
    if (ls < 0) { PutStr("socket() fallito\n"); goto fine; }
    { LONG uno = 1; setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof(uno)); }
    memset(&me, 0, sizeof(me));
    me.sin_len = sizeof(me); me.sin_family = AF_INET; me.sin_port = (UWORD)porta; me.sin_addr.s_addr = INADDR_ANY;
    if (bind(ls, (struct sockaddr *)&me, sizeof(me)) < 0) { Printf("bind sulla porta %ld fallito\n", (LONG)porta); goto fine; }
    if (listen(ls, 1) < 0) { PutStr("listen() fallito\n"); goto fine; }
    Printf("RackFinestra: aspetto il Mac sulla porta TCP %ld (Ctrl+C per uscire)\n", (LONG)porta);
    rc = 0;

    while (!uscita) {
        fd_set rf;
        struct timeval tv;
        ULONG sigs = SIGBREAKF_CTRL_C | (win ? (1UL << win->UserPort->mp_SigBit) : 0);
        LONG s = cs >= 0 ? cs : ls, n;
        FD_ZERO(&rf); FD_SET(s, &rf);
        tv.tv_sec = 1; tv.tv_usec = 0;
        n = WaitSelect(s + 1, &rf, NULL, NULL, (void *)&tv, &sigs);
        if (sigs & SIGBREAKF_CTRL_C) break;
        if (n < 0) { PutStr("WaitSelect: errore\n"); rc = 10; break; }
        if (finestra_eventi(cs)) {
            /* 0.4: il programma resta acceso per il prossimo plugin del rack */
            PutStr("Finestra chiusa: aspetto il prossimo plugin.\n");
            if (cs >= 0) { CloseSocket(cs); cs = -1; cs_glob = -1; }
            chiudi_finestra();
            continue;
        }
        if (n > 0 && FD_ISSET(s, &rf)) {
            if (cs < 0) {
                LONG dl = sizeof(da);
                cs = accept(ls, (struct sockaddr *)&da, &dl);
                if (cs >= 0) {
                    LONG uno = 1;
                    IoctlSocket(cs, FIONBIO, (char *)&uno);
                    setsockopt(cs, IPPROTO_TCP, 1 /* TCP_NODELAY */, &uno, sizeof(uno));
                    hdr_n = 0; in_corpo = 0; n_rect = n_byte = 0;
                    cs_glob = cs;
                    spazio_schermo(cs);                  /* plugin piu' grandi dello schermo: il Mac li riduce subito */
                    qfin_visto = 0; n_sporchi = 0;
                    { UBYTE c[2]; c[0] = 1 | 2 | 4; c[1] = colori_voluti; manda(cs, "CAPA", c, 2); }   /* 0.9: XOR e QFIN; 0.11: 16 e 8 bit */
                    Printf("Mac collegato: %ld.%ld.%ld.%ld\n",
                           (LONG)((da.sin_addr.s_addr >> 24) & 255), (LONG)((da.sin_addr.s_addr >> 16) & 255),
                           (LONG)((da.sin_addr.s_addr >> 8) & 255), (LONG)(da.sin_addr.s_addr & 255));
                }
            } else if (ricevi(cs) < 0) {
                Printf("Collegamento finito: %ld rettangoli, %ld KB\n", (LONG)n_rect, (LONG)(n_byte / 1024));
                CloseSocket(cs); cs = -1; cs_glob = -1;
                chiudi_finestra();                /* si torna ad aspettare un altro plugin */
            }
        }
    }

fine:
    chiudi_finestra();
    if (cs >= 0) CloseSocket(cs);
    if (ls >= 0) CloseSocket(ls);
    if (SocketBase) CloseLibrary(SocketBase);
    if (KeymapBase) CloseLibrary(KeymapBase);
    if (CyberGfxBase) CloseLibrary(CyberGfxBase);
    if (msg) FreeMem(msg, msg_cap);
    if (pix) FreeMem(pix, pix_cap);
    if (img) FreeMem(img, img_cap);
    SetTaskPri(io, pri_vecchia);
    io->tc_Node.ln_Name = nome_vecchio;
    if (versione[0] == 0) PutStr(versione);
    return rc;
}
