/* ProvaDueStrade - AmigaVSTRack, 06/12/2026
 * Prova se il MIDI esce dalla seriale della V4 in due modi diversi:
 *   A) scrittura diretta in SERDAT aspettando il bit TBE (come il $FE di OctaMED)   -> note 60..63
 *   B) serial.device, che usa l'interrupt TBE (come la "raffica" di note di OctaMED) -> note 72..75
 * Sul Mac il Bridge (Attiva MED) le riceve dal cavo FTDI a 31250: dal numero della nota si capisce la strada.
 * OctaMED deve essere chiuso (occupa la porta). Alla fine SERPER torna a 31 (115200, per SashimiV/debug).
 */
#include <exec/types.h>
#include <exec/io.h>
#include <exec/execbase.h>
#include <devices/serial.h>
#include <resources/misc.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/misc.h>

#define SERDATR (*(volatile UWORD *)0xDFF018)
#define INTENAR (*(volatile UWORD *)0xDFF01C)
#define SERDAT  (*(volatile UWORD *)0xDFF030)
#define SERPER  (*(volatile UWORD *)0xDFF032)

struct Library *MiscBase;

static void manda(UBYTE b)
{
    ULONG giri = 0;
    while (!(SERDATR & (1 << 13)) && ++giri < 2000000) ;   /* aspetta TBE */
    SERDAT = 0x100 | b;                                     /* 8 bit + 1 stop */
}

static int strada_a(void)
{
    char *chi;
    ULONG i;
    MiscBase = (struct Library *)OpenResource(MISCNAME);
    if (!MiscBase) { PutStr("A: misc.resource non c'e'\n"); return 0; }
    chi = AllocMiscResource(MR_SERIALPORT, "ProvaDueStrade");
    if (chi) { Printf("A: la porta seriale e' di \"%s\": chiudilo prima.\n", (LONG)chi); return 0; }
    SERPER = 113;                                           /* V4: 3546895/113 = 31388 baud */
    for (i = 0; i < 4; i++) {
        manda(0x90); manda((UBYTE)(60 + i)); manda(100);
        Delay(15);
        manda(0x80); manda((UBYTE)(60 + i)); manda(0);
        Delay(5);
    }
    Delay(10);
    FreeMiscResource(MR_SERIALPORT);
    PutStr("A: mandate le note 60-63 scrivendo direttamente nel chip.\n");
    return 1;
}

static void strada_b(void)
{
    struct MsgPort *mp = CreateMsgPort();
    struct IOExtSer *io = NULL;
    static UBYTE nota[3];
    ULONG i;
    LONG err;

    if (!mp) return;
    io = (struct IOExtSer *)CreateIORequest(mp, sizeof(struct IOExtSer));
    if (!io) { DeleteMsgPort(mp); return; }
    io->io_SerFlags = SERF_XDISABLED | SERF_RAD_BOOGIE;
    if (OpenDevice("serial.device", 0, (struct IORequest *)io, 0)) {
        Printf("B: serial.device non si apre (errore %ld)\n", (LONG)io->IOSer.io_Error);
        DeleteIORequest((struct IORequest *)io); DeleteMsgPort(mp); return;
    }
    io->io_Baud = 31250;
    io->io_ReadLen = io->io_WriteLen = 8;
    io->io_StopBits = 1;
    io->io_SerFlags = SERF_XDISABLED | SERF_RAD_BOOGIE;
    io->IOSer.io_Command = SDCMD_SETPARAMS;
    err = DoIO((struct IORequest *)io);
    Printf("B: serial.device aperto, 31250 baud (esito %ld)\n", err);
    for (i = 0; i < 4; i++) {
        nota[0] = 0x90; nota[1] = (UBYTE)(72 + i); nota[2] = 100;
        io->IOSer.io_Command = CMD_WRITE; io->IOSer.io_Data = nota; io->IOSer.io_Length = 3;
        err = DoIO((struct IORequest *)io);
        if (err) Printf("B: scrittura nota %ld fallita (%ld)\n", (LONG)(72 + i), err);
        Delay(15);
        nota[0] = 0x80; nota[2] = 0;
        io->IOSer.io_Command = CMD_WRITE; io->IOSer.io_Data = nota; io->IOSer.io_Length = 3;
        DoIO((struct IORequest *)io);
        Delay(5);
    }
    PutStr("B: mandate le note 72-75 con serial.device (interrupt).\n");
    CloseDevice((struct IORequest *)io);
    DeleteIORequest((struct IORequest *)io);
    DeleteMsgPort(mp);
}

int main(void)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    Printf("Interrupt seriale TBE abilitato: %s  (INTENAR $%04lx)\n",
           (INTENAR & 1) ? "si'" : "NO", (LONG)INTENAR);
    Printf("Gestore TBE: %s\n", eb->IntVects[0].iv_Node && eb->IntVects[0].iv_Node->ln_Name
           ? eb->IntVects[0].iv_Node->ln_Name : "(nessun nome)");
    strada_a();
    Delay(25);
    strada_b();
    Delay(10);
    SERPER = 31;                                            /* ~114415 baud, come SashimiV/debug */
    PutStr("Fatto. SERPER rimesso a 31.\n");
    return 0;
}
