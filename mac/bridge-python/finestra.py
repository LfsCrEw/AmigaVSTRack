#!/usr/bin/env python3
"""finestra.py - AmigaVSTRack Fase A4 (06/12/2026) - SkIzZoLFs / LfsCrew

Porta la finestra ORIGINALE del plugin sull'Amiga (programma RackFinestra, che ascolta in TCP).
AudioGridder manda la finestra come immagini (WebP/PNG/JPEG, ~25 al secondo); qui:
  1) si prende solo l'ultima arrivata (le altre si saltano se l'Amiga e' piu' lenta),
  2) si confronta con l'ultima mandata a quadretti da 32x32,
  3) i quadretti cambiati, uniti per righe, partono come rettangoli RGB24 compressi LZ4.
I clic dell'Amiga tornano qui e vanno ad AudioGridder (che muove il vero mouse del Mac: e' fatto cosi').

PROTOCOLLO (TCP, big endian). Ogni messaggio = etichetta 4 byte + lunghezza u32 + contenuto.
Chi riceve un'etichetta che non conosce la SALTA: cosi' si potranno aggiungere messaggi (skin, manopole...).
  Mac -> Amiga
    "WIND"  u16 larghezza, u16 altezza, titolo (testo, max 79)     apre o ridimensiona la finestra
    "RECT"  u16 x, y, w, h, u8 tipo (0 = RGB24 crudo, 1 = LZ4 block), u8 0, u16 0, dati   (sciolti = w*h*3 byte)
    "FINE"  niente                                                   il plugin non c'e' piu': chiudere
  Amiga -> Mac
    "MOUS"  u8 tipo (come AudioGridder: 0 muovi, 1/2 sinistro giu'/su, 3 trascina, 4/5 destro, 6 trascina destro,
                     10 rotella, 11 doppio clic), u8 tasti (1 Shift, 2 Ctrl, 4 Alt), u16 x, u16 y, s16 rotella
    "CHIU"  niente                                                   l'utente ha chiuso la finestra
    "TAST"  u8 tipo (0 carattere ISO-8859-1, 1 speciale), u8 valore, u8 mod (1 Shift, 2 Ctrl, 4 Alt, 8 Amiga=Cmd)
            un tasto premuto nella finestra (RackFinestra 0.6): vedi tasti.py
    "SIZE"  u16 larghezza, u16 altezza   lo spazio che l'Amiga ha per l'immagine (all'inizio: lo schermo; poi: la
            finestra ridimensionata). Il Mac rimpicciolisce l'immagine per starci (proporzioni tenute, mai ingrandita),
            manda "WIND" se la misura cambia e poi l'immagine intera. Il mouse viene riportato alla misura vera.
"""
import io, socket, struct, threading, time
import numpy as np
import lz4.block
from PIL import Image

QUADRO = 32
SCORTA_INVIO = 32768        # byte che possono partire di colpo (cambi piccoli subito), il resto al ritmo scelto


def _limiti(wid):
    """(x, y, larghezza, altezza) della finestra wid sullo schermo del Mac, None se non c'e' piu'."""
    import Quartz
    info = Quartz.CGWindowListCopyWindowInfo(Quartz.kCGWindowListOptionIncludingWindow, wid)
    if not info:
        return None
    b = info[0].get("kCGWindowBounds")
    return (float(b["X"]), float(b["Y"]), float(b["Width"]), float(b["Height"]))


def messaggio(tag, dati=b""):
    return tag + struct.pack(">I", len(dati)) + dati


class FinestraAmiga:
    def __init__(self, ip, porta=9002, titolo="Plugin", fps=20, su_mouse=None, banda=0, sorgente="ag"):
        self.ip, self.porta, self.titolo = ip, porta, titolo
        self.pausa = 1.0 / fps
        self.banda = banda * 1024                # byte/s massimi (0 = senza limite): il Mac non deve sommergere la V4
        self._credito = float(SCORTA_INVIO)
        self._t_credito = time.monotonic()
        self.su_mouse = su_mouse                 # funzione(tipo, x, y, shift, ctrl, alt, rotella) in punti del plugin
        self.s = None
        self._ultima = None                      # (w, h, scala, byte) l'ultima immagine di AudioGridder
        self.su_tasto = None           # funzione(tipo, valore, mod): tasti senza permesso Accessibilita' (AudioGridder)
        self.audio_soffre = None             # funzione: True = salta questa immagine (l'audio ha la precedenza)
        self._lock = threading.Lock()
        self._lock_invio = threading.Lock()      # scrivono due fili (rettangoli e chiusura): mai mescolati
        self._nuova = threading.Event()
        self._fine = threading.Event()
        self.chiusa_da_amiga = False
        self.attiva = False
        self.fattore = (1.0, 1.0)                # pixel dell'immagine mandata -> punti del plugin per il mouse
        self.spazio = None                       # (larghezza, altezza) massime chieste dall'Amiga con "SIZE"
        self._rifai = False                      # dopo un "SIZE": rimandare tutta l'immagine
        self.inviata = None                      # (larghezza, altezza) dell'ultima "WIND" mandata
        self._ultima_fatta = None                # l'ultima immagine lavorata (per rifarla dopo un "SIZE")
        self.st = {"immagini": 0, "mandate": 0, "rett": 0, "byte": 0, "saltate": 0}
        self.tempi = {}                          # tappa -> [somma, massimo, quante] in secondi (le azzera chi le stampa)
        # sorgente "ag": la foto di AudioGridder (pezzo di schermo, WebP). "mac": la NOSTRA foto della sola finestra
        # (ScreenCaptureKit, cattura.py): niente puntatore ne' altre finestre, niente WebP. AudioGridder serve ancora
        # a dire la misura del plugin (w, h in punti) e ad aprire la finestra.
        self.sorgente = sorgente
        self.ag_misura = None                    # (w, h) in punti, dall'ultima foto di AudioGridder
        self._cattura = None
        self._cattura_misura = None
        self._cattura_in_corso = False
        self._wid, self._dove_fin = None, None   # finestra fotografata e dove stava (per accorgersi se si sposta)
        self.clic = None                         # ClicDiretto se c'e' il permesso Accessibilita' (altrimenti mouse di AudioGridder)

    def _tempo(self, nome, t):
        v = self.tempi.setdefault(nome, [0.0, 0.0, 0])
        v[0] += t; v[1] = max(v[1], t); v[2] += 1

    def riassunto_tempi(self):
        """'tappa medio/max ms' per ogni tappa, e azzera."""
        t, self.tempi = self.tempi, {}
        return "  ".join(f"{k} {1000 * v[0] / v[2]:.0f}/{1000 * v[1]:.0f}" for k, v in t.items() if v[2])

    # ---- da AudioGridder (filo dello schermo di ag.py): deve essere velocissima ----
    def nuova_immagine(self, w, h, wp, hp, scala, dati):
        if w <= 0 or not dati:
            return
        self.ag_misura = (w, h)
        if self.sorgente == "mac":
            # la foto di AudioGridder non serve: solo la misura. La cattura nostra parte (o riparte se il plugin
            # ha cambiato misura) in un filo a parte, per non fermare il filo dello schermo di ag.py
            if self.attiva and self._cattura_misura != (w, h) and not self._cattura_in_corso:
                self._cattura_in_corso = True
                threading.Thread(target=self._avvia_cattura, args=((w, h),), daemon=True).start()
            return
        with self._lock:
            if self._ultima is not None:
                self.st["saltate"] += 1
            self._ultima = (w, h, scala, dati, time.monotonic())
        self.st["immagini"] += 1
        self._nuova.set()

    # ---- foto nostra della sola finestra (sorgente "mac") ----
    def _avvia_cattura(self, misura):
        try:
            from cattura import CatturaFinestra, finestre_di
            if self._cattura:
                self._cattura.ferma(); self._cattura = None
            cand = [w for w in finestre_di() if str(w.title()) != "AudioGridderServer"]
            uguali = [w for w in cand if str(w.title()) == self.titolo]
            cand = uguali or cand
            # PROVATO 06/12/2026 (SubBoomBass2 AU, Rob Papen): ci sono DUE finestre con lo stesso nome e la stessa
            # misura, una vera e una nascosta (livello 3, fuori schermo). Prendendo quella nascosta la foto veniva
            # spostata e i clic finivano nel vuoto. Prima le finestre visibili del livello normale.
            vis = [w for w in cand if w.isOnScreen() and w.windowLayer() == 0]
            cand = vis or cand
            if not cand:
                print("cattura: finestra del plugin non trovata (aperta con --gui?)", flush=True)
                return
            # la piu' simile alla misura del plugin (la finestra ha in piu' la barra del titolo)
            fin = min(cand, key=lambda w: abs(w.frame().size.width - misura[0]) + abs(w.frame().size.height - misura[1]))
            c = CatturaFinestra(fin, self._da_mac, fps=30)
            c.avvia()
            from cattura import ClicDiretto, accessibilita_concessa
            barra = max(0, int(fin.frame().size.height) - int(misura[1]))
            if accessibilita_concessa():
                self.clic = ClicDiretto(fin.owningApplication().processID(), fin.windowID(), barra, fin.title() or "")
                print("clic: nostri (plugin portato davanti alla pressione, puntatore del Mac rimesso a posto)", flush=True)
            else:
                self.clic = None
                print("clic: manca il permesso Accessibilita' -> passano da AudioGridder (mouse vero del Mac)", flush=True)
            self._cattura, self._cattura_misura = c, misura
            self._wid, self._dove_fin = fin.windowID(), _limiti(fin.windowID())
            print(f"cattura: finestra '{fin.title()}' {int(fin.frame().size.width)}x{int(fin.frame().size.height)}"
                  f" fotografata da sola (senza puntatore)", flush=True)
        except Exception as e:
            print("cattura: non parte:", e, flush=True)
        finally:
            self._cattura_in_corso = False

    def _guarda_finestra(self):
        """Se la finestra del plugin sul Mac si sposta o cambia misura, la foto (ritagliata su dove stava) si rifa'."""
        while not self._fine.is_set():
            self._fine.wait(1.0)
            if not self.attiva or self.sorgente != "mac" or self._cattura_in_corso or not self._wid:
                continue
            ora = _limiti(self._wid)
            if ora and self._dove_fin and any(abs(a - b) > 1 for a, b in zip(ora, self._dove_fin)):
                print(f"cattura: la finestra del plugin si e' spostata o ha cambiato misura, rifaccio la foto", flush=True)
                self._dove_fin = ora
                self._cattura_in_corso = True
                threading.Thread(target=self._avvia_cattura, args=(self._cattura_misura or self.ag_misura,),
                                 daemon=True).start()

    def _da_mac(self, rgb, t):
        m = self.ag_misura
        if not m:
            return
        if self.audio_soffre and self.audio_soffre():                 # l'audio e' in difficolta': prima l'audio (Ozone, 07/12/2026)
            self.st["saltate"] += 1
            return
        barra = rgb.shape[0] - int(m[1])               # la barra del titolo della finestra: AudioGridder la toglie
        if 0 < barra < 80:
            rgb = rgb[barra:]
        with self._lock:
            if self._ultima is not None:
                self.st["saltate"] += 1
            self._ultima = (m[0], m[1], 1.0, rgb, t)
        self.st["immagini"] += 1
        self._nuova.set()

    def collega(self, prove=10):
        for _ in range(prove):
            try:
                self.s = socket.create_connection((self.ip, self.porta), timeout=3)
                break
            except OSError:
                time.sleep(1)
        else:
            raise RuntimeError(f"RackFinestra non risponde su {self.ip}:{self.porta} (e' acceso sull'Amiga?)")
        self.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        if self.banda:      # buffer piccolo: i byte escono davvero al ritmo scelto, non a raffica dal sistema
            self.s.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 32768)
        self.s.settimeout(None)
        self.attiva = True
        threading.Thread(target=self._manda, daemon=True).start()
        threading.Thread(target=self._guarda_finestra, daemon=True).start()
        threading.Thread(target=self._ascolta, daemon=True).start()

    # ---- invio: confronto a quadretti e rettangoli LZ4 ----
    def _manda(self):
        vecchia = None
        try:
            while not self._fine.is_set():
                if not self._nuova.wait(0.5):
                    continue
                self._nuova.clear()
                with self._lock:
                    u, self._ultima = self._ultima, None
                if u is None:
                    continue
                self._ultima_fatta = u
                t0 = time.monotonic()
                w, h, scala, dati, t_arrivo = u
                self._tempo("attesa", t0 - t_arrivo)     # da quando AudioGridder l'ha mandata a quando la si lavora
                try:
                    if isinstance(dati, np.ndarray):           # foto nostra: gia' RGB cruda
                        pil = Image.fromarray(dati)
                    else:
                        pil = Image.open(io.BytesIO(dati)).convert("RGB")
                except Exception:
                    self.st["rovinate"] = self.st.get("rovinate", 0) + 1
                    continue
                pil.load()
                t1 = time.monotonic(); self._tempo("webp", t1 - t0)
                iw, ih = pil.size
                if iw > 4000 or ih > 4000 or iw < 1 or ih < 1:
                    continue
                sp = self.spazio
                if sp:                                    # rimpicciolire per stare nello spazio dell'Amiga
                    k = min(1.0, sp[0] / iw, sp[1] / ih)
                    if k < 1.0:
                        pil = pil.resize((max(1, int(iw * k)), max(1, int(ih * k))), Image.LANCZOS)
                img = np.asarray(pil)
                t2 = time.monotonic(); self._tempo("scala", t2 - t1)
                ih, iw = img.shape[:2]
                if iw > 2000 or ih > 2000:                # non ci starebbe in un u16 di WritePixelArray comodo: si salta
                    continue
                self.fattore = (w / iw, h / ih)
                if self._rifai:
                    self._rifai = False
                    vecchia = None
                if vecchia is None or vecchia.shape != img.shape:
                    t = self.titolo.encode("latin-1", "replace")[:79]
                    with self._lock_invio:
                        self.s.sendall(messaggio(b"WIND", struct.pack(">HH", iw, ih) + t))
                    self.inviata = (iw, ih)
                    vecchia = None                        # finestra nuova: parte l'immagine intera
                self._manda_cambi(vecchia, img)
                self._tempo("totale", time.monotonic() - t_arrivo)   # foto sul Mac -> ultimo byte partito
                vecchia = img
                self.st["mandate"] += 1
                resto = self.pausa - (time.monotonic() - t0)
                if resto > 0:
                    self._fine.wait(resto)
        except OSError:
            pass
        self.attiva = False

    def _manda_cambi(self, vecchia, img):
        ih, iw = img.shape[:2]
        qy, qx = (ih + QUADRO - 1) // QUADRO, (iw + QUADRO - 1) // QUADRO
        t0 = time.monotonic()
        if vecchia is None:
            cambiati = np.ones((qy, qx), dtype=bool)
        else:
            d = np.any(vecchia != img, axis=2)                       # pixel cambiati
            p = np.zeros((qy * QUADRO, qx * QUADRO), dtype=bool)
            p[:ih, :iw] = d
            cambiati = p.reshape(qy, QUADRO, qx, QUADRO).any(axis=(1, 3))
        t1 = time.monotonic(); self._tempo("confronto", t1 - t0)
        parti = []
        for ry in range(qy):
            riga = cambiati[ry]
            x = 0
            while x < qx:
                if not riga[x]:
                    x += 1; continue
                x0 = x
                while x < qx and riga[x]:
                    x += 1
                px, py = x0 * QUADRO, ry * QUADRO
                pw, ph = min(x * QUADRO, iw) - px, min(py + QUADRO, ih) - py
                crudo = np.ascontiguousarray(img[py:py + ph, px:px + pw]).tobytes()
                z = lz4.block.compress(crudo, mode="fast", store_size=False)
                tipo, corpo = (1, z) if len(z) < len(crudo) else (0, crudo)
                parti.append(messaggio(b"RECT", struct.pack(">HHHHBBH", px, py, pw, ph, tipo, 0, 0) + corpo))
                self.st["rett"] += 1
                self.st["byte"] += len(corpo)
        t2 = time.monotonic(); self._tempo("lz4", t2 - t1)
        if not parti:
            return
        tutto = b"".join(parti)
        if not self.banda:
            with self._lock_invio:
                self.s.sendall(tutto)
            self._tempo("invio", time.monotonic() - t2)
            return
        # "secchiello": si accumula credito al ritmo scelto (massimo SCORTA_INVIO byte). I cambi piccoli (un tasto,
        # una manopola) partono SUBITO; solo le immagini grandi vengono dosate, cosi' la V4 non perde pacchetti audio.
        pezzo = 8192
        for i in range(0, len(tutto), pezzo):
            p = tutto[i:i + pezzo]
            ora = time.monotonic()
            self._credito = min(SCORTA_INVIO, self._credito + (ora - self._t_credito) * self.banda)
            self._t_credito = ora
            if self._credito < len(p):                               # aspettare il credito che manca
                time.sleep((len(p) - self._credito) / self.banda)
                ora = time.monotonic()
                self._credito = min(SCORTA_INVIO, self._credito + (ora - self._t_credito) * self.banda)
                self._t_credito = ora
            with self._lock_invio:
                self.s.sendall(p)
            self._credito -= len(p)
        self._tempo("invio", time.monotonic() - t2)

    # ---- ricezione: mouse e chiusura dall'Amiga ----
    def _ascolta(self):
        def leggi(n):
            b = bytearray()
            while len(b) < n:
                p = self.s.recv(n - len(b))
                if not p:
                    raise ConnectionError
                b += p
            return bytes(b)
        try:
            while not self._fine.is_set():
                tag, n = struct.unpack(">4sI", leggi(8))
                d = leggi(n) if n else b""
                if tag == b"MOUS" and len(d) >= 8 and self.su_mouse:
                    tipo, tasti, x, y, rot = struct.unpack(">BBHHh", d[:8])
                    fx, fy = self.fattore
                    args = (tipo, x * fx, y * fy, bool(tasti & 1), bool(tasti & 2), bool(tasti & 4), rot)
                    if self.clic:
                        self.clic.manda(*args)
                    else:
                        self.su_mouse(*args)
                elif tag == b"TAST" and len(d) >= 3:            # 07/12/2026: tasti per i campi del plugin
                    if self.clic:
                        self.clic.tasto(d[0], d[1], d[2])
                    elif self.su_tasto:
                        self.su_tasto(d[0], d[1], d[2])
                elif tag == b"SIZE" and len(d) >= 4:
                    mw, mh = struct.unpack(">HH", d[:4])
                    if mw >= 32 and mh >= 32:
                        iv = self.inviata
                        # la finestra si e' solo adattata alla misura gia' mandata (arrotondamenti di pochi pixel):
                        # la misura non cambia, altrimenti finestra e immagine si inseguirebbero rimpicciolendo di 1 pixel alla volta
                        if not (iv and abs(mw - iv[0]) <= 3 and abs(mh - iv[1]) <= 3):
                            self.spazio = (mw, mh)
                        self._rifai = True                    # misura nuova o finestra appena ridisegnata: tutto da capo
                        with self._lock:
                            if self._ultima is None:          # plugin fermo: si rifa' l'ultima immagine
                                self._ultima = self._ultima_fatta
                        self._nuova.set()
                elif tag == b"CHIU":
                    self.chiusa_da_amiga = True
                    break
        except (OSError, ConnectionError):
            pass
        self.attiva = False

    def chiudi(self):
        self._fine.set()
        if self._cattura:
            self._cattura.ferma(); self._cattura = None
        self._nuova.set()
        if self.s:
            try:
                with self._lock_invio:
                    self.s.sendall(messaggio(b"FINE"))
            except OSError:
                pass
            try:
                self.s.close()
            except OSError:
                pass
