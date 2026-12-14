/* DecompTest - AmigaVSTRack Fase A4, prova 3 (06/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Misura quanto ci mette la Vampire a decomprimere immagini vere di plugin (RGB24, come lo schermo SAGA):
 *   RLE nostro a pixel e LZ4 (formato "LZ4 block", decodificatore scritto da noi dalla descrizione pubblica del formato).
 * I file li prepara il Mac (Fase_A4/Mac/crea_dati_decomp.py): "DCMP" | tipo | byte originali | byte compressi | dati.
 * Ogni risultato viene confrontato con il file .raw: se non e' identico lo dice.
 *
 * Uso: DecompTest DIR/A [PRI=n]
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>
#include "tempo.h"

static const char versione[] = "$VER: DecompTest 0.1 (06.12.2026) AmigaVSTRack - SkIzZoLFs / LfsCrew";

#define SCORTA 16   /* byte in piu' in fondo ai buffer: il decodificatore copia a gruppi di 4 */

/* ---------- RLE nostro: c&0x80 -> (c&0x7F)+1 copie del pixel che segue, altrimenti c+1 pixel ---------- */
static LONG de_rle(const UBYTE *s, ULONG ns, UBYTE *d, ULONG nd)
{
    const UBYTE *fs = s + ns;
    UBYTE *d0 = d, *fd = d + nd;
    while (s < fs) {
        UBYTE c = *s++;
        ULONG n = (ULONG)(c & 0x7F) + 1;
        if ((ULONG)(fd - d) < n * 3) return -1;
        if (c & 0x80) {
            UBYTE r = s[0], g = s[1], b = s[2];
            s += 3;
            while (n--) { d[0] = r; d[1] = g; d[2] = b; d += 3; }
        } else {
            n *= 3;
            if ((ULONG)(fs - s) < n) return -1;
            while (n--) *d++ = *s++;
        }
    }
    return (LONG)(d - d0);
}

/* ---------- LZ4 block ----------
 * sequenza: token (4 bit letterali | 4 bit match), [altri byte di lunghezza se 15], letterali,
 * offset 2 byte little endian, [altri byte di lunghezza del match se 15]; match lungo almeno 4.
 * L'ultima sequenza ha solo letterali. La copia va a gruppi di 4 byte (il 68020+ legge anche non allineato). */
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
        {   /* letterali: a gruppi di 4 (sfora di massimo 3 byte, c'e' la SCORTA) */
            UBYTE *e = d + lit;
            while (d < e) { *(ULONG *)d = *(const ULONG *)s; d += 4; s += 4; }
            s -= (d - e); d = e;
        }
        if (s >= fs) break;                          /* fine: l'ultima sequenza ha solo letterali */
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
            while (mat--) *d++ = *m++;               /* sovrapposto (pochi byte ripetuti): byte per byte */
        }
    }
    return (LONG)(d - d0);
}

/* ---------- file ---------- */
static UBYTE *carica(const char *dir, const char *nome, ULONG *tipo, ULONG *orig, ULONG *comp)
{
    char path[256];
    BPTR fh;
    ULONG h[4];
    UBYTE *buf = NULL;
    strcpy(path, dir);
    if (!AddPart((STRPTR)path, (STRPTR)nome, sizeof(path))) return NULL;
    if (!(fh = Open((STRPTR)path, MODE_OLDFILE))) { Printf("non trovo %s\n", path); return NULL; }
    if (Read(fh, h, 16) == 16 && h[0] == 0x44434D50UL) {            /* "DCMP" */
        *tipo = h[1]; *orig = h[2]; *comp = h[3];
        if ((buf = AllocMem(h[3] + SCORTA, MEMF_PUBLIC | MEMF_CLEAR)))
            if (Read(fh, buf, h[3]) != (LONG)h[3]) { FreeMem(buf, h[3] + SCORTA); buf = NULL; }
    }
    Close(fh);
    if (!buf) Printf("file %s rovinato o memoria insufficiente\n", path);
    return buf;
}

typedef LONG (*decomp_f)(const UBYTE *, ULONG, UBYTE *, ULONG);

static void prova(const char *dir, const char *base)
{
    static const char *est[] = { ".rle", ".lz4" };
    static const decomp_f fn[] = { de_rle, de_lz4 };
    char nome[64];
    ULONG t, o, c, to, oo, co;
    UBYTE *raw, *dst;
    int k;
    strcpy(nome, base); strcat(nome, ".raw");
    if (!(raw = carica(dir, nome, &to, &oo, &co))) return;
    if (!(dst = AllocMem(oo + SCORTA, MEMF_PUBLIC))) { FreeMem(raw, co + SCORTA); return; }
    for (k = 0; k < 2; k++) {
        UBYTE *cmp;
        LONG n;
        ULONG giri = 0, us, mbs10;
        unsigned long long t0, t1, hz = tempo_hz();
        strcpy(nome, base); strcat(nome, est[k]);
        if (!(cmp = carica(dir, nome, &t, &o, &c))) continue;
        memset(dst, 0, oo);
        n = fn[k](cmp, c, dst, o);
        if (n != (LONG)oo || memcmp(dst, raw, oo) != 0) {
            Printf("  %-14s SBAGLIATO (risultato %ld byte invece di %ld)\n", nome, n, (LONG)oo);
        } else {
            t0 = tempo_ora();
            do { fn[k](cmp, c, dst, o); giri++; t1 = tempo_ora(); } while (t1 - t0 < hz / 2 || giri < 3);
            us = (ULONG)((t1 - t0) * 1000000ULL / hz / giri);
            mbs10 = (ULONG)((unsigned long long)oo * giri * hz * 10ULL / (1024ULL * 1024ULL) / (t1 - t0));
            Printf("  %-14s %5ld KB -> %5ld KB  %7ld us   %4ld.%ld MB/s in uscita\n",
                   nome, (LONG)(c / 1024), (LONG)(oo / 1024), (LONG)us, (LONG)(mbs10 / 10), (LONG)(mbs10 % 10));
        }
        FreeMem(cmp, c + SCORTA);
    }
    FreeMem(dst, oo + SCORTA);
    FreeMem(raw, co + SCORTA);
}

int main(void)
{
    LONG arg[2] = {0, 0};
    struct RDArgs *rd;
    char dir[200];
    LONG pri = 5, pri_vecchia;
    struct Task *io = FindTask(NULL);
    static const char *imm[] = { "octo_100", "ax73_100", "multi_100", "octo_800", "ax73_800", "multi_800" };
    int i;

    rd = ReadArgs("DIR/A,PRI/N", arg, NULL);
    if (!rd) { PrintFault(IoErr(), "DecompTest"); return 10; }
    strncpy(dir, (char *)arg[0], sizeof(dir) - 1); dir[sizeof(dir) - 1] = 0;
    if (arg[1]) pri = *(LONG *)arg[1];
    FreeArgs(rd);
    if (pri < -5) pri = -5;
    if (pri > 20) pri = 20;
    pri_vecchia = SetTaskPri(io, pri);
    if (!tempo_apri()) { PutStr("timer.device non si apre\n"); SetTaskPri(io, pri_vecchia); return 20; }
    Printf("DecompTest: cartella %s, priorita' %ld\n", dir, pri);
    for (i = 0; i < 6; i++) {
        if (SetSignal(0, 0) & SIGBREAKF_CTRL_C) break;
        Printf("%s:\n", imm[i]);
        prova(dir, imm[i]);
    }
    tempo_chiudi();
    SetTaskPri(io, pri_vecchia);
    if (versione[0] == 0) PutStr(versione);
    return 0;
}
