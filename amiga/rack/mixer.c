/* mixer.c - Amiga VST Rack, pannello MIXER (VSTRack 0.16, 07/12/2026) - SkIzZoLFs / LfsCrew
 *
 * Incluso da VSTRack.c (usa i suoi disegni, la rete e gli elenchi). Scelte dell'utente: 4 righe, fino a 3 effetti
 * in fila per riga. Ogni riga: INGRESSO (spento / TUTTI / canale Arne 4..15) -> effetto 1 -> 2 -> 3 -> USCITA (4..15),
 * VOL, MUTE, FX ON/OFF.
 *   FX ON : il canale d'ingresso passa dagli effetti ed esce sull'uscita; da solo non suona piu'.
 *   FX OFF: BYPASS (0.18): il suono pulito esce sulla stessa uscita della riga, gli effetti non lavorano.
 * (Prima c'era "Originale: zitto/suona": l'utente ha chiesto FX ON/OFF, piu' corto e piu' chiaro. Il suono pulito
 *  insieme a quello con l'effetto si ottiene con la manopola mix/dry-wet dell'effetto.)
 * La registrazione ha la sua finestra (registra.c): registra TUTTO quello che esce dal rack.
 * Tutto il lavoro audio lo fa il Bridge 0.9 sul Mac: qui si sceglie e si manda ("MIXR").
 * Gli effetti sono gli slot 16..27 del Bridge: si caricano, si aprono (GUI) e si tolgono come i plugin del rack.
 */

struct MixRiga { UBYTE ingresso, uscita, vol, muto, fx; };
/* 0.21 (utente 13/12/2026): le righe partono FX OFF. Accese di serie facevano lavorare gli effetti appena caricati
 * e gia' questo appesantiva; si accendono a mano quando servono. */
static struct MixRiga mix[RIGHE_MIX] = { {0, 13, 100, 0, 0}, {0, 12, 100, 0, 0}, {0, 11, 100, 0, 0}, {0, 10, 100, 0, 0} };

static struct Window *mwin = NULL;
static UBYTE *mbuf = NULL;
static int   mix_rid = 0;                /* il MIXER va ridisegnato tutto */
static LONG  mix_x = -1, mix_y = -1;     /* posizione della finestra (prefs MIXER_X/Y) */

/* misure larghe: col carattere dell'utente (~10 punti per lettera) le prime non bastavano (foto del 07/12/2026) */
#define MW        W
#define M_TESTA   28
#define M_RIGA    66
#define M_SPAZIO  4
#define MH        (M_TESTA + RIGHE_MIX * (M_RIGA + M_SPAZIO) + 4)
/* riga, prima linea */
#define MX_NUM    (BORDO + 7)
#define MX_LED    42
#define MX_IN     60
#define LV_IN     72
#define MX_OUT    186
#define LV_OUT    40
#define MX_VOL    300
#define LV_VOL    56
#define MX_MUTO   432
#define L_MUTO    56
#define MX_FX     496
#define L_FX      84
/* riga, seconda linea: i tre effetti */
#define MX_EFF    60
#define L_EFF     208
#define MY_EFF    42
#define L_GUI     38

enum { MZ_IN_M = 1, MZ_IN_P, MZ_OUT_M, MZ_OUT_P, MZ_VOL_M, MZ_VOL_P, MZ_MUTO, MZ_FX, MZ_EFF, MZ_GUI, MZ_TOGLI, MZ_IN_L, MZ_OUT_L };
static struct Zona mzona[RIGHE_MIX * 16];
static int n_mzone = 0, mzone_si = 1;

static void mzona_nuova(int x, int y, int w, int h, int azione, int n)
{
    if (mzone_si && n_mzone < (int)(sizeof(mzona) / sizeof(mzona[0]))) {
        struct Zona *z = &mzona[n_mzone++];
        z->x = x; z->y = y; z->w = w; z->h = h; z->azione = (UBYTE)azione; z->n = (UBYTE)n;
    }
}

static int bridge_col_mixer(void)        /* il Bridge collegato conosce il MIXER? (0.9 o piu' nuovo) */
{
    int a = 0, b = 0;
    if (sscanf(ver_bridge, "%d.%d", &a, &b) < 2) return 1;      /* versione non ancora arrivata: non si dice niente */
    return a > 0 || b >= 9;
}

static void su_mixer(void) { tela = mbuf; tela_w = MW; tela_h = MH; tela_win = mwin; }

static void mixer_di_serie(void)         /* progetto senza righe MIXR (fatto prima del MIXER): tutto spento */
{
    static const struct MixRiga serie[RIGHE_MIX] = { {0, 13, 100, 0, 0}, {0, 12, 100, 0, 0}, {0, 11, 100, 0, 0}, {0, 10, 100, 0, 0} };
    memcpy(mix, serie, sizeof(mix));
}

/* al Bridge: FX ON = l'originale non suona da solo ("zitto" = 1).
 * 0.18 (l'utente 08/12/2026: "effetto ON/OFF da' un bel LAG"): FX OFF faceva spegnere la riga, il suono tornava sul
 * suo canale Arne e il Bridge chiudeva un canale e ne apriva un altro (RackA1 da lanciare: fino a 5 s). Ora FX OFF =
 * BYPASS: il suono pulito esce sulla stessa uscita, nessun canale cambia, il cambio e' istantaneo.
 * [6] ingresso vero e [7] FX per il Bridge Swift; [1] come prima per i Bridge vecchi (che fanno ancora come prima). */
static void manda_mixr(int i)
{
    UBYTE d[8];
    d[0] = (UBYTE)i; d[1] = mix[i].fx ? mix[i].ingresso : 0; d[2] = mix[i].uscita; d[3] = mix[i].vol; d[4] = mix[i].muto; d[5] = 1;
    d[6] = mix[i].ingresso; d[7] = mix[i].fx;
    manda("MIXR", d, 8);
}

/* 0.19 (08/12/2026): INGRESSO e USCITA cambiano i canali Arne (un RackA1 si lancia o si ferma). Cliccando < > piu'
 * volte di fila si passava per ogni valore: un canale nuovo a ogni clic. Ora il valore si vede subito, ma si manda al
 * Bridge solo quando resta fermo 0,6 s. Volume, MUTE e FX si mandano subito (non toccano i canali). */
static ULONG mix_manda_a[RIGHE_MIX];     /* millis() in cui mandare la riga; 0 = niente in attesa */

static int mixer_in_attesa(void)
{
    int i;
    for (i = 0; i < RIGHE_MIX; i++) if (mix_manda_a[i]) return 1;
    return 0;
}

static void mixer_tempo(int subito)      /* subito = 1: chiusura del MIXER o del rack, si manda tutto quello in attesa */
{
    int i;
    for (i = 0; i < RIGHE_MIX; i++)
        if (mix_manda_a[i] && (subito || (LONG)(millis() - mix_manda_a[i]) >= 0)) { mix_manda_a[i] = 0; manda_mixr(i); }
}

static void manda_mixer_tutto(void)      /* al collegamento: il Bridge (forse riavviato) deve sapere le righe */
{
    int i;
    for (i = 0; i < RIGHE_MIX; i++) { mix_manda_a[i] = 0; manda_mixr(i); }
}

static void nome_ingresso(int v, char *t)
{
    if (!v) strcpy(t, "spento");
    else if (v == 255) strcpy(t, "TUTTI");
    else sprintf(t, "%d", v);
}

/* spento -> TUTTI -> 4 ... 15 -> spento (e al contrario) */
static int ingresso_dopo(int v, int su)
{
    if (su) return !v ? 255 : v == 255 ? 4 : v < 15 ? v + 1 : 0;
    return !v ? 15 : v == 255 ? 0 : v > 4 ? v - 1 : 255;
}

/* [<] valore [>] come nel rack, con larghezza del valore a scelta. zn = funzione delle zone (MIXER o REGISTRA) */
static void m_gruppo(int x, int y, int lv, int az_meno, int n, void (*zn)(int, int, int, int, int, int))
{
    tasto(x, y, 18, 18, 0);
    rett(x + 20, y, lv, 18, 0x101418); rilievo(x + 20, y, lv, 18, 0x050607, 0x50545A);
    tasto(x + 22 + lv, y, 18, 18, 0);
    zn(x, y, 18, 18, az_meno, n);
    zn(x + 22 + lv, y, 18, 18, az_meno + 1, n);
}

static void m_gruppo_testo(int x, int y, int lv, const char *nome, const char *val, int p_val, const char *meno, const char *piu)
{
    if (nome) scrivi(x + 20, y - 15, P_GRIGIO, nome, 0);
    scrivi_centro(x, y, 18, 18, P_BIANCO, meno);
    if (val) scrivi_centro(x + 20, y, lv, 18, p_val, val);         /* 0.26: NULL = solo nome e frecce */
    scrivi_centro(x + 22 + lv, y, 18, 18, P_BIANCO, piu);
}

static int riga_attiva(int i) { return mix[i].ingresso && mix[i].fx; }

static void mriga_buf(int i)
{
    struct MixRiga *r = &mix[i];
    int y = M_TESTA + i * (M_RIGA + M_SPAZIO), p, on = riga_attiva(i);
    ULONG led = !on ? 0x303236 : r->muto ? 0x806010 : 0x20C050;
    sfumato(BORDO + 2, y, MW - 2 * BORDO - 4, M_RIGA, on ? 0x45484E : 0x2A2C30, on ? 0x2B2D31 : 0x222326);
    rilievo(BORDO + 2, y, MW - 2 * BORDO - 4, M_RIGA, 0x5E6269, 0x141517);
    cerchio(MX_LED, y + 27, 5, led, on ? 0xFFFFFF : 0x505257);
    m_gruppo(MX_IN, y + 18, LV_IN, MZ_IN_M, i, mzona_nuova);
    m_gruppo(MX_OUT, y + 18, LV_OUT, MZ_OUT_M, i, mzona_nuova);
    mzona_nuova(MX_IN + 20, y + 18, LV_IN, 18, MZ_IN_L, i);       /* 0.20: clic sul valore = lista, una scelta sola */
    mzona_nuova(MX_OUT + 20, y + 18, LV_OUT, 18, MZ_OUT_L, i);
    m_gruppo(MX_VOL, y + 18, LV_VOL, MZ_VOL_M, i, mzona_nuova);
    tasto(MX_MUTO, y + 17, L_MUTO, 20, r->muto);      mzona_nuova(MX_MUTO, y + 17, L_MUTO, 20, MZ_MUTO, i);
    tasto(MX_FX, y + 17, L_FX, 20, r->fx);            mzona_nuova(MX_FX, y + 17, L_FX, 20, MZ_FX, i);
    for (p = 0; p < POSTI_MIX; p++) {
        int n = EFF_BASE + i * POSTI_MIX + p, x = MX_EFF + p * (L_EFF + 4), ye = y + MY_EFF;
        struct Slot *s = &slot[n];
        if (!s->stato) {
            tasto(x, ye, L_EFF, 20, 0);               mzona_nuova(x, ye, L_EFF, 20, MZ_EFF, n);
        } else {
            int ln = L_EFF - L_GUI - 26;
            rett(x, ye, ln, 20, 0x101418); rilievo(x, ye, ln, 20, 0x050607, 0x50545A);
            mzona_nuova(x, ye, ln, 20, MZ_EFF, n);                       /* clic sul nome = cambia effetto */
            if (s->stato == 2) { tasto(x + ln + 2, ye, L_GUI, 20, 0); mzona_nuova(x + ln + 2, ye, L_GUI, 20, MZ_GUI, n); }
            tasto(x + L_EFF - 22, ye, 22, 20, 0);     mzona_nuova(x + L_EFF - 22, ye, 22, 20, MZ_TOGLI, n);
        }
    }
}

static void mriga_testo(int i)
{
    struct MixRiga *r = &mix[i];
    int y = M_TESTA + i * (M_RIGA + M_SPAZIO), p, on = riga_attiva(i);
    int alto = tela_win->RPort->TxHeight;
    char t[80], v[16];
    sprintf(t, "%d", i + 1);
    scrivi(MX_NUM, y + 4, P_GRIGIO, t, 0);
    nome_ingresso(r->ingresso, v);
    m_gruppo_testo(MX_IN, y + 18, LV_IN, "INGRESSO", v, r->ingresso ? P_AMBRA : P_GRIGIO, "<", ">");
    sprintf(v, "%d", (int)r->uscita);
    m_gruppo_testo(MX_OUT, y + 18, LV_OUT, "USCITA", v, on ? P_AMBRA : P_GRIGIO, "<", ">");
    sprintf(v, "%d%%", (int)r->vol);
    m_gruppo_testo(MX_VOL, y + 18, LV_VOL, "VOL", v, P_AMBRA, "-", "+");
    scrivi_centro(MX_MUTO, y + 17, L_MUTO, 20, r->muto ? P_AMBRA : P_BIANCO, "MUTE");
    scrivi_centro(MX_FX, y + 17, L_FX, 20, r->fx ? P_VERDE : P_GRIGIO, r->fx ? "FX ON" : "FX OFF");
    for (p = 0; p < POSTI_MIX; p++) {
        int n = EFF_BASE + i * POSTI_MIX + p, x = MX_EFF + p * (L_EFF + 4), ye = y + MY_EFF;
        int ln = L_EFF - L_GUI - 26;
        struct Slot *s = &slot[n];
        if (!s->stato) {
            sprintf(t, "+ EFFETTO %d", p + 1);
            scrivi_centro(x, ye, L_EFF, 20, P_GRIGIO, t);
        } else {
            if (s->stato == 2)      scrivi(x + 4, ye + (20 - alto) / 2, P_BIANCO, s->nome, ln - 8);
            else if (s->stato == 1) scrivi(x + 4, ye + (20 - alto) / 2, P_AMBRA, "si carica...", ln - 8);
            else                    scrivi(x + 4, ye + (20 - alto) / 2, P_ROSSO, s->msg[0] ? s->msg : "errore", ln - 8);
            if (s->stato == 2) scrivi_centro(x + ln + 2, ye, L_GUI, 20, P_BIANCO, "GUI");
            scrivi_centro(x + L_EFF - 22, ye, 22, 20, P_BIANCO, "x");
        }
    }
}

static void disegna_mixer(void)
{
    int i;
    if (!mwin || !mbuf) return;
    su_mixer();
    if (!strato_prova())  return;                    /* schermo bloccato: si riprova al prossimo giro */
    n_mzone = 0;
    rett(0, 0, MW, MH, 0x1B1C1F);
    for (i = 0; i < 2; i++) {
        int x = i ? MW - BORDO : 0, j;
        sfumato(x, 0, BORDO, MH, 0x4A4D53, 0x34363B);
        rilievo(x, 0, BORDO, MH, 0x6A6E75, 0x202226);
        for (j = 0; j < RIGHE_MIX; j++) vite(x + BORDO / 2, M_TESTA + j * (M_RIGA + M_SPAZIO) + M_RIGA / 2);
    }
    sfumato(BORDO, 0, MW - 2 * BORDO, M_TESTA - 4, 0x34373C, 0x222327);
    rilievo(BORDO, 0, MW - 2 * BORDO, M_TESTA - 4, 0x575B62, 0x111214);
    for (i = 0; i < RIGHE_MIX; i++) mriga_buf(i);
    if (!strato_libero()) return;                    /* 0.23: il blocco solo per copia e testo */
    __WritePixelArray(CyberGfxBase, mbuf, 0, 0, MW * 3, mwin->RPort, mwin->BorderLeft, mwin->BorderTop, MW, MH, RECTFMT_RGB);
    SetDrMd(mwin->RPort, JAM1);
    scrivi(BORDO + 12, (M_TESTA - 4 - mwin->RPort->TxHeight) / 2, P_AMBRA, "FX", 0);
    scrivi(BORDO + 80, (M_TESTA - 4 - mwin->RPort->TxHeight) / 2, P_GRIGIO,
           coll == 2 && !bridge_col_mixer() ? "serve il Bridge 0.9 o piu' nuovo" :
           "ingresso -> effetto 1 -> 2 -> 3 -> uscita", MW - BORDO - 92);
    for (i = 0; i < RIGHE_MIX; i++) mriga_testo(i);
    mix_rid = 0;
    UnlockLayerRom(mwin->WLayer);
}

/* solo una riga (dopo un clic): il valore si vede subito */
static void ridisegna_mriga(int i)
{
    int y = M_TESTA + i * (M_RIGA + M_SPAZIO);
    if (!mwin || !mbuf) return;
    su_mixer();
    mzone_si = 0; mriga_buf(i); mzone_si = 1;
    if (!strato_libero()) { mix_rid = 1; return; }
    __WritePixelArray(CyberGfxBase, mbuf, BORDO + 2, y, MW * 3, mwin->RPort, mwin->BorderLeft + BORDO + 2, mwin->BorderTop + y,
                      MW - 2 * BORDO - 4, M_RIGA, RECTFMT_RGB);
    SetDrMd(mwin->RPort, JAM1);
    mriga_testo(i);
    UnlockLayerRom(mwin->WLayer);
}

/* 0.26: solo i pezzi che cambiano in una riga (stessa regola del rack). Se cambia "riga attiva" (INGRESSO o FX
 * accendono/spengono la riga: fondo, LED e colori diversi) si rifa' la riga intera, ed e' giusto cosi'. */
#define MP_IN   1
#define MP_OUT  2
#define MP_VOL  4
#define MP_MUTO 8                        /* tasto MUTE + LED */
#define MP_FX   16
static void ridisegna_mpezzi(int i, int quali)
{
    struct MixRiga *r = &mix[i];
    int y = M_TESTA + i * (M_RIGA + M_SPAZIO), on = riga_attiva(i);
    char v[16];
    if (!mwin || !mbuf || mix_rid) return;           /* il disegno intero arriva comunque */
    su_mixer();
    if (quali & MP_IN)  casella(MX_IN + 20, y + 18, LV_IN, 18);
    if (quali & MP_OUT) casella(MX_OUT + 20, y + 18, LV_OUT, 18);
    if (quali & MP_VOL) casella(MX_VOL + 20, y + 18, LV_VOL, 18);
    if (quali & MP_MUTO) {
        cerchio(MX_LED, y + 27, 5, !on ? 0x303236 : r->muto ? 0x806010 : 0x20C050, on ? 0xFFFFFF : 0x505257);
        tasto(MX_MUTO, y + 17, L_MUTO, 20, r->muto);
    }
    if (quali & MP_FX) tasto(MX_FX, y + 17, L_FX, 20, r->fx);
    if (!strato_libero()) { mix_rid = 1; return; }
    if (quali & MP_IN)  pezzo_copia(MX_IN + 20, y + 18, LV_IN, 18);
    if (quali & MP_OUT) pezzo_copia(MX_OUT + 20, y + 18, LV_OUT, 18);
    if (quali & MP_VOL) pezzo_copia(MX_VOL + 20, y + 18, LV_VOL, 18);
    if (quali & MP_MUTO) { pezzo_copia(MX_LED - 5, y + 22, 11, 11); pezzo_copia(MX_MUTO, y + 17, L_MUTO, 20); }
    if (quali & MP_FX)  pezzo_copia(MX_FX, y + 17, L_FX, 20);
    SetDrMd(mwin->RPort, JAM1);
    if (quali & MP_IN)  { nome_ingresso(r->ingresso, v); scrivi_centro(MX_IN + 20, y + 18, LV_IN, 18, r->ingresso ? P_AMBRA : P_GRIGIO, v); }
    if (quali & MP_OUT) { sprintf(v, "%d", (int)r->uscita); scrivi_centro(MX_OUT + 20, y + 18, LV_OUT, 18, on ? P_AMBRA : P_GRIGIO, v); }
    if (quali & MP_VOL) { sprintf(v, "%d%%", (int)r->vol); scrivi_centro(MX_VOL + 20, y + 18, LV_VOL, 18, P_AMBRA, v); }
    if (quali & MP_MUTO) scrivi_centro(MX_MUTO, y + 17, L_MUTO, 20, r->muto ? P_AMBRA : P_BIANCO, "MUTE");
    if (quali & MP_FX)  scrivi_centro(MX_FX, y + 17, L_FX, 20, r->fx ? P_VERDE : P_GRIGIO, r->fx ? "FX ON" : "FX OFF");
    UnlockLayerRom(mwin->WLayer);
}

static void chiudi_lista(void);
static void chiudi_mixer(void)
{
    chiudi_lista();
    mixer_tempo(1);
    if (mwin) { mix_x = mwin->LeftEdge; mix_y = mwin->TopEdge; CloseWindow(mwin); mwin = NULL; }   /* si riapre li' */
}

static void apri_mixer(void)
{
    struct Screen *scr;
    if (mwin) { WindowToFront(mwin); ActivateWindow(mwin); return; }
    if (!mbuf && !(mbuf = AllocVec(MW * MH * 3, MEMF_ANY))) { avvisa("Memoria insufficiente per FX"); return; }
    if (!(scr = blocca_schermo())) return;
    mwin = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)scr,
        WA_Left, mix_x >= 0 ? mix_x : (win ? win->LeftEdge + 20 : 20), WA_Top, mix_y >= 0 ? mix_y : (win ? win->TopEdge + 40 : 40),
        WA_InnerWidth, MW, WA_InnerHeight, MH,
        WA_Title, (ULONG)"Amiga VST Rack - FX",
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
        WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_SmartRefresh, TRUE, WA_AutoAdjust, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_MOUSEBUTTONS | IDCMP_REFRESHWINDOW,
        TAG_DONE);
    UnlockPubScreen(NULL, scr);
    mix_rid = 1;
    disegna_mixer();
}

/* ---- 0.20 LISTA per INGRESSO / USCITA (utente 09/12/2026: "o da menu a tendina o un modo per non farli soffocare"):
 * un clic sul valore apre l'elenco, un clic sulla voce sceglie: UN cambio solo, mandato subito. Le frecce < > restano
 * (mandano dopo 0,6 s fermi). Clic fuori dalla lista o Esc = niente. */
static struct Window *lwin = NULL;
static int lista_riga = -1, lista_usc = 0, lista_n = 0, lista_premuto = 0;
static UBYTE lista_val[16];
#define L_VOCE 16

static void chiudi_lista(void)
{
    if (lwin) { CloseWindow(lwin); lwin = NULL; }
    lista_riga = -1;
}

static void disegna_lista(void)
{
    struct RastPort *rp;
    int i, att, lw;
    char t[16];
    if (!lwin) return;
    rp = lwin->RPort; lw = lwin->Width;
    att = lista_usc ? mix[lista_riga].uscita : mix[lista_riga].ingresso;
    SetAPen(rp, penna[P_SCURO] >= 0 ? penna[P_SCURO] : 1); RectFill(rp, 0, 0, lw - 1, lwin->Height - 1);
    SetDrMd(rp, JAM1);
    for (i = 0; i < lista_n; i++) {
        if (lista_val[i] == att) { SetAPen(rp, penna[P_GRIGIO] >= 0 ? penna[P_GRIGIO] : 2); RectFill(rp, 2, 2 + i * L_VOCE, lw - 3, 1 + (i + 1) * L_VOCE); }
        if (lista_usc) sprintf(t, "%d", (int)lista_val[i]); else nome_ingresso(lista_val[i], t);
        SetAPen(rp, penna[lista_val[i] == att ? P_SCURO : P_BIANCO] >= 0 ? penna[lista_val[i] == att ? P_SCURO : P_BIANCO] : 1);
        Move(rp, 8, 2 + i * L_VOCE + (L_VOCE - rp->TxHeight) / 2 + rp->TxBaseline);
        Text(rp, (STRPTR)t, strlen(t));
    }
    SetAPen(rp, penna[P_AMBRA] >= 0 ? penna[P_AMBRA] : 1);
    Move(rp, 0, 0); Draw(rp, lw - 1, 0); Draw(rp, lw - 1, lwin->Height - 1); Draw(rp, 0, lwin->Height - 1); Draw(rp, 0, 0);
}

static void apri_lista(int riga, int usc, int x, int y)
{
    struct Screen *scr;
    int i, h, lw = 90;
    chiudi_lista();
    lista_riga = riga; lista_usc = usc; lista_n = 0; lista_premuto = 0;
    if (!usc) { lista_val[lista_n++] = 0; lista_val[lista_n++] = 255; }
    for (i = 4; i <= 15; i++) lista_val[lista_n++] = (UBYTE)i;
    h = lista_n * L_VOCE + 4;
    if (!(scr = blocca_schermo())) return;
    if (y + h > scr->Height) y = scr->Height - h;
    if (x + lw > scr->Width) x = scr->Width - lw;
    if (y < 0) y = 0;
    lwin = OpenWindowTags(NULL, WA_PubScreen, (ULONG)scr, WA_Left, x, WA_Top, y, WA_Width, lw, WA_Height, h,
        WA_Borderless, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_SmartRefresh, TRUE,
        WA_IDCMP, IDCMP_MOUSEBUTTONS | IDCMP_INACTIVEWINDOW | IDCMP_RAWKEY, TAG_DONE);
    UnlockPubScreen(NULL, scr);
    if (!lwin) { lista_riga = -1; return; }
    SetFont(lwin->RPort, mwin->RPort->Font);
    disegna_lista();
}

static void eventi_lista(void)
{
    struct IntuiMessage *im;
    int scelta = -2;                                  /* -2 niente, -1 chiudere senza scegliere, >=0 voce */
    if (!lwin) return;
    while ((im = (struct IntuiMessage *)GetMsg(lwin->UserPort))) {
        ULONG cl = im->Class;
        UWORD code = im->Code;
        int y = im->MouseY, x = im->MouseX;
        ReplyMsg((struct Message *)im);
        if (cl == IDCMP_INACTIVEWINDOW || (cl == IDCMP_RAWKEY && code == 0x45)) scelta = -1;
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN) lista_premuto = 1;
        /* il rilascio del clic che ha APERTO la lista arriva qui: non vale (senza pressione dentro la lista) */
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTUP && lista_premuto) {
            int i = (y - 2) / L_VOCE;
            scelta = (x >= 0 && x < lwin->Width && y >= 2 && i >= 0 && i < lista_n) ? i : -1;
        }
    }
    if (scelta >= 0 && lista_riga >= 0) {
        struct MixRiga *r = &mix[lista_riga];
        int n = lista_riga, on = riga_attiva(n);
        if (lista_usc) r->uscita = lista_val[scelta]; else r->ingresso = lista_val[scelta];
        mix_manda_a[n] = 0; manda_mixr(n);            /* una scelta = un cambio, subito */
        chiudi_lista();
        if (on != riga_attiva(n)) ridisegna_mriga(n); else ridisegna_mpezzi(n, lista_usc ? MP_OUT : MP_IN);   /* 0.26 */
    } else if (scelta == -1) chiudi_lista();
}

static void clic_mixer(int x, int y, int grande)
{
    int i, on, q = 0;
    for (i = 0; i < n_mzone; i++) {
        struct Zona *z = &mzona[i];
        struct MixRiga *r;
        if (x < z->x || y < z->y || x >= z->x + z->w || y >= z->y + z->h) continue;
        switch (z->azione) {
        case MZ_EFF:   apri_elenco(z->n); return;
        case MZ_GUI:   apri_gui(z->n); return;
        case MZ_TOGLI: togli(z->n); return;
        case MZ_IN_L:  apri_lista(z->n, 0, mwin->LeftEdge + mwin->BorderLeft + z->x, mwin->TopEdge + mwin->BorderTop + z->y + z->h); return;
        case MZ_OUT_L: apri_lista(z->n, 1, mwin->LeftEdge + mwin->BorderLeft + z->x, mwin->TopEdge + mwin->BorderTop + z->y + z->h); return;
        }
        if (z->n >= RIGHE_MIX) return;
        r = &mix[z->n];
        on = riga_attiva(z->n);
        switch (z->azione) {
        case MZ_IN_M:  r->ingresso = (UBYTE)ingresso_dopo(r->ingresso, 0); q = MP_IN; break;
        case MZ_IN_P:  r->ingresso = (UBYTE)ingresso_dopo(r->ingresso, 1); q = MP_IN; break;
        case MZ_OUT_M: r->uscita = r->uscita > 4 ? r->uscita - 1 : 15; q = MP_OUT; break;
        case MZ_OUT_P: r->uscita = r->uscita < 15 ? r->uscita + 1 : 4; q = MP_OUT; break;
        case MZ_VOL_M: r->vol = (UBYTE)vol_passo(r->vol, 0, grande); q = MP_VOL; break;   /* 0.26: di 1, Shift di 5 */
        case MZ_VOL_P: r->vol = (UBYTE)vol_passo(r->vol, 1, grande); q = MP_VOL; break;
        case MZ_MUTO:  r->muto = !r->muto; q = MP_MUTO; break;
        case MZ_FX:    r->fx = !r->fx; q = MP_FX; break;
        default: return;
        }
        if (z->azione == MZ_IN_M || z->azione == MZ_IN_P || z->azione == MZ_OUT_M || z->azione == MZ_OUT_P)
            mix_manda_a[z->n] = (millis() + 600) | 1;
        else { mix_manda_a[z->n] = 0; manda_mixr(z->n); }
        if (on != riga_attiva(z->n)) ridisegna_mriga(z->n);     /* riga accesa/spenta: cambia tutta */
        else ridisegna_mpezzi(z->n, q);                       /* 0.26: altrimenti solo il pezzo */
        return;
    }
}

static void eventi_mixer(void)
{
    struct IntuiMessage *im;
    int chiudi = 0;
    if (!mwin) return;
    while ((im = (struct IntuiMessage *)GetMsg(mwin->UserPort))) {
        ULONG cl = im->Class;
        UWORD code = im->Code;
        int x = im->MouseX - mwin->BorderLeft, y = im->MouseY - mwin->BorderTop;
        UWORD im_qual = im->Qualifier;
        ReplyMsg((struct Message *)im);
        if (cl == IDCMP_CLOSEWINDOW) chiudi = 1;
        else if (cl == IDCMP_MOUSEBUTTONS && code == SELECTDOWN)
            clic_mixer(x, y, (im_qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)) != 0);
        else if (cl == IDCMP_REFRESHWINDOW) { BeginRefresh(mwin); EndRefresh(mwin, TRUE); mix_rid = 1; }
    }
    if (chiudi) chiudi_mixer();
}

/* progetto: le righe del MIXER in rack.txt ("MIXR riga ingresso uscita volume muto fx") */
static void mixer_salva(BPTR h)
{
    char t[80];
    int i;
    for (i = 0; i < RIGHE_MIX; i++) {
        sprintf(t, "MIXR %d %d %d %d %d %d\n", i + 1, (int)mix[i].ingresso, (int)mix[i].uscita, (int)mix[i].vol,
                (int)mix[i].muto, (int)mix[i].fx);
        FPuts(h, t);
    }
}

static int mixer_riga_progetto(const char *linea)          /* 1 = era una riga MIXR */
{
    int n, in, out, vo, mu, fx;
    if (strncmp(linea, "MIXR ", 5)) return 0;
    if (sscanf(linea + 5, "%d %d %d %d %d %d", &n, &in, &out, &vo, &mu, &fx) == 6 && n >= 1 && n <= RIGHE_MIX) {
        struct MixRiga *r = &mix[n - 1];
        r->ingresso = (UBYTE)(in == 255 || (in >= 4 && in <= 15) ? in : 0);
        r->uscita = (UBYTE)(out >= 4 && out <= 15 ? out : 13);
        r->vol = (UBYTE)(vo < 0 ? 0 : vo > 200 ? 200 : vo);
        r->muto = (UBYTE)(mu != 0); r->fx = (UBYTE)(fx != 0);
    }
    return 1;
}
