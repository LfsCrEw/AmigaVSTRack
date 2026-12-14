/* tempo.c - AmigaVSTRack Fase A1: orologio preciso (E-clock di timer.device).
 * In un file a parte perche' <devices/timer.h> e gli header di rete definiscono entrambi struct timeval.
 * Regola delle Scoperte: i tempi si misurano con ReadEClock (DateStamp e Delay sbagliano).
 * ReadEClock si puo' chiamare anche dagli interrupt. */
#include <exec/types.h>
#include <exec/io.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include "tempo.h"

struct Device *TimerBase = NULL;
static struct timerequest tr;
static ULONG eclock_hz;

int tempo_apri(void)
{
    struct EClockVal ev;
    if (OpenDevice((STRPTR)TIMERNAME, UNIT_ECLOCK, (struct IORequest *)&tr, 0) != 0) return 0;
    TimerBase = tr.tr_node.io_Device;
    eclock_hz = ReadEClock(&ev);
    return 1;
}

void tempo_chiudi(void)
{
    if (TimerBase) { CloseDevice((struct IORequest *)&tr); TimerBase = NULL; }
}

ULONG tempo_hz(void) { return eclock_hz; }

/* tic dell'E-clock in 64 bit */
unsigned long long tempo_ora(void)
{
    struct EClockVal ev;
    ReadEClock(&ev);
    return ((unsigned long long)ev.ev_hi << 32) | ev.ev_lo;
}
