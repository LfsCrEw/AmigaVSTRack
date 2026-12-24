/* fader.c - Amiga VST Rack, pannello MIXER a fader (VSTRack 0.20, 09/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Incluso da VSTRack.c, dopo mixer.c. Richiesta dell'utente 09/12/2026: il vecchio "MIXER" (righe con gli effetti)
 * si chiama ora FX; il MIXER vero sono 8 fader, uno per ogni slot del rack, legati al VOLUME del rack:
 *   - fader da trascinare (0..200%, 100 = la riga chiara): valori qualunque, 31, 46, 57...
 *   - "-" "+" e la rotellina: passi di 1, con Shift di 5 (0.26; prima sempre 5, troppo per l'utente)
 *   - MUTE
 * Mentre si trascina si manda al Bridge al massimo ogni 40 ms (il Bridge fa scivolare il volume, niente scatti);
 * al rilascio il valore finale e il modulo del rack. Si ridisegna SOLO la striscia che cambia (meno lag possibile).
 */

#define F_STRISCE  SLOT_VIS
#define F_L        72                     /* larghezza di una striscia */
#define FW         (2 * BORDO + F_STRISCE * F_L + 8)
#define F_TESTA    28
#define F_ALTO     256                    /* fino sotto il MUTE (F_MUTO_Y + 18 + 6) */
#define FH         (F_TESTA + F_ALTO + 6)
#define F_TY       (F_TESTA + 30)         /* cima della guida */
#define F_TL       150                    /* lunghezza della guida = 0..200 */
#define F_MANO_W   34
#define F_MANO_H   12
#define F_VAL_Y    (F_TY + F_TL + 10)
#define F_PM_Y     (F_VAL_Y + 18)
#define F_MUTO_Y   (F_PM_Y + 24)

static struct Window *fwin = NULL;
static UBYTE *fbuf = NULL;
static LONG   fad_x = -1, fad_y = -1;    /* posizione della finestra (prefs FADER_X/Y) */
static int    fad_rid = 0;               /* tutto da ridisegnare */
static ULONG  fad_rid_strisce = 0;       /* bit n = striscia n da ridisegnare */
static ULONG  fad_rid_vol = 0;           /* 0.26: bit n = solo fader e numero della striscia n */
static ULONG  fad_rid_muto = 0;          /* 0.26: bit n = fader, numero e tasto MUTE della striscia n */
static int    fad_trascina = -1;         /* striscia che si sta trascinando */
static int    fad_attesa = -1;           /* striscia con un valore non ancora mandato */
static ULONG  fad_t_mandato = 0;

enum { FZ_GUIDA = 1, FZ_MENO, FZ_PIU, FZ_MUTO };
static struct Zona fzona[F_STRISCE * 4];
static int n_fzone = 0, fzone_si = 1;

static void su_fader(void) { tela = fbuf; tela_w = FW; tela_h = FH; tela_win = fwin; }

static void fzona_nuova(int x, int y, int w, int h, int azione, int n)
{
    if (fzone_si && n_fzone < (int)(sizeof(fzona) / sizeof(fzona[0]))) {
        struct Zona *z = &fzona[n_fzone++];
        z->x = x; z->y = y; z->w = w; z->h = h; z->azione = (UBYTE)azione; z->n = (UBYTE)n;
    }
}

static int f_sx(int i) { return BORDO + 4 + i * F_L; }
static int f_mano_y(int v) { return F_TY + F_TL - v * F_TL / 200; }     /* centro della manopola */

static int f_valore_da_y(int y)
{
    int v = (F_TY + F_TL - y) * 200 / F_TL;
    return v < 0 ? 0 : v > 200 ? 200 : v;
}

static void fstriscia_buf(int i)
{
    struct Slot *s = &slot[i];
    int x = f_sx(i), cx = x + F_L / 2, on = s->stato == 2, my, k;
    sfumato(x, F_TESTA, F_L - 2, F_ALTO, on ? 0x45484E : 0x2A2C30, on ? 0x2B2D31 : 0x222326);
    rilievo(x, F_TESTA, F_L - 2, F_ALTO, 0x5E6269, 0x141517);
    /* guida e tacche (ogni 25%, la 100% piu' chiara) */
    rett(cx - 2, F_TY, 4, F_TL, 0x0C0D0F); rilievo(cx - 3, F_TY - 1, 6, F_TL + 2, 0x050607, 0x50545A);
    for (k = 0; k <= 200; k += 25) {
        int yy = f_mano_y(k);
        rett(x + 8, yy, k == 100 ? 14 : 8, 1, k == 100 ? 0xC0C4CA : 0x6A6E75);
        rett(x + F_L - 10 - (k == 100 ? 14 : 8), yy, k == 100 ? 14 : 8, 1, k == 100 ? 0xC0C4CA : 0x6A6E75);
    }
    if (on) {
        my = f_mano_y(s->vol);
        sfumato(cx - F_MANO_W / 2, my - F_MANO_H / 2, F_MANO_W, F_MANO_H, s->muto ? 0x806010 : 0xB8BCC2, s->muto ? 0x503A08 : 0x60646B);
        rilievo(cx - F_MANO_W / 2, my - F_MANO_H / 2, F_MANO_W, F_MANO_H, 0xE0E4EA, 0x1C1D20);
        rett(cx - F_MANO_W / 2 + 3, my, F_MANO_W - 6, 1, 0x202226);
        fzona_nuova(x, F_TY - 8, F_L - 2, F_TL + 16, FZ_GUIDA, i);
        tasto(x + 6, F_PM_Y, 26, 18, 0);              fzona_nuova(x + 6, F_PM_Y, 26, 18, FZ_MENO, i);
        tasto(x + F_L - 34, F_PM_Y, 26, 18, 0);       fzona_nuova(x + F_L - 34, F_PM_Y, 26, 18, FZ_PIU, i);
        tasto(x + 6, F_MUTO_Y, F_L - 14, 18, s->muto); fzona_nuova(x + 6, F_MUTO_Y, F_L - 14, 18, FZ_MUTO, i);
    }
    rett(x + 4, F_VAL_Y, F_L - 10, 16, 0x101418); rilievo(x + 4, F_VAL_Y, F_L - 10, 16, 0x050607, 0x50545A);
}

static void fstriscia_testo(int i)
{
    struct Slot *s = &slot[i];
    int x = f_sx(i), on = s->stato == 2;
    char t[16];
    sprintf(t, "%d", i + 1);
    scrivi(x + 6, F_TESTA + 4, P_GRIGIO, t, 0);
    scrivi(x + 20, F_TESTA + 4, on ? P_BIANCO : P_GRIGIO, s->stato ? s->nome : "vuoto", F_L - 26);
    if (on) {
        sprintf(t, "%d%%", (int)s->vol);
        scrivi_centro(x + 4, F_VAL_Y, F_L - 10, 16, s->muto ? P_GRIGIO : P_AMBRA, t);
        scrivi_centro(x + 6, F_PM_Y, 26, 18, P_BIANCO, "-");
        scrivi_centro(x + F_L - 34, F_PM_Y, 26, 18, P_BIANCO, "+");
        scrivi_centro(x + 6, F_MUTO_Y, F_L - 14, 18, s->muto ? P_AMBRA : P_BIANCO, "MUTE");
    }
}

static void disegna_fader(void)
{
    int i;
    if (!fwin || !fbuf) return;
    su_fader();
    if (!strato_prova())  return;                    /* schermo bloccato: si riprova al prossimo giro */
    n_fzone = 0;
    rett(0, 0, FW, FH, 0x1B1C1F);
    for (i = 0; i < 2; i++) {
        int x = i ? FW - BORDO : 0;
        sfumato(x, 0, BORDO, FH, 0x4A4D53, 0x34363B);
        rilievo(x, 0, BORDO, FH, 0x6A6E75, 0x202226);
        vite(x + BORDO / 2, 14); vite(x + BORDO / 2, FH - 14);
    }
    sfumato(BORDO, 0, FW - 2 * BORDO, F_TESTA - 4, 0x34373C, 0x222327);
    rilievo(BORDO, 0, FW - 2 * BORDO, F_TESTA - 4, 0x575B62, 0x111214);
    for (i = 0; i < F_STRISCE; i++) fstriscia_buf(i);
    if (!strato_libero()) return;                    /* 0.23: il blocco solo per copia e testo */
    __WritePixelArray(CyberGfxBase, fbuf, 0, 0, FW * 3, fwin->RPort, fwin->BorderLeft, fwin->BorderTop, FW, FH, RECTFMT_RGB);
    SetDrMd(fwin->RPort, JAM1);
    scrivi(BORDO + 12, (F_TESTA - 4 - fwin->RPort->TxHeight) / 2, P_AMBRA, "MIXER", 0);
    scrivi(BORDO + 80, (F_TESTA - 4 - fwin->RPort->TxHeight) / 2, P_GRIGIO, "volume degli slot del rack (100% = riga chiara)",
           FW - BORDO - 92);
    for (i = 0; i < F_STRISCE; i++) fstriscia_testo(i);
    fad_rid = 0; fad_rid_strisce = 0; fad_rid_vol = 0; fad_rid_muto = 0;
    UnlockLayerRom(fwin->WLayer);
}

/* solo una striscia: e' quello che succede trascinando */
static void ridisegna_striscia(int i)
{
    int x = f_sx(i);
    if (!fwin || !fbuf) return;
    su_fader();
    fzone_si = 0; fstriscia_buf(i); fzone_si = 1;    /* le zone non cambiano posto */
    if (!strato_libero()) { fad_rid_strisce |= 1UL << i; return; }
    __WritePixelArray(CyberGfxBase, fbuf, x, F_TESTA, FW * 3, fwin->RPort, fwin->BorderLeft + x, fwin->BorderTop + F_TESTA,
                      F_L - 2, F_ALTO, RECTFMT_RGB);
    SetDrMd(fwin->RPort, JAM1);
    fstriscia_testo(i);
    fad_rid_strisce &= ~(1UL << i);
    UnlockLayerRom(fwin->WLayer);
}

/* 0.26: solo i pezzi che cambiano col volume (fader + numero) e col MUTE (+ il tasto): MAI nome, "-" "+" se non serve.
 * Nel disegno si rifa' la striscia intera (memoria, nessun lampeggio), sullo schermo si copiano solo quei riquadri. */
static void ridisegna_striscia_pezzi(int i, int muto)
{
    struct Slot *s = &slot[i];
    int x = f_sx(i), on = s->stato == 2;
    char t[16];
    if (!fwin || !fbuf) return;
    su_fader();
    fzone_si = 0; fstriscia_buf(i); fzone_si = 1;
    if (!strato_libero()) { if (muto) fad_rid_muto |= 1UL << i; else fad_rid_vol |= 1UL << i; return; }
    fad_rid_vol &= ~(1UL << i);
    if (muto) fad_rid_muto &= ~(1UL << i);
    pezzo_copia(x, F_TY - F_MANO_H, F_L - 2, F_TL + 2 * F_MANO_H);      /* guida con la manopola */
    pezzo_copia(x + 4, F_VAL_Y, F_L - 10, 16);                          /* il numero */
    if (muto && on) pezzo_copia(x + 6, F_MUTO_Y, F_L - 14, 18);
    SetDrMd(fwin->RPort, JAM1);
    if (on) {
        sprintf(t, "%d%%", (int)s->vol);
        scrivi_centro(x + 4, F_VAL_Y, F_L - 10, 16, s->muto ? P_GRIGIO : P_AMBRA, t);
        if (muto) scrivi_centro(x + 6, F_MUTO_Y, F_L - 14, 18, s->muto ? P_AMBRA : P_BIANCO, "MUTE");
    }
    UnlockLayerRom(fwin->WLayer);
}

/* il rack (o il Mac) ha cambiato volume/MUTE: solo quei pezzi della sua striscia, se il MIXER e' aperto */
static void fader_segna_vol(int n)
{
    if (fwin && n >= 0 && n < F_STRISCE && n != fad_trascina) fad_rid_muto |= 1UL << n;   /* il colore segue il MUTE */
}

/* il rack (o il Mac) ha cambiato stato/nome di uno slot: la sua striscia, se il MIXER e' aperto */
static void fader_segna(int n)
{
    if (fwin && n >= 0 && n < F_STRISCE && n != fad_trascina) fad_rid_strisce |= 1UL << n;
}

static void fader_manda(int i)
{
    struct Slot *s = &slot[i];
    s->in_volo++;
    imposta(i, s->midi, s->arne, s->vol, s->muto);
    fad_t_mandato = millis();
    if (fad_attesa == i) fad_attesa = -1;
}

static void fader_nuovo_valore(int i, int v, int subito)
{
    struct Slot *s = &slot[i];
    if (v < 0) v = 0;
    if (v > 200) v = 200;
    if (s->vol == v && !subito) return;
    s->vol = (UBYTE)v;
    ridisegna_striscia_pezzi(i, 0);                  /* 0.26: solo fader e numero */
    if (subito || (ULONG)(millis() - fad_t_mandato) >= 40) fader_manda(i);
    else fad_attesa = i;                             /* parte al prossimo giro (mixer_tempo... fader_tempo) */
}

static int fader_in_attesa(void) { return fad_attesa >= 0; }

static void fader_tempo(void)
{
    int i;
    if (fad_attesa >= 0 && (ULONG)(millis() - fad_t_mandato) >= 40) fader_manda(fad_attesa);
    if (fwin && !fad_rid && fad_rid_strisce)
        for (i = 0; i < F_STRISCE; i++) if (fad_rid_strisce & (1UL << i)) ridisegna_striscia(i);
    if (fwin && !fad_rid && (fad_rid_vol | fad_rid_muto))
        for (i = 0; i < F_STRISCE; i++) {
            if (fad_rid_strisce & (1UL << i)) continue;          /* gia' rifatta intera */
            if (fad_rid_muto & (1UL << i)) ridisegna_striscia_pezzi(i, 1);
            else if (fad_rid_vol & (1UL << i)) ridisegna_striscia_pezzi(i, 0);
        }
}

static void chiudi_fader(void)
{
    if (fad_attesa >= 0) fader_manda(fad_attesa);
    if (fad_trascina >= 0) { ridisegna_pezzi(fad_trascina, PZ_VOL); fad_trascina = -1; }
    if (fwin) { fad_x = fwin->LeftEdge; fad_y = fwin->TopEdge; CloseWindow(fwin); fwin = NULL; }   /* si riapre li' */
}

static void apri_fader(void)
{
    struct Screen *scr;
    if (fwin) { WindowToFront(fwin); ActivateWindow(fwin); return; }
    if (!fbuf && !(fbuf = AllocVec(FW * FH * 3, MEMF_ANY))) { avvisa("Memoria insufficiente per il MIXER"); return; }
    if (!(scr = blocca_schermo())) return;
    fwin = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr,
        WA_Left, fad_x >= 0 ? fad_x : (win ? win->LeftEdge + 40 : 40), WA_Top, fad_y >= 0 ? fad_y : (win ? win->TopEdge + 60 : 60),
        WA_InnerWidth, FW, WA_InnerHeight, FH,
        WA_Title, (ULONG)"Amiga VST Rack - MIXER",
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
        WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_SmartRefresh, TRUE, WA_AutoAdjust, TRUE, WA_ReportMouse, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_REFRESHWINDOW | IDCMP_RAWKEY,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    fad_rid = 1;
    disegna_fader();
}

static int fzona_a(int x, int y)
{
    int i;
    for (i = 0; i < n_fzone; i++) {
        struct Zona *z = &fzona[i];
        if (x >= z->x && y >= z->y && x < z->x + z->w && y < z->y + z->h) return i;
    }
    return -1;
}

static void passo5(int i, int su, int grande)
{
    int v = vol_passo(slot[i].vol, su, grande);
    fader_nuovo_valore(i, v, 1);
    ridisegna_pezzi(i, PZ_VOL);
}

static void eventi_fader(void)
{
    struct IntuiMessage *im;
    int chiudi = 0;
    if (!fwin) return;
    while ((im = (struct IntuiMessage *)GetMsg(fwin->UserPort))) {
        ULONG cl = im->Class;
        UWORD code = im->Code;
        int x = im->MouseX - fwin->BorderLeft, y = im->MouseY - fwin->BorderTop, k;
        int grande = (im->Qualifier & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0;
        ReplyMsg((struct Message *)im);
        if (cl == IDCMP_CLOSEWINDOW) chiudi = 1;
        else if (cl == IDCMP_REFRESHWINDOW) { BeginRefresh(fwin); EndRefresh(fwin, TRUE); fad_rid = 1; }
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) {
            if ((k = fzona_a(x, y)) < 0) continue;
            {
                struct Zona *z = &fzona[k];
                struct Slot *s = &slot[z->n];
                if (s->stato != 2) continue;
                switch (z->azione) {
                case FZ_GUIDA: fad_trascina = z->n; fader_nuovo_valore(z->n, f_valore_da_y(y), 0); break;
                case FZ_MENO:  passo5(z->n, 0, grande); break;
                case FZ_PIU:   passo5(z->n, 1, grande); break;
                case FZ_MUTO:  s->muto = !s->muto; fader_manda(z->n); ridisegna_striscia_pezzi(z->n, 1); ridisegna_pezzi(z->n, PZ_MUTO); break;
                }
            }
        } else if (cl == IDCMP_MOUSEMOVE && fad_trascina >= 0) {
            fader_nuovo_valore(fad_trascina, f_valore_da_y(y), 0);
        } else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTUP && fad_trascina >= 0) {
            int n = fad_trascina;
            fad_trascina = -1;
            fader_nuovo_valore(n, slot[n].vol, 1);       /* il valore finale parte sempre */
            ridisegna_pezzi(n, PZ_VOL);
        } else if (cl == IDCMP_RAWKEY && (code == 0x7A || code == 0x7B) && fad_trascina < 0) {
            /* rotellina sopra una striscia: passi di 1, con Shift di 5 */
            int i = (x - BORDO - 4) / F_L;
            if (x >= BORDO + 4 && i >= 0 && i < F_STRISCE && slot[i].stato == 2) passo5(i, code == 0x7A, grande);
        }
    }
    if (chiudi) chiudi_fader();
}
