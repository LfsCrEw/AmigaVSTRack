#!/usr/bin/env python3
"""servizio.py - Amiga VST Rack, il Bridge come SERVIZIO (06/12/2026) - SkIzZoLFs / LfsCrew

Parte una volta sul Mac (con AudioGridderServer acceso) e aspetta gli ordini dell'Amiga (programma VSTRack).
Ogni SLOT del rack = un plugin caricato in AudioGridder, con:
  - il suo canale MIDI (0 = tutti, 1-16): le note arrivano dall'Amiga via CAMD udp e vanno solo agli slot di quel canale;
  - il suo canale ARNE (scelto dall'utente): gli slot con lo STESSO canale Arne si mescolano qui sul Mac in un solo suono;
    canali diversi = suoni separati. Ogni canale Arne costa ~190 KB/s di rete (16 bit stereo a 47931 Hz).
    Sull'Amiga per ogni canale Arne gira un RackA1 PORTA=9100+canale CANALE=canale (lo lancia VSTRack).
  - volume e muto.

PROTOCOLLO DI REGIA (TCP 9003, il Mac ascolta, big endian). Come la finestra: etichetta 4 byte + lunghezza u32 + dati;
chi riceve un'etichetta che non conosce la SALTA (cosi' si aggiungono messaggi senza rompere niente). Testi in UTF-8.
  Amiga -> Mac
    "ELEN"  niente                        voglio l'elenco degli strumenti
    "CARI"  u8 slot, u8 midi, u8 arne, u8 volume, id del plugin (testo)     carica un plugin nello slot
    "TOGL"  u8 slot                       togli il plugin dallo slot
    "IMPO"  u8 slot, u8 midi, u8 arne, u8 volume, u8 muto                   cambia le impostazioni dello slot
    "GUI "  u8 slot                       apri la finestra del plugin (su RackFinestra, porta 9002)
    "STAT"  niente                        mandami lo stato di tutti gli slot
  Mac -> Amiga
    "PLUG"  u16 indice, u8 formato (0 VST3, 1 VST, 2 AU, 3 altro), u8 0, id \0 nome \0 marca
    "PFIN"  u16 quanti                    fine dell'elenco
    "SLOT"  u8 slot, u8 stato (0 vuoto, 1 si carica, 2 pronto, 3 errore), u8 midi, u8 arne, u8 volume, u8 muto,
            u16 latenza (campioni), nome \0 marca \0 formato \0 messaggio
    "SERV"  u8 audiogridder (0 spento, 1 acceso), versione del Bridge \0 versione di AGS     ogni 2 s: per i due LED
            (LED Bridge verde = arriva SERV da meno di 5 s; LED AGS verde = AudioGridderServer acceso)
L'elenco "PLUG" arriva gia' in ordine: AU, VST, VST3 (solo quelli che ci sono), dentro per marca e poi per nome.

MIXER (Bridge 0.9, 07/12/2026): 4 righe, ognuna con fino a 3 effetti in fila.
  Gli effetti sono gli slot 16..27 (16 + riga*3 + posto): CARI/TOGL/GUI /LEGG/SCRI/SLOT come gli strumenti
  (midi e arne non contano). VSTRack fino alla 0.15 scarta gli slot >= 16, quindi niente si rompe.
  Amiga -> Mac
    "MIXR"  u8 riga, u8 ingresso (0 spento, 4..15 canale Arne, 255 TUTTI), u8 uscita (4..15), u8 volume (0-200),
            u8 muto, u8 zitto (1 = l'originale non suona piu' da solo)
    "REGI"  u8 azione (0 ferma, 1 registra), u8 formato (0 WAV, 1 AIFF), u8 dove (0 Mac, 1 Amiga), cartella (testo:
            sul Mac un percorso del Mac o vuoto = Musica/AmigaVSTRack; sull'Amiga "Volume:cartella")
    "CMAC"  niente: il Mac apre "scegli una cartella" sul suo schermo
    "ELEF"  niente: voglio l'elenco degli effetti
  Mac -> Amiga
    "EFFE"/"EFIN"  elenco degli EFFETTI, come PLUG/PFIN, solo quando l'Amiga lo chiede con "ELEF"
            (sul Mac dell'utente sono ~3700: non si mandano a ogni avvio)
    "CANA"  u16: canali Arne che il Mac sta mandando (bit n = canale n): VSTRack 0.16 lancia i RackA1 di questi
    "REGS"  u8 stato (0 fermo, 1 registra, 2 errore, 3 copia sull'Amiga), u32 secondi, testo (nome del file o errore)
    "CMAC"  percorso scelto sul Mac (vuoto = annullato)
  L'ingresso di una riga e' sempre il suono SECCO degli strumenti di quel canale (o di tutti): due righe sullo stesso
  canale sono due catene in parallelo. Le righe escono sul loro canale, sommate al resto.
volume: 0-200 (100 = come esce dal plugin). Slot: 0-15.
"""
import argparse, collections, os, socket, struct, subprocess, sys, threading, time
import numpy as np
from ag import AG
from registra import Registratore

ap = argparse.ArgumentParser(description="Amiga VST Rack: servizio sul Mac, comandato dall'Amiga")
ap.add_argument("--server", default="127.0.0.1", help="AudioGridderServer")
ap.add_argument("--porta-regia", type=int, default=9003)
ap.add_argument("--porta-finestra", type=int, default=9002)
ap.add_argument("--banda-finestra", type=int, default=700)
ap.add_argument("--obiettivo", type=int, default=8)
ap.add_argument("--amiga", default="", help="per le prove dal Mac: indirizzo dell'Amiga (se no: chi si collega)")
ap.add_argument("--porta-seriale", default="", help="cavo FTDI della V4 (vuoto: il primo /dev/cu.usbserial-*)")
ap.add_argument("--base-suono", type=int, default=9100, help="porta UDP del RackA1 = base + canale Arne")
a = ap.parse_args()

VERSIONE = "0.11"                      # versione del Bridge (mostrata nel rack accanto al suo LED)
FREQ, BLOCCO = 3546895 / 74, 256
SLOT_MAX = 16                          # strumenti: slot 0..15
EFF_BASE, RIGHE, POSTI = 16, 4, 3      # MIXER: effetti negli slot 16..27 (16 + riga*3 + posto)
TOT = EFF_BASE + RIGHE * POSTI
CODA_MAX = 16                          # blocchi al massimo in attesa per un canale (se il suo RackA1 non prende)
FORMATI = {"vst3": 0, "vst": 1, "audiounit": 2}


def campo(p, *nomi):
    for n in nomi:
        if isinstance(p, dict) and n in p:
            return p[n]
    return None


def e_strumento(p):
    v = campo(p, "isInstrument", "instrument")
    if v is not None:
        return bool(v)
    cat = str(campo(p, "category", "type") or "").lower()
    return "instrument" in cat or "synth" in cat


def messaggio(tag, dati=b""):
    return tag + struct.pack(">I", len(dati)) + dati


def testo(*parti):
    return b"\0".join(str(p or "").encode("utf-8", "replace") for p in parti)


class Slot:
    def __init__(self, n):
        self.n = n
        self.stato = 0                  # 0 vuoto, 1 si carica, 2 pronto, 3 errore
        self.midi, self.arne, self.volume, self.muto = 0, 14, 100, 0
        self.nome = self.marca = self.formato = self.msg = ""
        self.latenza = 0
        self.ag = None
        self.note = []                  # MIDI in attesa per questo slot
        self.lock = threading.Lock()
        self.fin = None                 # FinestraAmiga se la sua finestra e' aperta sull'Amiga
        self.giro = 0                   # cresce a ogni carica/togli: un caricamento vecchio non deve vincere
        self.pid = ""                   # id del plugin (va nel progetto salvato sull'Amiga)
        self.arriva = bytearray()       # stato del plugin che arriva dall'Amiga a pezzi ("SCRI")
        self.da_dare = None             # stato completo da dare al plugin appena e' pronto

    def immagine(self, *x):             # dal filo dello schermo di AudioGridder
        f = self.fin
        if f:
            f.nuova_immagine(*x)

    def prendi_note(self, inizio, anticipo, freq):
        """Note per il blocco che comincia all'istante di flusso 'inizio' (secondi). Ogni nota ha l'ora d'arrivo t:
        deve suonare a t + anticipo (ritardo FISSO), quindi va nel campione giusto di questo blocco o aspetta il suo.
        Prima andavano tutte all'inizio del prossimo blocco preparato: ritardo che ballava (utente 07/12/2026)."""
        out, resta = [], []
        with self.lock:
            for t, m in self.note:
                off = int(round((t + anticipo - inizio) * freq))
                if off >= BLOCCO and off < freq:             # (piu' di 1 s avanti = orologio strano: subito)
                    resta.append((t, m))
                else:
                    out.append((max(0, min(BLOCCO - 1, off)), m))
            self.note = resta
        return out


class Gruppo(threading.Thread):
    """Un canale Arne: mescola i suoi slot e li manda al RackA1 di quel canale, al ritmo dei suoi FILL."""

    def __init__(self, servizio, arne):
        super().__init__(daemon=True)
        self.sv, self.arne = servizio, arne
        self.dest = (servizio.ip, a.base_suono + arne)
        self.u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.u.bind(("", 0)); self.u.settimeout(0.2)
        self.seq = 0xFFFF
        self.fine = threading.Event()
        self.st = {"blocchi": 0, "coda": 0, "buchi": 0, "picco": 0, "ag_max": 0.0}
        self._buchi_base = None

    def _blocco(self, zitto=False):
        x = None if zitto else self.sv.motore.prendi(self.arne)
        if x is None:
            x = np.zeros((BLOCCO, 2), dtype=np.float32)
        st = np.clip(x * 32767.0, -32768, 32767).astype(">i2")
        self.st["picco"] = max(self.st["picco"], int(np.abs(st.astype(np.int32)).max()))
        return st

    def manda(self, n, zitto=False):
        for _ in range(n):
            t = time.perf_counter()
            st = self._blocco(zitto)
            self.st["ag_max"] = max(self.st["ag_max"], time.perf_counter() - t)
            self.seq = (self.seq + 1) & 0xFFFF
            try:
                self.u.sendto(b"ARNE" + struct.pack(">HH", self.seq, BLOCCO) + st.tobytes(), self.dest)
            except OSError:          # l'Amiga si sta riavviando ("Host is down"): il filo dell'audio NON deve morire
                pass
            self.st["blocchi"] += 1

    def run(self):
        # la riserva iniziale e' silenzio: se la chiedessimo al motore, gli altri canali si troverebbero con
        # 'obiettivo' blocchi in piu' in coda e suonerebbero in ritardo rispetto a questo
        self.manda(a.obiettivo, zitto=True)
        ultimo_fill = time.monotonic()
        while not self.fine.is_set():
            try:
                p, _ = self.u.recvfrom(64)
            except socket.timeout:
                p = None
            except OSError:              # RackA1 non c'e' (porta chiusa): si riprova
                p = None
            ora = time.monotonic()
            if p and len(p) >= 16 and p[:4] == b"FILL":
                ultimo, coda, buchi_tot, _suonati = struct.unpack(">HHII", p[4:16])
                if self._buchi_base is not None and buchi_tot < self._buchi_base:
                    self._buchi_base = None          # RackA1 ripartito sull'Amiga: si ricomincia a contare
                if self._buchi_base is None and coda >= a.obiettivo - 2:
                    self._buchi_base = buchi_tot
                if self._buchi_base is not None:
                    self.st["buchi"] = buchi_tot - self._buchi_base
                self.st["coda"] = coda
                ultimo_fill = ora
                in_volo = (self.seq - ultimo) & 0xFFFF
                if in_volo > 1000:
                    in_volo = 0
                serve = a.obiettivo - coda - in_volo
                if serve > 0:
                    self.manda(serve)
            elif ora - ultimo_fill > 1.0:      # RackA1 zitto (non ancora acceso?): si riparte piano
                self.manda(a.obiettivo, zitto=True); ultimo_fill = ora
        self.u.close()


class Riga:
    """Una riga del MIXER: ingresso (0 spento, 4..15, 255 TUTTI) -> effetti 1-2-3 in fila -> uscita."""
    def __init__(self):
        self.ingresso, self.uscita, self.volume, self.muto, self.zitto = 0, 13, 100, 0, 1


class Motore:
    """Fa un blocco alla volta per TUTTI: strumenti, righe del MIXER, uscite. Ogni canale Arne (Gruppo) prende i suoi
    blocchi da una coda; quando la sua e' vuota il motore ne fa uno nuovo per tutti. Le richieste ad AudioGridder
    partono tutte insieme e poi si leggono le risposte: i plugin lavorano in parallelo."""

    def __init__(self, sv):
        self.sv = sv
        self.lock = threading.Lock()
        self.code = {}                   # canale (0 = AHI) -> deque di blocchi (BLOCCO, 2) float32
        self.zero = np.zeros((BLOCCO, 2), dtype=np.float32)
        self.pos = 0                     # campioni preparati finora (orologio del flusso)
        self.anticipo = None             # quanto il flusso e' avanti sull'orologio del Mac: il massimo recente

    def _orologio(self, freq):
        """Inizio del blocco nuovo (secondi di flusso) e anticipo da dare alle note. L'anticipo segue il MASSIMO recente
        (cala piano, 2 ms al secondo): una nota non trova mai il suo blocco gia' preparato. Dopo una pausa lunga
        (niente da preparare) si riallinea subito."""
        inizio = self.pos / freq
        avanti = inizio - time.monotonic()
        if self.anticipo is None or avanti > self.anticipo or avanti < self.anticipo - 0.25:
            self.anticipo = avanti
        else:
            self.anticipo -= 0.002 * BLOCCO / freq
        self.pos += BLOCCO
        return inizio, self.anticipo

    def prendi(self, canale):
        with self.lock:
            q = self.code.get(canale)
            if not q:
                self._rendi()
                q = self.code.get(canale)
            return q.popleft() if q else None

    def _giro(self, lavori):
        """lavori: [(slot, ag, midi, audio (BLOCCO, 2) o None)] -> {slot: (BLOCCO, 2) float32 o None}"""
        mandati, ris = [], {}
        for s, ag, midi, x in lavori:
            try:
                ag.manda_richiesta(midi, None if x is None else np.ascontiguousarray(x.T, dtype="<f4").tobytes())
                mandati.append((s, ag))
            except Exception as e:
                if s.ag is ag:                   # se nel frattempo e' stato tolto, l'errore non e' suo
                    self.sv.errore_slot(s, f"AudioGridder: {e}")
        for s, ag in mandati:
            try:
                ch, ns, pcm, _lat = ag.leggi_risposta_audio()
            except Exception as e:
                if s.ag is ag:
                    self.sv.errore_slot(s, f"AudioGridder: {e}")
                continue
            if ch < 1 or ns != BLOCCO:
                ris[s.n] = None
                continue
            y = np.frombuffer(pcm, dtype="<f4").reshape(ch, ns)
            ris[s.n] = (np.vstack((y, y)) if ch == 1 else y[:2]).T
        return ris

    def _rendi(self):
        sv = self.sv
        with sv.lock:
            strum = [(s, s.ag, s.arne, s.volume, s.muto) for s in sv.slot[:SLOT_MAX] if s.stato == 2 and s.ag]
            eff = {s.n: (s, s.ag) for s in sv.slot[EFF_BASE:] if s.stato == 2 and s.ag}
            righe = [(i, r.ingresso, r.uscita, r.volume, r.muto, r.zitto) for i, r in enumerate(sv.righe)]
            canali = list(sv.gruppi)
            ahi = sv.uscita
        # 1) strumenti: suono secco per canale Arne (le note al loro campione: ritardo fisso, non ballerino)
        freq = sv.frequenza()
        inizio, anticipo = self._orologio(freq)
        r = self._giro([(s, ag, s.prendi_note(inizio, anticipo, freq), None) for s, ag, *_ in strum])
        secco = {}
        for s, _ag, arne, vol, muto in strum:
            x = r.get(s.n)
            if x is None or muto:
                continue
            y = x * (vol / 100.0)
            secco[arne] = secco[arne] + y if arne in secco else y
        # 2) righe del MIXER: ingresso secco -> effetti in fila (un posto alla volta, tutte le righe insieme)
        buf, zitti = {}, set()
        for i, ing, _usc, _vol, _muto, zitto in righe:
            if not ing:
                continue
            if ing == 255:
                buf[i] = sum(secco.values()) if secco else self.zero.copy()
            else:
                buf[i] = secco.get(ing, self.zero).copy()
            if zitto:
                zitti |= set(secco) if ing == 255 else {ing}
        for p in range(POSTI):
            lavori = []
            for i in buf:
                e = eff.get(EFF_BASE + i * POSTI + p)
                if e:
                    lavori.append((e[0], e[1], (), buf[i]))
            if lavori:
                rr = self._giro(lavori)
                for s, *_ in lavori:
                    y = rr.get(s.n)
                    if y is not None:
                        buf[(s.n - EFF_BASE) // POSTI] = y
        # 3) uscite: il secco che non e' zitto + le righe sul loro canale
        out = {c: x for c, x in secco.items() if c not in zitti}
        for i, _ing, usc, vol, muto, _z in righe:
            if i in buf and not muto:
                y = buf[i] * (vol / 100.0)
                out[usc] = out[usc] + y if usc in out else y
        if ahi:
            tot = sum(out.values()) if out else self.zero
            mix = {0: tot}
        else:
            mix = out
            tot = sum(out[c] for c in canali if c in out) if any(c in out for c in canali) else self.zero
        for c in canali:
            q = self.code.get(c)
            if q is None:
                q = self.code[c] = collections.deque()
            q.append(mix.get(c, self.zero))
            while len(q) > CODA_MAX:
                q.popleft()
        for c in list(self.code):
            if c not in canali:
                del self.code[c]
        sv.reg.metti(tot)                        # registrazione: tutto quello che esce (se e' accesa)


class Servizio:
    def __init__(self):
        self.ip = None                   # l'Amiga: si sa quando si collega alla regia
        self.slot = [Slot(i) for i in range(TOT)]                # 0..15 strumenti, 16..27 effetti del MIXER
        self.righe = [Riga() for _ in range(RIGHE)]
        self.motore = Motore(self)
        self.reg = Registratore(self.avviso, self._stato_reg)
        self._cana = -1                  # ultima maschera "CANA" mandata all'Amiga
        self._lock_stato = threading.Lock()
        try:                                     # diario delle note: si riscrive a ogni avvio del Bridge
            self.diario = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "diario_note.txt"), "w",
                               buffering=1 << 16)
        except OSError:
            self.diario = None
        self.elenco_eff = []
        self.gruppi = {}                 # canale Arne -> Gruppo
        self.lock = threading.RLock()
        self.c = None                    # collegamento di regia con l'Amiga
        self._lock_invio = threading.Lock()
        self.camd = None
        self.seriale = None              # MIDI dal cavo FTDI (OctaMED e i programmi che usano la porta seriale)
        self._seriale_giro = 0
        self.elenco = []                 # strumenti (dict di AudioGridder), dall'ultima "ELEN"
        self.fin_slot = None             # lo slot che ha la finestra aperta sull'Amiga
        self.uscita = 0                  # 0 = canali Arne (un RackA1 per canale), 1 = AHI (un RackAHI, tutti gli slot insieme)
        self.freq_ahi = 48000
        self._led = 0                    # slot che hanno ricevuto MIDI dall'ultimo "LEDM" (un bit per slot)
        threading.Thread(target=self._lampeggia, daemon=True).start()

    # ---------- invio all'Amiga ----------
    def invia(self, tag, dati=b""):
        c = self.c
        if c is None:
            return
        try:
            with self._lock_invio:
                c.sendall(messaggio(tag, dati))
        except OSError:
            pass

    def manda_slot(self, s):
        self.invia(b"SLOT", struct.pack(">BBBBBBH", s.n, s.stato, s.midi, s.arne, min(255, s.volume), s.muto,
                                        min(65535, s.latenza)) + testo(s.nome, s.marca, s.formato, s.msg, s.pid))

    # ---------- slot e gruppi ----------
    def frequenza(self):
        return float(self.freq_ahi) if self.uscita else FREQ

    def canali_usati(self):
        """Canali Arne che suonano: quelli degli strumenti pronti (tolti quelli zittiti da una riga del MIXER)
        piu' le uscite delle righe accese."""
        with self.lock:
            strum = {s.arne for s in self.slot[:SLOT_MAX] if s.stato == 2}
            if not strum:
                return set()
            zitti, uscite = set(), set()
            for r in self.righe:
                if not r.ingresso:
                    continue
                uscite.add(r.uscita)
                if r.zitto:
                    zitti |= strum if r.ingresso == 255 else {r.ingresso}
            return (strum - zitti) | uscite

    def rifai_gruppi(self):
        """Un Gruppo per ogni canale Arne che suona; quelli vuoti si fermano. All'Amiga si dice quali ("CANA")."""
        usati_arne = self.canali_usati()
        with self.lock:
            usati = usati_arne
            if self.uscita:
                usati = {0} if usati else set()
            for arne in list(self.gruppi):
                if arne not in usati:
                    self.gruppi.pop(arne).fine.set()
            for arne in usati:
                if arne not in self.gruppi and self.ip:
                    g = Gruppo(self, arne); self.gruppi[arne] = g; g.start()
                    print(f"canale Arne {arne}: suono verso {g.dest[0]}:{g.dest[1]}", flush=True)
        m = 0
        for c in usati_arne:
            m |= 1 << c
        if m != self._cana and self.c is not None:
            self._cana = m
            self.invia(b"CANA", struct.pack(">H", m))

    def errore_slot(self, s, msg):
        print(f"slot {s.n}: {msg}", flush=True)
        with self.lock:
            s.stato, s.msg = 3, msg[:100]
        self.rifai_gruppi()
        self.manda_slot(s)

    # ---------- comandi ----------
    def cmd_elenco(self, effetti=False):
        # AudioGridder da' l'elenco dei plugin ADATTI al collegamento: senza canali d'ingresso solo gli strumenti
        # (e ~30 effetti che non hanno ingressi). Per gli effetti ci si collega con 2 ingressi (provato 07/12/2026).
        ag = AG(host=a.server, frequenza=FREQ, blocco=BLOCCO, canali_in=2 if effetti else 0)
        ag.collega()
        pl = ag.lista_plugin()
        ag.chiudi()
        if isinstance(pl, dict):
            pl = campo(pl, "plugins", "list") or list(pl.values())
        strum = [p for p in pl if e_strumento(p)]
        eff = [p for p in pl if not e_strumento(p)]
        # ordine per il rack (richiesta dell'utente 06/12/2026): sezioni AU, VST, VST3; dentro per marca, poi per nome
        sezione = {"audiounit": 0, "vst": 1, "vst3": 2}
        ordine = lambda p: (sezione.get(str(campo(p, "type", "format")).lower(), 3),
                            str(campo(p, "company", "manufacturer") or "").lower(), str(campo(p, "name")).lower())
        strum.sort(key=ordine)
        eff.sort(key=ordine)
        if effetti:
            self.elenco_eff = eff
        else:
            self.elenco = strum
        for tag, fine, lista in ((b"EFFE", b"EFIN", eff),) if effetti else ((b"PLUG", b"PFIN", strum),):
            for i, p in enumerate(lista):
                f = FORMATI.get(str(campo(p, "type", "format")).lower(), 3)
                self.invia(tag, struct.pack(">HBB", i, f, 0)
                           + testo(campo(p, "id"), campo(p, "name"), campo(p, "company", "manufacturer")))
            self.invia(fine, struct.pack(">H", len(lista)))
        print(f"elenco: {len(eff)} effetti mandati all'Amiga" if effetti else
              f"elenco: {len(strum)} strumenti mandati all'Amiga", flush=True)

    def cmd_carica(self, n, midi, arne, volume, pid):
        s = self.slot[n]
        if s.stato in (1, 2):
            self.cmd_togli(n)
        p = next((q for q in self.elenco + self.elenco_eff if str(campo(q, "id")) == pid), None)
        with self.lock:
            s.stato, s.midi, s.arne, s.volume, s.muto = 1, midi, arne, volume, 0
            s.nome = str(campo(p, "name") or pid); s.marca = str(campo(p, "company", "manufacturer") or "")
            s.formato = str(campo(p, "type", "format") or ""); s.msg = "si carica..."
            s.giro += 1; giro = s.giro
            s.pid, s.arriva, s.da_dare = pid, bytearray(), None
        self.manda_slot(s)
        threading.Thread(target=self._carica, args=(s, pid, giro), daemon=True).start()

    def _carica(self, s, pid, giro):
        try:
            ag = AG(host=a.server, frequenza=self.frequenza(), blocco=BLOCCO, su_immagine=s.immagine,
                    canali_in=2 if s.n >= EFF_BASE else 0)            # gli effetti del MIXER ricevono l'audio
            ag.collega()
            ag.lista_plugin()                  # AudioGridder manda sempre prima l'elenco: va letto
            ris, _ = ag.carica_plugin(pid, attesa=240)          # Native Instruments ci mette anche minuti
            ag.misura_posinfo()
            with self.lock:
                if s.stato != 1 or s.giro != giro:               # tolto o ricaricato mentre si caricava
                    ag.chiudi(); return
                s.ag = ag
                s.latenza = int(campo(ris, "latency") or 0) if isinstance(ris, dict) else 0
                s.stato, s.msg = 2, ""
            if s.n >= EFF_BASE:
                print(f"MIXER riga {(s.n - EFF_BASE) // POSTI + 1} effetto {(s.n - EFF_BASE) % POSTI + 1}: "
                      f"{s.nome} ({s.formato}) pronto", flush=True)
            else:
                print(f"slot {s.n}: {s.nome} ({s.formato}) pronto, MIDI {s.midi or 'tutti'}, Arne {s.arne}", flush=True)
            self.avvia_camd()
            self.rifai_gruppi()
            self.manda_slot(s)
            self.applica_stato(s)                                # progetto aperto: lo stato salvato era gia' arrivato
        except Exception as e:
            if s.giro == giro:
                self.errore_slot(s, f"non si carica: {e}")

    def cmd_togli(self, n):
        s = self.slot[n]
        if self.fin_slot is s:
            self.chiudi_finestra()                               # prima la finestra (serve ancora s.ag)
        with self.lock:
            ag, s.ag = s.ag, None
            s.stato, s.nome, s.marca, s.formato, s.msg, s.latenza = 0, "", "", "", "", 0
            s.pid, s.arriva, s.da_dare = "", bytearray(), None
            s.giro += 1
        self.rifai_gruppi()
        time.sleep(0.05)       # il Gruppo puo' essere a meta' di un blocco con questo plugin: lo lascia finire
        if ag:
            try:
                ag.manda_blocco([(0, bytes([0xB0, 123, 0]))])      # All Notes Off
            except Exception:
                pass
            ag.chiudi()
        self.manda_slot(s)

    # ---------- stato dei plugin: "Salva config" / apri progetto (richiesta dell'utente 06/12/2026) ----------
    PEZZO = 32000                        # l'Amiga riceve messaggi fino a 70000 byte

    def cmd_leggi_stato(self, n):
        """LEGG slot -> "SPEZ" u8 slot, u8 esito (0 segue altro, 1 ultimo pezzo, 2 niente/errore), byte."""
        s = self.slot[n]
        def lavoro():
          with self._lock_stato:              # uno alla volta: tutti insieme fermavano i plugin e l'audio (salvataggio)
            with self.lock:
                ag = s.ag if s.stato == 2 else None
            try:
                if not ag:
                    raise RuntimeError("slot non pronto")
                d = ag.leggi_stato()
                if not d:
                    raise RuntimeError("stato vuoto")
            except Exception as e:
                print(f"slot {n}: stato non letto ({e})", flush=True)
                self.invia(b"SPEZ", bytes([n, 2]))
                return
            for i in range(0, len(d), self.PEZZO):
                ultimo = i + self.PEZZO >= len(d)
                self.invia(b"SPEZ", bytes([n, 1 if ultimo else 0]) + d[i:i + self.PEZZO])
            print(f"slot {n}: stato di {s.nome} mandato all'Amiga ({len(d)} byte)", flush=True)
        threading.Thread(target=lavoro, daemon=True).start()

    def cmd_scrivi_stato(self, n, ultimo, d):
        """SCRI slot, ultimo, byte: lo stato salvato torna dall'Amiga a pezzi, dopo il suo "CARI"."""
        s = self.slot[n]
        with self.lock:
            s.arriva += d
            if not ultimo:
                return
            s.da_dare, s.arriva = bytes(s.arriva), bytearray()
        threading.Thread(target=self.applica_stato, args=(s,), daemon=True).start()

    def applica_stato(self, s):
        with self.lock:
            if s.stato != 2 or not s.ag or not s.da_dare:
                return                                           # lo fa _carica quando il plugin e' pronto
            d, s.da_dare, ag = s.da_dare, None, s.ag
        try:
            ag.scrivi_stato(d)
            print(f"slot {s.n}: stato salvato rimesso in {s.nome} ({len(d)} byte)", flush=True)
        except Exception as e:
            print(f"slot {s.n}: stato non rimesso ({e})", flush=True)

    def cmd_uscita(self, modo, freq):
        """USCI u8 modo (0 Arne, 1 AHI), u32 frequenza di AHI. Se cambia la frequenza i plugin pronti si ricaricano
        (AudioGridder lavora alla frequenza data al caricamento), col loro stato."""
        freq = max(8000, min(96000, freq or 48000))
        vecchia = self.frequenza()
        self.uscita, self.freq_ahi = (1 if modo else 0), freq
        print(f"uscita: {'AHI a %d Hz' % freq if self.uscita else 'canali Arne'}", flush=True)
        self.rifai_gruppi()
        if self.frequenza() != vecchia:
            threading.Thread(target=self._ricarica_tutti, daemon=True).start()

    def _ricarica_tutti(self):
        for s in list(self.slot):
            with self.lock:
                if s.stato != 2 or not s.ag:
                    continue
                ag, pid, midi, arne, vol = s.ag, s.pid, s.midi, s.arne, s.volume
            try:
                stato = ag.leggi_stato()
            except Exception:
                stato = None
            print(f"slot {s.n}: ricarico {s.nome} a {self.frequenza():.0f} Hz", flush=True)
            self.cmd_carica(s.n, midi, arne, vol, pid)
            with self.lock:
                s.da_dare = stato or None

    # ---------- MIXER ----------
    def cmd_mixer(self, i, ingresso, uscita, volume, muto, zitto):
        if ingresso not in (0, 255) and not 4 <= ingresso <= 15:
            ingresso = 0
        r = self.righe[i]
        with self.lock:
            r.ingresso, r.uscita = ingresso, uscita if 4 <= uscita <= 15 else r.uscita
            r.volume, r.muto, r.zitto = min(200, volume), 1 if muto else 0, 1 if zitto else 0
        print(f"MIXER riga {i + 1}: ingresso {'spento' if not ingresso else 'TUTTI' if ingresso == 255 else ingresso}"
              f" -> uscita {r.uscita}, volume {r.volume}%{' MUTE' if r.muto else ''}"
              f"{', originale zitto' if r.zitto else ''}", flush=True)
        self.rifai_gruppi()

    def _stato_reg(self, codice, secondi, t):
        self.invia(b"REGS", struct.pack(">BI", codice, secondi) + t.encode("latin-1", "replace")[:200])
        if codice in (0, 2, 3):
            print(f"registrazione: {['ferma', '', 'ERRORE', 'copio sull Amiga'][codice]} {t}", flush=True)

    def _scegli_cartella_mac(self):
        """"Scegli una cartella" sullo schermo del Mac (l'Amiga non puo' sfogliare il disco del Mac)."""
        try:
            r = subprocess.run(["osascript", "-e", 'POSIX path of (choose folder with prompt '
                                '"Amiga VST Rack: cartella per le registrazioni")'],
                               capture_output=True, text=True, timeout=600)
            p = r.stdout.strip() if r.returncode == 0 else ""
        except Exception:
            p = ""
        self.invia(b"CMAC", p.encode("utf-8", "replace")[:250])

    def cmd_imposta(self, n, midi, arne, volume, muto):
        s = self.slot[n]
        with self.lock:
            s.midi, s.arne, s.volume, s.muto = midi, arne, volume, muto
        self.rifai_gruppi()
        self.manda_slot(s)

    def audio_in_difficolta(self):
        """Qualche canale ha la coda sull'Amiga sotto meta' della riserva: la finestra del plugin salta immagini."""
        with self.lock:
            gruppi = list(self.gruppi.values())
        return any(g.st["coda"] < max(2, a.obiettivo // 2) for g in gruppi if g.st["blocchi"] > 4 * a.obiettivo)

    def chiudi_finestra(self):
        s, self.fin_slot = self.fin_slot, None
        if s and s.fin:
            f, s.fin = s.fin, None
            f.chiudi()
            try:
                s.ag.nascondi()
            except Exception:
                pass

    def cmd_gui(self, n):
        s = self.slot[n]
        if s.stato != 2:
            return
        self.chiudi_finestra()                                   # una finestra alla volta (RackFinestra 0.3)
        from finestra import FinestraAmiga
        f = FinestraAmiga(self.ip, a.porta_finestra, titolo=s.nome, banda=a.banda_finestra, sorgente="mac")
        f.su_mouse = s.ag.mouse
        def su_tasto(tipo, valore, mod, ag=s.ag):
            from tasti import codici_audiogridder
            c = codici_audiogridder(tipo, valore, mod)
            if c:
                ag.tasti(c)
        f.su_tasto = su_tasto
        f.audio_soffre = self.audio_in_difficolta
        s.fin, self.fin_slot = f, s
        s.ag.mostra()
        f.collega()
        print(f"slot {n}: finestra di {s.nome} verso RackFinestra", flush=True)

    # ---------- MIDI dall'Amiga ----------
    def avvia_camd(self):
        """Il driver CAMD udp dell'Amiga risponde solo se un programma lo usa: si riprova ogni 10 s, in un filo."""
        if self.camd or not self.ip or getattr(self, "_camd_prova", False):
            return
        self._camd_prova = True
        threading.Thread(target=self._prova_camd, daemon=True).start()

    def _prova_camd(self):
        from camd import CAMD
        detto = False
        while self.camd is None:
            c = CAMD(ip_amiga=self.ip)
            try:
                c.collega(prove=1)
                self.camd = c
                threading.Thread(target=self._smista_midi, daemon=True).start()
                print("MIDI dall'Amiga (CAMD udp) collegato", flush=True)
            except Exception as e:
                if not detto:
                    print("MIDI dall'Amiga non ancora collegato (riprovo ogni 10 s):", e, flush=True); detto = True
                try:
                    c.s.close()
                except Exception:
                    pass
                time.sleep(10)

    def _smista_midi(self):
        while True:
            msgs = self.camd.prendi()
            if not msgs:
                time.sleep(0.001); continue
            self.smista(msgs, "camd")

    def ascolta_note_udp(self):
        """VSTRack 0.17: le note di OctaMED e di VSTKeys le manda un processo a parte dell'Amiga ("lavoratore delle
        note") in pacchetti UDP "MIDI" + byte, sulla stessa porta della regia: arrivano anche mentre il rack disegna."""
        from camd import dividi
        u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            u.bind(("", a.porta_regia))
        except OSError as e:
            print(f"note UDP: porta {a.porta_regia} occupata ({e})", flush=True)
            return
        while True:
            try:
                p, da = u.recvfrom(2048)
            except OSError:
                continue
            if len(p) > 4 and p[:4] == b"MIDI" and (self.ip is None or da[0] == self.ip):
                try:
                    self.smista(dividi(p[4:]), "udp")
                except Exception as e:           # un pacchetto strano non deve MAI fermare l'ascolto delle note
                    print(f"note UDP: pacchetto scartato ({e})", flush=True)

    def smista(self, msgs, via="tcp"):
        """Messaggi MIDI completi -> agli slot pronti con quel canale (0 = tutti i canali)."""
        adesso = time.monotonic()
        if self.diario:                          # diario delle note (08/12/2026): per misurare il ritmo vero
            for m in msgs:
                if len(m) == 3 and 0x90 <= m[0] <= 0x9F and m[2]:
                    self.diario.write(f"{adesso:.4f}\t{(m[0] & 15) + 1}\t{m[1]}\t{m[2]}\t{via}\n")
        with self.lock:
            pronti = [s for s in self.slot[:SLOT_MAX] if s.stato == 2]       # gli effetti non ricevono note
        for m in msgs:
            canale = (m[0] & 0x0F) + 1 if 0x80 <= m[0] < 0xF0 else 0
            for s in pronti:
                if s.midi == 0 or canale == 0 or s.midi == canale:
                    with s.lock:
                        s.note.append((adesso, m))
                    if canale:
                        self._led |= 1 << s.n

    def _lampeggia(self):
        """LED MIDI del rack: al massimo ~12 volte al secondo, "LEDM" con un bit per ogni slot che ha ricevuto note."""
        while True:
            time.sleep(0.08)
            m, self._led = self._led, 0
            if m:
                self.invia(b"LEDM", struct.pack(">H", m & 0xFFFF))

    # ---------- MIDI dal cavo seriale (PROVATO 06/12/2026 con OctaMED SoundStudio 1.02) ----------
    # OctaMED non usa CAMD: scrive il MIDI direttamente sulla porta seriale dell'Amiga. Sulla V4 Ultimate la seriale,
    # le prese MIDI e il cavo FTDI verso il Mac sono sulla stessa linea: a 31250 baud il Mac riceve gli stessi byte.
    def avviso(self, t):
        print(t, flush=True)
        self.invia(b"AVVI", t.encode("latin-1", "replace")[:110])

    def cmd_seriale(self, acceso):
        self._seriale_giro += 1
        giro = self._seriale_giro
        if self.seriale:
            try:
                self.seriale.close()
            except Exception:
                pass
            self.seriale = None
        if not acceso:
            print("MIDI dalla seriale: spento (il cavo e' di nuovo libero per il debug)", flush=True)
            return
        threading.Thread(target=self._leggi_seriale, args=(giro,), daemon=True).start()

    def _leggi_seriale(self, giro):
        import glob, serial
        nome = a.porta_seriale or next(iter(sorted(glob.glob("/dev/cu.usbserial-*"))), "")
        if not nome:
            self.avviso("MIDI dalla seriale: il cavo FTDI non e' collegato al Mac")
            return
        try:
            p = serial.Serial(nome, 31250, timeout=0.01)
        except Exception as e:
            self.avviso(f"MIDI dalla seriale: {nome} occupato o non si apre (monitor del debug acceso?)")
            print("  ", e, flush=True)
            return
        if giro != self._seriale_giro:
            p.close(); return
        self.seriale = p
        self.avviso("MIDI dalla seriale acceso (cavo FTDI)")
        stato, dati = 0, bytearray()          # stato corrente e byte del messaggio a meta' (fra una lettura e l'altra)
        from camd import DATI
        try:
            diario = os.environ.get("RACK_LOG_SERIALE")       # per le prove: i byte veri dal cavo (tolti i $FE)
            while giro == self._seriale_giro:
                b = p.read(256)
                if diario and b and b.replace(b"\xfe", b""):
                    with open(diario, "a") as fl:
                        fl.write("%.3f %s\n" % (time.time(), b.hex(" ")))
                out = []
                for x in b:
                    if x >= 0xF8:                 # tempo reale (active sensing di OctaMED, clock): ai plugin non serve
                        continue
                    if x >= 0xF0:                 # sistema / sysex: si salta fino al prossimo stato
                        stato = 0; dati.clear(); continue
                    if x >= 0x80:
                        stato = x; dati.clear(); continue
                    if not stato:
                        continue
                    dati.append(x)
                    if len(dati) == DATI[stato & 0xF0]:
                        out.append(bytes([stato]) + bytes(dati)); dati.clear()
                if out:
                    self.smista(out, "cavo")
        except Exception as e:
            if giro == self._seriale_giro:
                self.avviso(f"MIDI dalla seriale: il cavo si e' staccato ({e})")
        try:
            p.close()
        except Exception:
            pass

    # ---------- regia: il collegamento con VSTRack sull'Amiga ----------
    def _leggi(self, c, n):
        b = b""
        while len(b) < n:
            d = c.recv(n - len(b))
            if not d:
                raise ConnectionError("l'Amiga ha chiuso la regia")
            b += d
        return b

    def comando(self, tag, d):
        if tag == b"ELEN":
            self.cmd_elenco()
        elif tag == b"ELEF":
            self.cmd_elenco(effetti=True)
        elif tag == b"CARI" and len(d) >= 4 and d[0] < TOT:
            self.cmd_carica(d[0], d[1], d[2], d[3], d[4:].split(b"\0")[0].decode("utf-8", "replace"))
        elif tag == b"TOGL" and len(d) >= 1 and d[0] < TOT:
            self.cmd_togli(d[0])
        elif tag == b"IMPO" and len(d) >= 5 and d[0] < SLOT_MAX:
            self.cmd_imposta(d[0], d[1], d[2], d[3], d[4])
        elif tag == b"GUI " and len(d) >= 1 and d[0] < TOT:
            self.cmd_gui(d[0])
        elif tag == b"LEGG" and len(d) >= 1 and d[0] < TOT:
            self.cmd_leggi_stato(d[0])
        elif tag == b"SCRI" and len(d) >= 2 and d[0] < TOT:
            self.cmd_scrivi_stato(d[0], d[1], d[2:])
        elif tag == b"MIDI" and d:
            # MIDI dall'ingresso scelto in VSTRack (tastiera collegata all'Amiga, via CAMD): messaggi completi di fila
            from camd import dividi
            self.smista(dividi(d))
        elif tag == b"USCI" and len(d) >= 5:      # uscita audio scelta nel rack (VSTRack 0.14)
            self.cmd_uscita(d[0], struct.unpack(">I", d[1:5])[0])
        elif tag == b"RISE" and len(d) >= 1:      # riserva audio scelta nel rack (blocchi da 256 a ~47931 Hz: 8 = ~43 ms)
            a.obiettivo = max(4, min(20, d[0]))
            print(f"riserva audio: {a.obiettivo} blocchi (~{a.obiettivo * 256 * 1000 // 47931} ms)", flush=True)
        elif tag == b"MIXR" and len(d) >= 6 and d[0] < RIGHE:
            self.cmd_mixer(*d[:6])
        elif tag == b"REGI" and len(d) >= 3:
            if d[0]:
                # cartella dell'Amiga: nomi Amiga (latin-1); cartella del Mac: quella che il Mac stesso ha dato (UTF-8)
                c = d[3:].split(b"\0")[0].decode("latin-1" if d[2] else "utf-8", "replace")
                self.reg.avvia(d[1], d[2], c, self.frequenza())
            else:
                self.reg.ferma()
        elif tag == b"CMAC":
            threading.Thread(target=self._scegli_cartella_mac, daemon=True).start()
        elif tag == b"SERI" and len(d) >= 1:
            self.cmd_seriale(bool(d[0]))
        elif tag == b"STAT":
            for s in self.slot:
                self.manda_slot(s)
        # le etichette sconosciute si saltano

    def ascolta(self):
        ls = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        ls.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        ls.bind(("", a.porta_regia)); ls.listen(1)
        print(f"Servizio pronto: aspetto VSTRack dall'Amiga sulla porta {a.porta_regia}.", flush=True)
        while True:
            c, da = ls.accept()
            c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            if self.ip and self.ip != (a.amiga or da[0]):
                print(f"Amiga nuova ({da[0]}): i canali Arne ripartono verso di lei", flush=True)
                with self.lock:
                    for g in self.gruppi.values():
                        g.fine.set()
                    self.gruppi = {}
            self.ip, self.c = (a.amiga or da[0]), c
            print(f"VSTRack collegato da {da[0]}", flush=True)
            self._cana = -1                      # l'Amiga nuova deve sapere quali canali le arrivano
            self.rifai_gruppi()
            try:
                while True:
                    h = self._leggi(c, 8)
                    n = struct.unpack(">I", h[4:])[0]
                    if n > 65536:
                        raise ConnectionError(f"messaggio troppo lungo ({n})")
                    try:
                        self.comando(h[:4], self._leggi(c, n) if n else b"")
                    except ConnectionError:
                        raise
                    except Exception as e:
                        print(f"comando {h[:4]!r}: errore {e}", flush=True)
            except (ConnectionError, OSError) as e:
                print(f"Regia chiusa ({e}). I plugin restano caricati e suonano; aspetto che VSTRack torni.", flush=True)
            self.c = None
            c.close()

    def versione_ags(self):
        """Versione di AudioGridderServer, dal programma che sta girando (se no da /Applications)."""
        import subprocess, plistlib, os
        if getattr(self, "_ags_v", None):
            return self._ags_v
        v = ""
        try:
            pid = subprocess.run(["pgrep", "-x", "AudioGridderServer"], capture_output=True, text=True).stdout.split()
            perc = subprocess.run(["ps", "-o", "comm=", "-p", pid[0]], capture_output=True, text=True).stdout.strip() if pid else ""
            app = perc.split(".app/")[0] + ".app" if ".app/" in perc else "/Applications/AudioGridderServer.app"
            with open(os.path.join(app, "Contents", "Info.plist"), "rb") as f:
                v = plistlib.load(f).get("CFBundleShortVersionString", "")
        except Exception:
            pass
        self._ags_v = v
        return v

    def ag_acceso(self):
        """AudioGridderServer gira? (si guarda il processo: collegarsi per prova disturberebbe il server)"""
        import subprocess
        return subprocess.run(["pgrep", "-x", "AudioGridderServer"], capture_output=True).returncode == 0

    def led_ogni(self, sec=2):
        while True:
            if self.c is not None:
                acceso = self.ag_acceso()
                if not acceso:
                    self._ags_v = None                 # riacceso magari in un'altra versione: si rilegge
                self.invia(b"SERV", bytes([1 if acceso else 0]) + testo(VERSIONE, self.versione_ags() if acceso else ""))
            time.sleep(sec)

    def stato_ogni(self, sec=5):
        while True:
            time.sleep(sec)
            with self.lock:
                pronti = [s for s in self.slot if s.stato == 2]
                gruppi = list(self.gruppi.values())
                accese = sum(1 for r in self.righe if r.ingresso)
            if self.diario:
                try:
                    self.diario.flush()
                except (OSError, ValueError):
                    pass
            if not pronti:
                continue
            righe = []
            for g in gruppi:
                righe.append(f"Arne {g.arne}: coda {g.st['coda']} buchi {g.st['buchi']} volume {100 * g.st['picco'] // 32767}%"
                             f" AG max {1000 * g.st['ag_max']:.1f} ms")
                g.st["picco"] = 0; g.st["ag_max"] = 0.0
            if accese:
                righe.append(f"MIXER {accese} righe accese")
            s = self.fin_slot
            f = s.fin if s else None
            if f:
                righe.append(f"finestra: {f.st['mandate']} quadri, {f.st['byte'] // 1024} KB, saltate {f.st['saltate']}"
                             f" | ms medio/max {f.riassunto_tempi()}")
            print(f"[{time.strftime('%H:%M:%S')}] {len(pronti)} slot, rete audio ~{len(gruppi) * 188} KB/s | "
                  + " | ".join(righe), flush=True)

    def chiudi(self):
        self.reg.ferma()
        self.chiudi_finestra()
        for s in self.slot:
            if s.stato in (1, 2):
                self.cmd_togli(s.n)
        if self.camd:
            self.camd.chiudi()
        self.cmd_seriale(False)


if __name__ == "__main__":
    import tasti
    tasti.prepara()                    # tastiera del Mac: dal filo principale (macOS lo vuole), prima dei fili
    sys.setswitchinterval(0.001)       # i fili dell'audio non aspettano 5 ms dietro alla finestra del plugin (GIL)
    sv = Servizio()
    threading.Thread(target=sv.stato_ogni, daemon=True).start()
    threading.Thread(target=sv.led_ogni, daemon=True).start()
    threading.Thread(target=sv.ascolta_note_udp, daemon=True).start()
    try:
        sv.ascolta()
    except KeyboardInterrupt:
        pass
    finally:
        sv.chiudi()
        print("Servizio fermato.")
