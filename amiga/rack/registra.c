/* registra.c - Amiga VST Rack, finestra REGISTRA (VSTRack 0.16, 07/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Incluso da VSTRack.c dopo mixer.c (usa m_gruppo). Registra in WAV o AIFF (24 bit) TUTTO quello che esce dal rack,
 * qualunque canale e con o senza effetti: per questo ha una finestra sua e non sta nel MIXER (richiesta dell'utente).
 * Il file lo scrive il Bridge sul Mac; se la destinazione e' l'Amiga lo copia nella cartella condivisa DOPO lo stop
 * (cosi' la rete non disturba il suono mentre si suona). Messaggi: "REGI", "CMAC" -> Mac; "REGS", "CMAC" <- Mac.
 */

/* reg_formato, reg_dove, reg_mac, reg_amiga, reg_stato, reg_sec, reg_testo: in VSTRack.c (servono anche al rack) */

static struct Window *rwin = NULL;
static UBYTE *rbuf = NULL;
static int   reg_rid = 0;                /* tutta la finestra da ridisegnare */
static int   reg_rid_tempo = 0;          /* solo l'orologio (ogni secondo mentre registra) */
static int   reg_rid_stato = 0;          /* REC partito/fermo: tasto, orologio, stato, riga in fondo */
static LONG  reg_x = -1, reg_y = -1;     /* prefs REGISTRA_X/Y */

#define RW        600
#define R_TESTA   28
#define RY_PAN    (R_TESTA + 2)
#define R_PAN     106
#define RY_PIEDE  (RY_PAN + R_PAN + 4)
#define R_PIEDE   22
#define RH        (RY_PIEDE + R_PIEDE)
#define RX_REC    (BORDO + 12)
#define RL_REC    110
#define RY_REC    (RY_PAN + 10)
#define RX_TEMPO  (RX_REC + RL_REC + 20)
#define RY_RIGA2  (RY_PAN + 56)
#define RX_FMT    (BORDO + 12)
#define RX_DOVE   (RX_FMT + 150)
#define RX_CART   (RX_DOVE + 140)
#define RL_CART   120
#define RY_PERC   (RY_PAN + 82)

enum { RZ_REC = 1, RZ_FMT, RZ_FMT_P, RZ_DOVE, RZ_DOVE_P, RZ_CART };      /* i [<] [>] usano az e az + 1 */
static struct Zona rzona[12];
static int n_rzone = 0, rzone_si = 1;

static void rzona_nuova(int x, int y, int w, int h, int azione, int n)
{
    if (rzone_si && n_rzone < (int)(sizeof(rzona) / sizeof(rzona[0]))) {
        struct Zona *z = &rzona[n_rzone++];
        z->x = x; z->y = y; z->w = w; z->h = h; z->azione = (UBYTE)azione; z->n = (UBYTE)n;
    }
}

static void su_registra(void) { tela = rbuf; tela_w = RW; tela_h = RH; tela_win = rwin; }

static void registra_buf(void)
{
    int i;
    n_rzone = 0;
    rett(0, 0, RW, RH, 0x1B1C1F);
    for (i = 0; i < 2; i++) {
        int x = i ? RW - BORDO : 0;
        sfumato(x, 0, BORDO, RH, 0x4A4D53, 0x34363B);
        rilievo(x, 0, BORDO, RH, 0x6A6E75, 0x202226);
        vite(x + BORDO / 2, RY_PAN + R_PAN / 2);
    }
    sfumato(BORDO, 0, RW - 2 * BORDO, R_TESTA - 4, 0x34373C, 0x222327);
    rilievo(BORDO, 0, RW - 2 * BORDO, R_TESTA - 4, 0x575B62, 0x111214);
    sfumato(BORDO + 2, RY_PAN, RW - 2 * BORDO - 4, R_PAN, 0x45484E, 0x2B2D31);
    rilievo(BORDO + 2, RY_PAN, RW - 2 * BORDO - 4, R_PAN, 0x5E6269, 0x141517);
    tasto(RX_REC, RY_REC, RL_REC, 26, reg_stato == 1);   rzona_nuova(RX_REC, RY_REC, RL_REC, 26, RZ_REC, 0);
    cerchio(RX_REC + 16, RY_REC + 13, 6, reg_stato == 1 ? 0xC01010 : 0x502020, reg_stato == 1 ? 0xFF8080 : 0x805050);
    rett(RX_TEMPO, RY_REC + 2, 80, 22, 0x101418); rilievo(RX_TEMPO, RY_REC + 2, 80, 22, 0x050607, 0x50545A);
    m_gruppo(RX_FMT, RY_RIGA2, 56, RZ_FMT, 0, rzona_nuova);
    m_gruppo(RX_DOVE, RY_RIGA2, 64, RZ_DOVE, 0, rzona_nuova);
    tasto(RX_CART, RY_RIGA2 - 1, RL_CART, 20, 0);         rzona_nuova(RX_CART, RY_RIGA2 - 1, RL_CART, 20, RZ_CART, 0);
    sfumato(BORDO, RY_PIEDE, RW - 2 * BORDO, R_PIEDE, 0x26282B, 0x1A1B1E);
}

static void registra_testo(void)
{
    char t[260];
    const char *c = reg_dove ? reg_amiga : reg_mac;
    int alto = tela_win->RPort->TxHeight;
    scrivi(BORDO + 12, (R_TESTA - 4 - alto) / 2, P_AMBRA, "REGISTRA", 0);
    scrivi(BORDO + 110, (R_TESTA - 4 - alto) / 2, P_GRIGIO, "tutto quello che esce dal rack", RW - BORDO - 122);
    scrivi_centro(RX_REC + 28, RY_REC, RL_REC - 28, 26, reg_stato == 1 ? P_ROSSO : P_BIANCO, reg_stato == 1 ? "STOP" : "REC");
    sprintf(t, "%02lu:%02lu", (ULONG)(reg_sec / 60), (ULONG)(reg_sec % 60));
    scrivi_centro(RX_TEMPO, RY_REC + 2, 80, 22, reg_stato == 1 ? P_ROSSO : P_AMBRA, t);
    scrivi(RX_TEMPO + 96, RY_REC + (26 - alto) / 2, reg_stato == 2 ? P_ROSSO : P_GRIGIO,
           reg_stato == 1 ? "sto registrando" : reg_stato == 3 ? "copio sull'Amiga..." : reg_stato == 2 ? "errore" : "fermo",
           RW - BORDO - 12 - RX_TEMPO - 96);
    m_gruppo_testo(RX_FMT, RY_RIGA2, 56, "FORMATO", reg_formato ? "AIFF" : "WAV", P_AMBRA, "<", ">");
    m_gruppo_testo(RX_DOVE, RY_RIGA2, 64, "SALVA SU", reg_dove ? "Amiga" : "Mac", P_AMBRA, "<", ">");
    scrivi_centro(RX_CART, RY_RIGA2 - 1, RL_CART, 20, P_BIANCO, "Cartella...");
    sprintf(t, "Cartella: %.230s", *c ? c : reg_dove ? "(scegli una cartella condivisa col Mac)" : "Musica/AmigaVSTRack (sul Mac)");
    scrivi(RX_FMT, RY_PERC, *c ? P_BIANCO : P_GRIGIO, t, RW - 2 * BORDO - 24);
    if (reg_stato == 1 || reg_stato == 3) sprintf(t, "File: %.180s", reg_testo);
    else if (reg_testo[0])                sprintf(t, "%s%.180s", reg_stato == 2 ? "" : "Registrato: ", reg_testo);
    else strcpy(t, reg_dove ? "Il file si scrive sul Mac e si copia sull'Amiga quando premi STOP." : "Premi REC quando vuoi.");
    scrivi(BORDO + 12, RY_PIEDE + (R_PIEDE - alto) / 2, reg_stato == 2 ? P_ROSSO : P_GRIGIO, t, RW - 2 * BORDO - 24);
}

static void disegna_registra(void)
{
    if (!rwin || !rbuf) return;
    su_registra();
    if (!strato_libero()) { reg_rid = 1; return; }
    registra_buf();
    __WritePixelArray(CyberGfxBase, rbuf, 0, 0, RW * 3, rwin->RPort, rwin->BorderLeft, rwin->BorderTop, RW, RH, RECTFMT_RGB);
    SetDrMd(rwin->RPort, JAM1);
    registra_testo();
    reg_rid = 0; reg_rid_tempo = 0; reg_rid_stato = 0;
    UnlockLayerRom(rwin->WLayer);
}

/* Ogni secondo cambia solo l'orologio: si rifa' quel pezzetto (80x22), MAI tutta la finestra. Ridisegnarla tutta
 * (sfumature + ~290 KB) fermava il rack per decine di ms ogni secondo: le note di OctaMED arrivavano in ritardo. */
static void disegna_tempo_registra(void)
{
    char t[16];
    if (!rwin || !rbuf) return;
    su_registra();
    if (!strato_libero()) return;                       /* resta reg_rid_tempo: si riprova al giro dopo */
    rett(RX_TEMPO, RY_REC + 2, 80, 22, 0x101418); rilievo(RX_TEMPO, RY_REC + 2, 80, 22, 0x050607, 0x50545A);
    __WritePixelArray(CyberGfxBase, rbuf, RX_TEMPO, RY_REC + 2, RW * 3, rwin->RPort,
                      rwin->BorderLeft + RX_TEMPO, rwin->BorderTop + RY_REC + 2, 80, 22, RECTFMT_RGB);
    SetDrMd(rwin->RPort, JAM1);
    sprintf(t, "%02lu:%02lu", (ULONG)(reg_sec / 60), (ULONG)(reg_sec % 60));
    scrivi_centro(RX_TEMPO, RY_REC + 2, 80, 22, reg_stato == 1 ? P_ROSSO : P_AMBRA, t);
    reg_rid_tempo = 0;
    UnlockLayerRom(rwin->WLayer);
}

/* REC partito o fermato: si rifanno nel disegno il tasto e l'orologio, poi si copiano sullo schermo SOLO i pezzi che
 * cambiano (tasto, orologio, scritta dello stato, riga in fondo; il fondo senza scritte sta gia' in rbuf) e si
 * riscrivono i testi. Prima si ridisegnava tutta la finestra: lo scatto all'inizio della registrazione. */
static void disegna_stato_registra(void)
{
    struct RastPort *r;
    if (!rwin || !rbuf) return;
    su_registra();
    if (!strato_libero()) return;                       /* resta reg_rid_stato: si riprova al giro dopo */
    r = rwin->RPort;
    tasto(RX_REC, RY_REC, RL_REC, 26, reg_stato == 1);
    cerchio(RX_REC + 16, RY_REC + 13, 6, reg_stato == 1 ? 0xC01010 : 0x502020, reg_stato == 1 ? 0xFF8080 : 0x805050);
    rett(RX_TEMPO, RY_REC + 2, 80, 22, 0x101418); rilievo(RX_TEMPO, RY_REC + 2, 80, 22, 0x050607, 0x50545A);
    rett(RX_FMT + 20, RY_RIGA2, 56, 18, 0x101418);  rilievo(RX_FMT + 20, RY_RIGA2, 56, 18, 0x050607, 0x50545A);   /* WAV/AIFF */
    rett(RX_DOVE + 20, RY_RIGA2, 64, 18, 0x101418); rilievo(RX_DOVE + 20, RY_RIGA2, 64, 18, 0x050607, 0x50545A);  /* Mac/Amiga */
    __WritePixelArray(CyberGfxBase, rbuf, RX_FMT + 20, RY_RIGA2, RW * 3, r, rwin->BorderLeft + RX_FMT + 20,
                      rwin->BorderTop + RY_RIGA2, 56, 18, RECTFMT_RGB);
    __WritePixelArray(CyberGfxBase, rbuf, RX_DOVE + 20, RY_RIGA2, RW * 3, r, rwin->BorderLeft + RX_DOVE + 20,
                      rwin->BorderTop + RY_RIGA2, 64, 18, RECTFMT_RGB);
    __WritePixelArray(CyberGfxBase, rbuf, RX_REC, RY_REC, RW * 3, r, rwin->BorderLeft + RX_REC, rwin->BorderTop + RY_REC,
                      RW - BORDO - 4 - RX_REC, 26, RECTFMT_RGB);                       /* tasto + orologio + stato */
    __WritePixelArray(CyberGfxBase, rbuf, RX_FMT, RY_PERC, RW * 3, r, rwin->BorderLeft + RX_FMT, rwin->BorderTop + RY_PERC,
                      RW - 2 * BORDO - 24, r->TxHeight + 2, RECTFMT_RGB);              /* riga della cartella */
    __WritePixelArray(CyberGfxBase, rbuf, BORDO, RY_PIEDE, RW * 3, r, rwin->BorderLeft + BORDO, rwin->BorderTop + RY_PIEDE,
                      RW - 2 * BORDO, R_PIEDE, RECTFMT_RGB);                           /* riga in fondo */
    SetDrMd(r, JAM1);
    registra_testo();                                   /* le scritte che non cambiano ricadono identiche su se stesse */
    reg_rid_stato = 0; reg_rid_tempo = 0;
    UnlockLayerRom(rwin->WLayer);
}

static void chiudi_registra(void)
{
    if (rwin) { reg_x = rwin->LeftEdge; reg_y = rwin->TopEdge; CloseWindow(rwin); rwin = NULL; }
}

static void apri_registra(void)
{
    struct Screen *scr;
    if (rwin) { WindowToFront(rwin); ActivateWindow(rwin); return; }
    if (!rbuf && !(rbuf = AllocVec(RW * RH * 3, MEMF_ANY))) { avvisa("Memoria insufficiente per REGISTRA"); return; }
    if (!(scr = blocca_schermo())) return;
    rwin = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr,
        WA_Left, reg_x >= 0 ? reg_x : (win ? win->LeftEdge + 60 : 60), WA_Top, reg_y >= 0 ? reg_y : (win ? win->TopEdge + 80 : 80),
        WA_InnerWidth, RW, WA_InnerHeight, RH,
        WA_Title, (ULONG)"Amiga VST Rack - REGISTRA",
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
        WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_SmartRefresh, TRUE, WA_AutoAdjust, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_REFRESHWINDOW,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    disegna_registra();
}

/* cartella dell'Amiga: deve stare su un volume condiviso col Mac (il Mac ci copia il file) */
static void scegli_cartella_amiga(void)
{
    struct FileRequester *fr;
    if (!AslBase) { avvisa("Manca asl.library"); return; }
    if (!(fr = AllocAslRequestTags(ASL_FileRequest, TAG_DONE))) return;
    if (AslRequestTags(fr,
            ASLFR_Window, (ULONG)rwin,
            ASLFR_TitleText, (ULONG)"Cartella per le registrazioni (condivisa col Mac)",
            ASLFR_InitialDrawer, (ULONG)(reg_amiga[0] ? reg_amiga : "Dati:"),
            ASLFR_DrawersOnly, TRUE,
            TAG_DONE)) {
        int l;
        strncpy(reg_amiga, fr->fr_Drawer, sizeof(reg_amiga) - 2); reg_amiga[sizeof(reg_amiga) - 2] = 0;
        l = strlen(reg_amiga);
        if (l && reg_amiga[l - 1] != ':' && reg_amiga[l - 1] != '/') strcat(reg_amiga, "/");
        if (!strchr(reg_amiga, ':')) { avvisa("Scegli una cartella con il nome del volume (es. Dati:)"); reg_amiga[0] = 0; }
        salva_prefs_zitto();
    }
    FreeAslRequest(fr);
}

static void registra_rec(void)
{
    UBYTE d[260];
    const char *c = reg_dove ? reg_amiga : reg_mac;
    int l = strlen(c);
    if (coll != 2) { avvisa("Bridge non collegato"); return; }
    if (reg_stato == 1) { d[0] = 0; d[1] = (UBYTE)reg_formato; d[2] = (UBYTE)reg_dove; d[3] = 0; manda("REGI", d, 4); return; }
    if (reg_dove && !l) { strcpy(reg_testo, "Scegli prima la cartella dell'Amiga (Cartella...)"); reg_stato = 2; reg_rid_stato = 1; return; }
    if (l > 250) l = 250;
    d[0] = 1; d[1] = (UBYTE)reg_formato; d[2] = (UBYTE)reg_dove;
    memcpy(d + 3, c, l); d[3 + l] = 0;
    manda("REGI", d, 4 + l);
}

static void clic_registra(int x, int y)
{
    int i;
    for (i = 0; i < n_rzone; i++) {
        struct Zona *z = &rzona[i];
        if (x < z->x || y < z->y || x >= z->x + z->w || y >= z->y + z->h) continue;
        switch (z->azione) {
        case RZ_REC:  registra_rec(); return;
        case RZ_FMT:  case RZ_FMT_P:
            if (reg_stato == 1) return;                      /* mentre registra non si cambia */
            reg_formato = !reg_formato; salva_prefs_zitto(); reg_rid_stato = 1; return;     /* solo i pezzi che cambiano */
        case RZ_DOVE: case RZ_DOVE_P:
            if (reg_stato == 1) return;
            reg_dove = !reg_dove; if (reg_stato == 2) { reg_stato = 0; reg_testo[0] = 0; }
            salva_prefs_zitto(); reg_rid_stato = 1; return;
        case RZ_CART:
            if (reg_stato == 1) return;
            if (reg_dove) { scegli_cartella_amiga(); reg_rid_stato = 1; }
            else if (coll == 2) { manda("CMAC", NULL, 0); strcpy(reg_testo, "Scegli la cartella sullo schermo del Mac"); reg_stato = 0; reg_rid_stato = 1; }
            else avvisa("Bridge non collegato");
            return;
        }
    }
}

static void eventi_registra(void)
{
    struct IntuiMessage *im;
    int chiudi = 0;
    if (!rwin) return;
    while ((im = (struct IntuiMessage *)GetMsg(rwin->UserPort))) {
        ULONG cl = im->Class;
        UWORD code = im->Code;
        int x = im->MouseX - rwin->BorderLeft, y = im->MouseY - rwin->BorderTop;
        ReplyMsg((struct Message *)im);
        if (cl == IDCMP_CLOSEWINDOW) chiudi = 1;
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) clic_registra(x, y);
        else if (cl == IDCMP_REFRESHWINDOW) { BeginRefresh(rwin); EndRefresh(rwin, TRUE); reg_rid = 1; }
    }
    if (chiudi) chiudi_registra();
}

/* ---- messaggi del Bridge (da esegui) ---- */
static void mixer_regs(void)
{
    const UBYTE *fine = msg + msg_len;
    int prima = reg_stato;
    char testo_prima[sizeof(reg_testo)];
    strcpy(testo_prima, reg_testo);
    reg_stato = msg[0];
    reg_sec = ((ULONG)msg[1] << 24) | ((ULONG)msg[2] << 16) | ((ULONG)msg[3] << 8) | msg[4];
    prendi_testo(msg + 5, fine, reg_testo, sizeof(reg_testo));
    if (reg_stato == prima && !strcmp(testo_prima, reg_testo)) { reg_rid_tempo = 1; return; }   /* solo il tempo */
    /* "Registrato: ..." lo manda gia' il Bridge (AVVI): qui solo gli errori, che il Bridge non annuncia */
    if (reg_stato == 2) avvisa(reg_testo);
    if ((prima == 1) != (reg_stato == 1)) rec_tasto_rid = 1;   /* solo il tasto REC del rack (rosso mentre registra) */
    reg_rid_stato = 1;                                          /* nella finestra REGISTRA: solo le parti che cambiano */
}

static void mixer_cmac(void)
{
    const UBYTE *fine = msg + msg_len;
    char t[256];
    prendi_testo(msg, fine, t, sizeof(t));
    reg_testo[0] = 0;
    if (t[0]) { strcpy(reg_mac, t); salva_prefs_zitto(); }       /* vuoto = annullato sul Mac */
    reg_rid_stato = 1;
}
