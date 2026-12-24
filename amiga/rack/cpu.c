/* cpu.c - VSTRack 0.27 (24/12/2026): il MISURATORE DELLA CPU vera dell'Amiga - SkIzZoLFs / LfsCrew
 * (incluso da VSTRack.c come mixer.c, fader.c e registra.c)
 *
 * L'utente: l'indicatore di Directory Opus diceva 57-61% quando amigent misurava 34%; "uno strumento che gira
 * sull'Amiga e ci dice cosa succede", nel rack, che parli col Bridge.
 *
 * COME: un processo a priorita' 25 (sopra RackA1 21 e input.device 20) si sveglia ogni 10 ms e guarda il primo della
 * lista dei PRONTI: e' quello che girava un attimo prima della sveglia (lista vuota = Amiga libera). Come amiga_cpu
 * di amigent. Costo: 100 risvegli al secondo di pochi microsecondi.
 * FERMI: se la sveglia arriva con oltre 15 ms di ritardo, qualcuno ha tenuto fermo TUTTO il multitasking (Forbid o
 * Disable: un driver, un programma) oppure ha girato un programma sopra 25. Si segna quanto e chi era in testa ai
 * pronti al risveglio (il PROBABILE colpevole: chi molla il Forbid viene rimesso in fila e il primo e' di solito lui).
 * FILA: lo stesso task in testa per tanti campioni di seguito (un programma ad alta priorita' che non molla mai).
 * Ogni 2 s: la CPU in % nella testata del rack (LED verde/giallo/rosso) e al Bridge ("CPUA", testo):
 *   cpu|fermo_ms|chi_fermo|fila_ms|chi_fila|nome1:perc1,nome2:perc2,nome3:perc3
 * Il Bridge lo scrive nel registro (i fermi subito, il riepilogo ogni 30 s): i BUCHI hanno finalmente un nome. */

#define CPU_PASSO_US 10000
#define CPU_TAB      32
#define CPU_NOME     28
#define CPU_PRI      25

/* scritto dal misuratore, letto dal ciclo principale: tutti e due sotto Forbid */
static struct {
    struct Task *chi[CPU_TAB];
    UWORD n[CPU_TAB];
    UWORD campioni, liberi, altri;
    struct Task *fila_chi; UWORD fila_n;          /* chi e' in testa adesso e da quanti campioni */
    struct Task *lungo_chi; UWORD lungo_n;        /* la fila piu' lunga del periodo */
    ULONG fermo_us; struct Task *fermo_chi;       /* il fermo piu' lungo del periodo */
} cm;

static volatile int cpu_vivo = 0;
static struct Task *cpu_task = NULL, *cpu_padre = NULL;
static int cpu_perc = -1;                         /* l'ultimo valore mostrato (-1 = ancora niente) */
static int cpu_rid = 0;                           /* la testata va aggiornata */
static ULONG cpu_t_rapporto = 0;

struct CpuEClock { ULONG hi, lo; };
struct CpuSveglia { struct IORequest io; ULONG secs, micro; };   /* = timerequest (devices/timer.h litiga con la rete) */
ULONG __CpuReadEClock(__reg("a6") struct Device *b, __reg("a0") struct CpuEClock *e) = "\tjsr\t-60(a6)";

static unsigned long long cpu_ec(struct CpuEClock *e) { return ((unsigned long long)e->hi << 32) | e->lo; }

static void cpu_campiona(ULONG dt_us)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    struct Task *t;
    int i;
    Disable();                                    /* la lista la toccano anche gli interrupt (Signal) */
    t = (struct Task *)eb->TaskReady.lh_Head;
    if (!t->tc_Node.ln_Succ) t = NULL;
    Enable();
    Forbid();
    cm.campioni++;
    if (!t) cm.liberi++;
    else {
        for (i = 0; i < CPU_TAB && cm.chi[i] && cm.chi[i] != t; i++) ;
        if (i < CPU_TAB) { cm.chi[i] = t; cm.n[i]++; } else cm.altri++;
    }
    if (t && t == cm.fila_chi) cm.fila_n++; else { cm.fila_chi = t; cm.fila_n = 1; }
    if (t && cm.fila_n > cm.lungo_n) { cm.lungo_n = cm.fila_n; cm.lungo_chi = t; }
    if (dt_us > CPU_PASSO_US + 15000 && dt_us - CPU_PASSO_US > cm.fermo_us) { cm.fermo_us = dt_us - CPU_PASSO_US; cm.fermo_chi = t; }
    Permit();
}

static void misuratore_cpu(void)
{
    struct MsgPort *mp = CreateMsgPort();
    struct CpuSveglia *tr = mp ? (struct CpuSveglia *)CreateIORequest(mp, sizeof(struct CpuSveglia)) : NULL;
    int ok = tr && !OpenDevice((STRPTR)"timer.device", 0 /* UNIT_MICROHZ */, (struct IORequest *)tr, 0);
    cpu_vivo = 1;
    Signal(cpu_padre, SIGBREAKF_CTRL_E);          /* partito: il padre puo' andare avanti */
    if (ok) {
        struct Device *tb = tr->io.io_Device;
        struct CpuEClock e;
        unsigned long long prima, ora;
        ULONG hz = __CpuReadEClock(tb, &e);
        prima = cpu_ec(&e);
        for (;;) {
            tr->io.io_Command = 9;                /* TR_ADDREQUEST */
            tr->secs = 0; tr->micro = CPU_PASSO_US;
            SendIO((struct IORequest *)tr);
            if (Wait(SIGBREAKF_CTRL_C | (1UL << mp->mp_SigBit)) & SIGBREAKF_CTRL_C) {
                AbortIO((struct IORequest *)tr); WaitIO((struct IORequest *)tr);
                break;
            }
            WaitIO((struct IORequest *)tr);
            __CpuReadEClock(tb, &e);
            ora = cpu_ec(&e);
            cpu_campiona(hz ? (ULONG)((ora - prima) * 1000000ULL / hz) : CPU_PASSO_US);
            prima = ora;
        }
        CloseDevice((struct IORequest *)tr);
    }
    if (tr) DeleteIORequest((struct IORequest *)tr);
    if (mp) DeleteMsgPort(mp);
    Forbid();
    cpu_vivo = 0;                                 /* finisce dentro Forbid: il padre non lo vede a meta' */
}

static void avvia_cpu(void)
{
    cpu_padre = FindTask(NULL);
    memset(&cm, 0, sizeof(cm));
    SetSignal(0, SIGBREAKF_CTRL_E);
    Forbid();
    cpu_task = (struct Task *)CreateNewProcTags(NP_Entry, (ULONG)misuratore_cpu, NP_Name, (ULONG)"VSTRack CPU",
                                               NP_StackSize, 4096, NP_Priority, CPU_PRI, NP_Output, 0, NP_Input, 0,
                                               NP_WindowPtr, (ULONG)-1, TAG_DONE);
    Permit();
    if (cpu_task) Wait(SIGBREAKF_CTRL_E);
    cpu_t_rapporto = millis();
}

static void ferma_cpu(void)
{
    if (!cpu_task) return;
    Signal(cpu_task, SIGBREAKF_CTRL_C);
    while (cpu_vivo) Delay(1);                    /* il suo codice sta nel nostro programma: si aspetta */
    cpu_task = NULL;
}

/* sotto Forbid: il nome di un task SOLO se esiste ancora (pronti, in attesa o noi); per i comandi lanciati da Shell
 * il nome del comando (RackA1 si rinomina da se' "RackA1 canale N") */
static int cpu_in_lista(struct List *l, struct Task *t)
{
    struct Node *n;
    for (n = l->lh_Head; n->ln_Succ; n = n->ln_Succ) if ((struct Task *)n == t) return 1;
    return 0;
}
static void cpu_nome(struct Task *t, char *d)
{
    struct ExecBase *eb = *(struct ExecBase **)4;
    const char *s = NULL;
    int i, l = 0;
    char *p;
    d[0] = 0;
    if (!t) { strcpy(d, "-"); return; }
    if (t != eb->ThisTask && !cpu_in_lista(&eb->TaskReady, t) && !cpu_in_lista(&eb->TaskWait, t)) { strcpy(d, "(finito)"); return; }
    if (t->tc_Node.ln_Type == NT_PROCESS) {
        /* comando lanciato da Shell: il nome del file, senza il percorso (prima si tagliava il percorso a 27 lettere e poi
         * si prendeva la fine: "Dati:Coding/AmigaVSTRack/Ra" -> "Ra"). Se il task si e' dato un nome che comincia come il
         * comando ("RackA1 canale 13") si tiene quello, che dice di piu'. */
        struct CommandLineInterface *cli = (struct CommandLineInterface *)BADDR(((struct Process *)t)->pr_CLI);
        if (cli && cli->cli_Module && cli->cli_CommandName) {
            UBYTE *b = (UBYTE *)BADDR(cli->cli_CommandName);
            if (b && b[0]) {
                char tutto[256];
                memcpy(tutto, b + 1, b[0]); tutto[b[0]] = 0;
                s = FilePart((STRPTR)tutto);
                l = strlen(s);
                if (t->tc_Node.ln_Name && l && !strncmp(t->tc_Node.ln_Name, s, l)) s = t->tc_Node.ln_Name;
                strncpy(d, s, CPU_NOME - 1); d[CPU_NOME - 1] = 0;
            }
        }
    }
    if (!d[0] && t->tc_Node.ln_Name) { strncpy(d, t->tc_Node.ln_Name, CPU_NOME - 1); d[CPU_NOME - 1] = 0; }
    if (!d[0]) strcpy(d, "?");
    for (i = 0; d[i]; i++) if (d[i] == '|' || d[i] == ',' || d[i] == ':') d[i] = '/';   /* separatori del messaggio */
    for (p = d + strlen(d); p > d && p[-1] == ' '; ) *--p = 0;
}

/* dal ciclo principale: ogni 2 s legge e azzera, aggiorna la testata e lo manda al Bridge */
static void cpu_rapporto(void)
{
    static char testo[260];
    char top_n[3][CPU_NOME], nfermo[CPU_NOME], nlungo[CPU_NOME];
    UWORD top_c[3] = {0, 0, 0};
    UWORD camp, lib, lungo;
    ULONG fermo;
    int i, j, k, perc;
    if (!cpu_task || millis() - cpu_t_rapporto < 2000) return;
    cpu_t_rapporto = millis();
    top_n[0][0] = top_n[1][0] = top_n[2][0] = 0;
    Forbid();
    camp = cm.campioni; lib = cm.liberi; fermo = cm.fermo_us; lungo = cm.lungo_n;
    cpu_nome(cm.fermo_chi, nfermo);
    cpu_nome(cm.lungo_chi, nlungo);
    for (i = 0; i < CPU_TAB && cm.chi[i]; i++) {
        for (j = 0; j < 3 && top_c[j] >= cm.n[i]; j++) ;
        if (j == 3) continue;
        for (k = 2; k > j; k--) { top_c[k] = top_c[k - 1]; strcpy(top_n[k], top_n[k - 1]); }
        top_c[j] = cm.n[i];
        cpu_nome(cm.chi[i], top_n[j]);
    }
    memset(&cm, 0, sizeof(cm));
    Permit();
    if (camp < 20) return;                        /* misuratore fermo quasi tutto il tempo: niente numeri finti */
    perc = (int)((ULONG)(camp - lib) * 100 / camp);
    if (perc != cpu_perc) { cpu_perc = perc; cpu_rid = 1; }
    sprintf(testo, "%d|%lu|%s|%lu|%s|", perc, (unsigned long)(fermo / 1000), fermo ? nfermo : "-",
            (unsigned long)lungo * (CPU_PASSO_US / 1000), lungo ? nlungo : "-");
    for (j = 0; j < 3 && top_c[j]; j++)
        sprintf(testo + strlen(testo), "%s%s:%d", j ? "," : "", top_n[j], (int)((ULONG)top_c[j] * 100 / camp));
    manda("CPUA", (const UBYTE *)testo, strlen(testo));
}

/* ---- la testata: dove c'erano i crediti (ora nel titolo della finestra) ---- */
static int cpu_x0(void) { return BORDO + 12 + TextLength(win->RPort, "AMIGA VST RACK", 14) + 24; }

static void cpu_buf(int xc, int w)                /* nel buffer: il pezzo di testata e il LED */
{
    ULONG c = 0x404349, centro = 0x80848B;        /* grigio: ancora nessuna misura */
    if (cpu_perc >= 0 && cpu_perc < 60)      { c = 0x139040; centro = 0x90FFB0; }
    else if (cpu_perc >= 60 && cpu_perc < 85) { c = 0x8A7010; centro = 0xFFE070; }
    else if (cpu_perc >= 85)                  { c = 0x901818; centro = 0xFF9090; }
    sfumato(xc, 0, w, TESTA - 4, 0x34373C, 0x222327);              /* come la testata intera, stessa altezza */
    rett(xc, 0, w, 1, 0x575B62); rett(xc, TESTA - 5, w, 1, 0x111214);
    cerchio(xc + 6, (TESTA - 4) / 2, 5, c, centro);
}

static void cpu_scritta(int xc, int w)            /* sopra il buffer gia' mandato */
{
    char t[16];
    if (cpu_perc >= 0) sprintf(t, "CPU %d%%", cpu_perc); else strcpy(t, "CPU --");
    scrivi(xc + 16, (TESTA - 4 - win->RPort->TxHeight) / 2, cpu_perc >= 0 ? P_BIANCO : P_GRIGIO, t, w - 18);
}

static void disegna_cpu(void)                     /* solo il pezzo della CPU, mai tutta la testata */
{
    int xc, w;
    if (!win || !buf || da_ridisegnare) return;   /* il ridisegno completo lo fa comunque */
    su_rack();
    xc = cpu_x0(); w = X_LED_BR - 16 - xc;
    if (w < 40) { cpu_rid = 0; return; }
    cpu_buf(xc, w);
    if (!strato_libero()) return;                 /* resta cpu_rid: si riprova al giro dopo */
    pezzo_copia(xc, 0, w, TESTA - 4);
    SetDrMd(win->RPort, JAM1);
    cpu_scritta(xc, w);
    cpu_rid = 0;
    UnlockLayerRom(win->WLayer);
}
