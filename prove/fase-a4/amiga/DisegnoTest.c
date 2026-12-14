/* DisegnoTest - AmigaVSTRack Fase A4, prova 2 (06/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Misura quanto costa disegnare rettangoli di pixel in una finestra del Workbench RTG (SAGA),
 * cioe' quello che fara' il Rack quando arrivano dal Mac i pezzi dell'editor di un plugin.
 *   1) WritePixelArray di cybergraphics con dati RGB (3 byte) e ARGB (4 byte)
 *   2) copia diretta nella memoria dello schermo (LockBitMapTagList), solo se il formato e' RGB24
 * Tempi con l'E-clock. Ogni prova dura ~0,5 s.
 *
 * Uso: DisegnoTest [PRI=n] [NODIRETTO/S]
 */
/* l'NDK 3.2 usa queste macro senza definirle per vbcc: versioni semplici (solo dichiarazioni di strutture) */
#define __ASM__
#define __REG__(r, t) t
#define __CLIB_PROTOTYPE(x) x
#define __STDARGS__
#include <exec/types.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <graphics/gfx.h>
#include <utility/tagitem.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <string.h>
#include "tempo.h"

static const char versione[] = "$VER: DisegnoTest 0.1 (06.12.2026) AmigaVSTRack - SkIzZoLFs / LfsCrew";

/* cybergraphics.library: solo quello che serve (offset dall'SDK di cybergraphics) */
struct Library *CyberGfxBase = NULL;
ULONG __WritePixelArray(__reg("a6") struct Library *b, __reg("a0") APTR src, __reg("d0") UWORD sx, __reg("d1") UWORD sy,
                        __reg("d2") UWORD mod, __reg("a1") struct RastPort *rp, __reg("d3") UWORD dx, __reg("d4") UWORD dy,
                        __reg("d5") UWORD w, __reg("d6") UWORD h, __reg("d7") UBYTE fmt) = "\tjsr\t-126(a6)";
ULONG __GetCyberMapAttr(__reg("a6") struct Library *b, __reg("a0") struct BitMap *bm, __reg("d0") ULONG a) = "\tjsr\t-96(a6)";
APTR  __LockBitMapTagList(__reg("a6") struct Library *b, __reg("a0") APTR bm, __reg("a1") struct TagItem *t) = "\tjsr\t-168(a6)";
void  __UnLockBitMap(__reg("a6") struct Library *b, __reg("a0") APTR h) = "\tjsr\t-174(a6)";
#define RECTFMT_RGB           0
#define RECTFMT_ARGB          2
#define CYBRMATTR_BPPIX       0x80000002UL
#define CYBRMATTR_PIXFMT      0x80000004UL
#define CYBRMATTR_ISCYBERGFX  0x80000008UL
#define PIXFMT_RGB24          9
#define LBMI_PIXFMT           0x84001004UL
#define LBMI_BYTESPERROW      0x84001006UL
#define LBMI_BASEADDRESS      0x84001007UL

#define LARGH 800
#define ALT   600

static UBYTE *rgb = NULL, *argb = NULL;
static struct Window *win = NULL;

/* tempo in microsecondi di una chiamata: ripete finche' passano ~0,5 s */
typedef void (*disegna_f)(int x, int y, int w, int h, int i);

/* spostamento nell'immagine sorgente (cambia a ogni giro), senza mai uscire dalla riga */
static int sposta(int w, int i) { int m = LARGH - w; return m > 0 ? (i & 63) % (m + 1) : 0; }

static void wpa_rgb(int x, int y, int w, int h, int i)
{
    __WritePixelArray(CyberGfxBase, rgb, (UWORD)sposta(w, i), 0, LARGH * 3, win->RPort,
                      (UWORD)(win->BorderLeft + x), (UWORD)(win->BorderTop + y), (UWORD)w, (UWORD)h, RECTFMT_RGB);
}
static void wpa_argb(int x, int y, int w, int h, int i)
{
    __WritePixelArray(CyberGfxBase, argb, (UWORD)sposta(w, i), 0, LARGH * 4, win->RPort,
                      (UWORD)(win->BorderLeft + x), (UWORD)(win->BorderTop + y), (UWORD)w, (UWORD)h, RECTFMT_ARGB);
}
/* copia diretta: la finestra deve essere davanti e non coperta (prova, non per il programma vero) */
static void diretta(int x, int y, int w, int h, int i)
{
    ULONG base = 0, bpr = 0, pf = 0;
    struct TagItem t[] = { {LBMI_BASEADDRESS, (ULONG)&base}, {LBMI_BYTESPERROW, (ULONG)&bpr},
                           {LBMI_PIXFMT, (ULONG)&pf}, {TAG_DONE, 0} };
    APTR h_lock = __LockBitMapTagList(CyberGfxBase, win->RPort->BitMap, t);
    if (!h_lock) return;
    if (pf == PIXFMT_RGB24) {
        UBYTE *dst = (UBYTE *)base + (ULONG)(win->TopEdge + win->BorderTop + y) * bpr
                     + (ULONG)(win->LeftEdge + win->BorderLeft + x) * 3;
        UBYTE *src = rgb + sposta(w, i) * 3;
        int r;
        for (r = 0; r < h; r++) { CopyMem(src, dst, (ULONG)w * 3); src += LARGH * 3; dst += bpr; }
    }
    __UnLockBitMap(CyberGfxBase, h_lock);
}

static void misura(const char *nome, disegna_f f, int w, int h, int byte_pixel)
{
    unsigned long long hz = tempo_hz(), t0, t1;
    ULONG n = 0, us, kbs;
    t0 = tempo_ora();
    do {
        f((int)((n * 37) % (ULONG)(LARGH - w + 1)), (int)((n * 23) % (ULONG)(ALT - h + 1)), w, h, (int)n);
        n++;
        t1 = tempo_ora();
    } while (t1 - t0 < hz / 2 || n < 3);
    us  = (ULONG)((t1 - t0) * 1000000ULL / hz / n);
    kbs = (ULONG)((unsigned long long)w * h * byte_pixel * n * hz / 1024ULL / (t1 - t0));
    Printf("  %-14s %3ldx%-3ld  %7ld us   %5ld al secondo   %6ld KB/s di pixel\n",
           nome, (LONG)w, (LONG)h, (LONG)us, (LONG)(us ? 1000000UL / us : 0), (LONG)kbs);
}

int main(void)
{
    LONG arg[2] = {0, 0};
    struct RDArgs *rd;
    LONG pri = 5, pri_vecchia;
    int nodiretto, i, x, y, rc = 20;
    ULONG pf = 0, bpp = 0;
    struct Task *io = FindTask(NULL);
    static const int dim[][2] = { {100, 100}, {200, 200}, {400, 300}, {800, 600} };

    rd = ReadArgs("PRI/N,NODIRETTO/S", arg, NULL);
    if (!rd) { PrintFault(IoErr(), "DisegnoTest"); return 10; }
    if (arg[0]) pri = *(LONG *)arg[0];
    nodiretto = arg[1] != 0;
    FreeArgs(rd);
    if (pri < -5) pri = -5;
    if (pri > 20) pri = 20;
    pri_vecchia = SetTaskPri(io, pri);

    if (!tempo_apri()) { PutStr("timer.device non si apre\n"); goto fine; }
    if (!(CyberGfxBase = OpenLibrary("cybergraphics.library", 40))) { PutStr("cybergraphics.library non c'e'\n"); goto fine; }
    rgb  = AllocMem(LARGH * ALT * 3, MEMF_PUBLIC);
    argb = AllocMem(LARGH * ALT * 4, MEMF_PUBLIC);
    if (!rgb || !argb) { PutStr("memoria insufficiente (servono ~3,4 MB)\n"); goto fine; }
    /* sfumatura colorata: come un'immagine vera, non un colore pieno */
    for (y = 0; y < ALT; y++)
        for (x = 0; x < LARGH; x++) {
            UBYTE r = (UBYTE)(x * 255 / LARGH), g = (UBYTE)(y * 255 / ALT), b = (UBYTE)((x + y) & 255);
            UBYTE *p = rgb + (y * LARGH + x) * 3, *q = argb + (y * LARGH + x) * 4;
            p[0] = r; p[1] = g; p[2] = b;
            q[0] = 255; q[1] = r; q[2] = g; q[3] = b;
        }

    win = OpenWindowTags(NULL, WA_Title, (ULONG)"DisegnoTest - AmigaVSTRack", WA_InnerWidth, LARGH, WA_InnerHeight, ALT,
                         WA_Left, 20, WA_Top, 20, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_Activate, TRUE,
                         WA_RMBTrap, TRUE, TAG_DONE);
    if (!win) { PutStr("la finestra non si apre\n"); goto fine; }
    if (!__GetCyberMapAttr(CyberGfxBase, win->RPort->BitMap, CYBRMATTR_ISCYBERGFX)) { PutStr("lo schermo non e' RTG\n"); goto fine; }
    pf  = __GetCyberMapAttr(CyberGfxBase, win->RPort->BitMap, CYBRMATTR_PIXFMT);
    bpp = __GetCyberMapAttr(CyberGfxBase, win->RPort->BitMap, CYBRMATTR_BPPIX);
    Printf("Schermo: formato pixel %ld (9 = RGB24), %ld byte per pixel. Priorita' %ld.\n", (LONG)pf, (LONG)bpp, pri);
    rc = 0;

    PutStr("WritePixelArray, dati RGB (3 byte):\n");
    for (i = 0; i < 4; i++) misura("WPA RGB", wpa_rgb, dim[i][0], dim[i][1], 3);
    PutStr("WritePixelArray, dati ARGB (4 byte):\n");
    for (i = 0; i < 4; i++) misura("WPA ARGB", wpa_argb, dim[i][0], dim[i][1], 4);
    if (!nodiretto && pf == PIXFMT_RGB24) {
        WindowToFront(win);
        Delay(10);
        PutStr("Copia diretta nella memoria dello schermo (RGB24):\n");
        for (i = 0; i < 4; i++) misura("diretta", diretta, dim[i][0], dim[i][1], 3);
    } else if (!nodiretto) PutStr("Copia diretta saltata: lo schermo non e' RGB24.\n");
    Delay(50);

fine:
    if (win) CloseWindow(win);
    if (rgb) FreeMem(rgb, LARGH * ALT * 3);
    if (argb) FreeMem(argb, LARGH * ALT * 4);
    if (CyberGfxBase) CloseLibrary(CyberGfxBase);
    tempo_chiudi();
    SetTaskPri(io, pri_vecchia);
    if (versione[0] == 0) PutStr(versione);
    return rc;
}
