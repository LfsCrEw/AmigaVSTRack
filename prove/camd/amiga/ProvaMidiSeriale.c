/* ProvaMidiSeriale - AmigaVSTRack, 05/12/2026
 * Scrive note MIDI direttamente nella seriale (SERDAT) a ~31250 baud, come fa OctaMED,
 * per provare il percorso seriale -> cavo FTDI -> Mac. Alla fine rimette SERPER per SashimiV (115200).
 * Uso: ProvaMidiSeriale [SERPER=n] [NOTE=n]
 * V4: baud = 3546895 / SERPER (non /(SERPER+1) come Paula).
 */
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <resources/misc.h>
#include <proto/misc.h>

#define SERDATR (*(volatile UWORD *)0xDFF018)
#define SERDAT  (*(volatile UWORD *)0xDFF030)
#define SERPER  (*(volatile UWORD *)0xDFF032)

struct Library *MiscBase;

static void manda(UBYTE b)
{
    ULONG giri = 0;
    while (!(SERDATR & (1 << 13)) && ++giri < 2000000) ;   /* aspetta TBE */
    SERDAT = 0x100 | b;                                     /* 8 bit + 1 stop */
}

int main(void)
{
    LONG arg[2] = {0, 0};
    struct RDArgs *rd = ReadArgs("SERPER/N,NOTE/N", arg, NULL);
    ULONG serper = (rd && arg[0]) ? *(LONG *)arg[0] : 113;
    ULONG note = (rd && arg[1]) ? *(LONG *)arg[1] : 8;
    char *chi;
    ULONG i;

    if (rd) FreeArgs(rd);
    MiscBase = (struct Library *)OpenResource(MISCNAME);
    if (!MiscBase) { PutStr("misc.resource non c'e'\n"); return 20; }
    chi = AllocMiscResource(MR_SERIALPORT, "ProvaMidiSeriale");
    if (chi) { Printf("La porta seriale e' di \"%s\": chiudilo prima.\n", (LONG)chi); return 10; }

    SERPER = (UWORD)serper;
    Printf("SERPER %ld = circa %ld baud, %ld note sul canale 1\n", (LONG)serper, (LONG)(3546895 / serper), (LONG)note);
    for (i = 0; i < note; i++) {
        manda(0x90); manda((UBYTE)(60 + i)); manda(100);   /* note on  */
        Delay(10);
        manda(0x80); manda((UBYTE)(60 + i)); manda(0);     /* note off */
        Delay(5);
    }
    manda(0xB0); manda(7); manda(90);                       /* CC 7 = 90 */
    Delay(5);
    SERPER = 31;                                            /* ~114415 baud, come SashimiV */
    FreeMiscResource(MR_SERIALPORT);
    PutStr("Fatto. SERPER rimesso a 31 (115200 per SashimiV).\n");
    return 0;
}
