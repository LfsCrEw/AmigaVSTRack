#!/usr/bin/env python3
"""registra.py - Amiga VST Rack, registrazione del MIXER (07/12/2026) - SkIzZoLFs / LfsCrew

Registra in WAV o AIFF (stereo, 24 bit) tutto quello che esce dal rack mentre suona.
Il file si scrive SEMPRE prima sul Mac (disco veloce, la rete verso l'Amiga resta libera per il suono).
Se la destinazione e' l'Amiga, alla fine si copia nella cartella condivisa dell'Amiga montata sul Mac
(/Volumes/AmigaCondivisa/<Volume>/...): "Dati:Musica/" -> /Volumes/AmigaCondivisa/Dati/Musica/.
Nessuna libreria esterna: le intestazioni WAV/AIFF si scrivono qui (aifc non c'e' piu' in Python 3.13).
"""
import math, os, queue, shutil, struct, threading, time
import numpy as np

CARTELLA_MAC = os.path.expanduser("~/Music/AmigaVSTRack")
CONDIVISA = "/Volumes/AmigaCondivisa"


def esteso80(f):
    """Numero in virgola mobile a 80 bit (IEEE 754 esteso, big endian): la frequenza nel COMM di AIFF."""
    if f <= 0:
        return b"\0" * 10
    m, e = math.frexp(f)                     # f = m * 2**e, 0.5 <= m < 1
    e += 16382                               # bias 16383, e la mantissa ha l'1 esplicito
    mant = int(m * (1 << 64))
    return struct.pack(">HQ", e, mant)


def percorso_amiga(p):
    """'Dati:Musica/Prove' -> /Volumes/AmigaCondivisa/Dati/Musica/Prove (None se non si sa tradurre)."""
    if ":" not in p:
        return None
    vol, resto = p.split(":", 1)
    if not vol:
        return None
    return os.path.join(CONDIVISA, vol, resto)


class Registratore:
    def __init__(self, avvisa, stato):
        self.avvisa = avvisa                 # funzione(testo): avviso nel piede del rack
        self.stato = stato                   # funzione(codice, secondi, testo): "REGS" all'Amiga
        self.attivo = False
        self.q = None
        self.filo = None
        self.lock = threading.Lock()
        self.persi = 0

    # ---------- comandi ----------
    def avvia(self, formato, dove, cartella, frequenza):
        with self.lock:
            if self.attivo:
                return
            if dove == 1:
                dest = percorso_amiga(cartella or "")
                if not dest or not os.path.isdir(dest):
                    self.stato(2, 0, f"Cartella Amiga non raggiungibile dal Mac: {cartella or '(nessuna)'}")
                    return
            else:
                dest = cartella or CARTELLA_MAC
                try:
                    os.makedirs(dest, exist_ok=True)
                except OSError as e:
                    self.stato(2, 0, f"Cartella del Mac non valida: {e}")
                    return
            nome = time.strftime("AmigaVSTRack_%Y%m%d_%H%M%S") + (".aiff" if formato else ".wav")
            lavoro = os.path.join(CARTELLA_MAC if dove == 1 else dest, nome)
            try:
                os.makedirs(os.path.dirname(lavoro), exist_ok=True)
                f = open(lavoro, "wb")
            except OSError as e:
                self.stato(2, 0, f"Non riesco a creare il file: {e}")
                return
            self.q = queue.Queue(maxsize=2000)       # ~10 s di blocchi: se il disco si ferma non si blocca il suono
            self.persi = 0
            self.attivo = True
            self.filo = threading.Thread(target=self._scrivi, args=(f, lavoro, formato, dove, dest, frequenza),
                                         daemon=True)
            self.filo.start()

    def ferma(self):
        with self.lock:
            if not self.attivo:
                return
            self.attivo = False
            self.q.put(None)                         # il filo chiude il file e (se serve) lo copia sull'Amiga

    def metti(self, blocco):
        """Dal motore: un blocco (campioni, 2) float32. Non aspetta mai e non fa calcoli (il motore deve correre)."""
        q = self.q
        if self.attivo and q is not None:
            try:
                q.put_nowait(blocco)                 # il motore fa un array nuovo a ogni blocco: niente copia
            except queue.Full:
                self.persi += 1

    # ---------- scrittura ----------
    def _testa(self, f, formato, freq, frame):
        dati = frame * 6
        f.seek(0)
        if formato:                                  # AIFF, big endian
            comm = struct.pack(">hIh", 2, frame, 24) + esteso80(freq)
            f.write(b"FORM" + struct.pack(">I", 4 + 8 + len(comm) + 8 + 8 + dati) + b"AIFF")
            f.write(b"COMM" + struct.pack(">I", len(comm)) + comm)
            f.write(b"SSND" + struct.pack(">III", 8 + dati, 0, 0))
        else:                                        # WAV, little endian
            r = int(round(freq))
            f.write(b"RIFF" + struct.pack("<I", 36 + dati) + b"WAVE")
            f.write(b"fmt " + struct.pack("<IHHIIHH", 16, 1, 2, r, r * 6, 6, 24))
            f.write(b"data" + struct.pack("<I", dati))

    def _scrivi(self, f, lavoro, formato, dove, dest, freq):
        """MENTRE si registra: i blocchi vanno cosi' come sono (float32) in un file grezzo, a gruppi di ~1/4 di secondo:
        pochissimo lavoro per Python, il motore dell'audio non viene disturbato. DOPO lo stop: file vero a 24 bit;
        se la somma dei canali supera il massimo il file si abbassa quel tanto che basta (mai suono saturato)."""
        frame, detto, picco = 0, -1, 0.0
        nome = os.path.basename(lavoro)
        grezzo = lavoro + ".grezzo"
        self.stato(1, 0, nome)
        try:
            g = open(grezzo, "wb")
            fine = False
            while not fine:
                try:
                    pezzi = [self.q.get(timeout=0.25)]
                except queue.Empty:
                    pezzi = []
                while True:                          # tutto quello che e' gia' in coda, in un colpo solo
                    try:
                        pezzi.append(self.q.get_nowait())
                    except queue.Empty:
                        break
                for i, x in enumerate(pezzi):        # None = STOP (e' sempre l'ultimo messo in coda)
                    if x is None:
                        fine = True
                        pezzi = pezzi[:i]
                        break
                if pezzi:
                    x = np.concatenate(pezzi).astype("<f4", copy=False)
                    picco = max(picco, float(np.abs(x).max()))
                    g.write(x.tobytes())
                    frame += x.shape[0]
                sec = int(frame / freq)
                if sec != detto:
                    detto = sec
                    self.stato(1, sec, nome)
            g.close()
            if not math.isfinite(picco):
                picco = 1.0
            guadagno = 1.0 if picco <= 0.999 else 0.999 / picco
            self._testa(f, formato, freq, frame)
            with open(grezzo, "rb") as g:
                while True:
                    b = g.read(1 << 20)              # ~2,7 s per volta
                    if not b:
                        break
                    x = np.nan_to_num(np.frombuffer(b, dtype="<f4")) * (guadagno * 8388607.0)
                    v = np.clip(x, -8388608, 8388607).astype(np.int32)
                    if formato:
                        o = v.astype(">i4").view(np.uint8).reshape(-1, 4)[:, 1:]
                    else:
                        o = v.astype("<i4").view(np.uint8).reshape(-1, 4)[:, :3]
                    f.write(o.tobytes())
                    time.sleep(0)                    # lascia correre il motore fra un pezzo e l'altro
            f.close()
            os.remove(grezzo)
        except OSError as e:
            for h in (f,):
                try:
                    h.close()
                except OSError:
                    pass
            self.attivo = False
            self.stato(2, 0, f"Registrazione interrotta: {e}")
            return
        sec = int(frame / freq)
        nota = ""
        if guadagno < 1.0:
            nota += f", abbassato {-20 * math.log10(guadagno):.1f} dB"
        if self.persi:
            nota += f", {self.persi} blocchi persi"
        print(f"registrazione: {nome} {sec} s, picco {picco:.3f}{nota}", flush=True)
        if dove != 1:
            self.stato(0, sec, lavoro)
            self.avvisa(f"Registrato {nome} ({sec} s){nota}")
            return
        self.stato(3, sec, nome)                     # copia verso l'Amiga, DOPO lo stop
        try:
            shutil.copyfile(lavoro, os.path.join(dest, nome))
            os.remove(lavoro)
        except OSError as e:
            self.stato(2, sec, f"Copia sull'Amiga non riuscita ({e}): il file resta sul Mac in {lavoro}")
            return
        self.stato(0, sec, nome)
        self.avvisa(f"Registrato sull'Amiga {nome} ({sec} s){nota}")
