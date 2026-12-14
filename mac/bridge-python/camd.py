#!/usr/bin/env python3
"""camd.py - AmigaVSTRack Fase A3 (06/12/2026) - SkIzZoLFs / LfsCrew

Riceve il MIDI dall'Amiga attraverso il driver CAMD "udp" (amiditools).
Pacchetto: 6 numeri a 32 bit big endian (magic|comando, porta, seq, secondi, microsecondi, lunghezza) + dati.
L'Amiga ascolta sulla 6820, noi sulla 6821. Il driver accetta un solo Mac: se ne ricorda uno vecchio
risponde "occupato" e lo lascia dopo un po', quindi l'invito si riprova.
Va tenuta viva con un CLOCK ogni 1,5 secondi; alla fine si manda EXIT.
"""
import queue, random, socket, struct, threading, time

MAGIC = 0x43414d00
INV, INV_OK, EXIT, MSG, SYSEX, CLOCK = 0x49, 0x4f, 0x45, 0x4d, 0x53, 0x43
# byte di dati che seguono ogni stato (0x80..0xE0); 0xF0.. si gestiscono a parte
DATI = {0x80: 2, 0x90: 2, 0xA0: 2, 0xB0: 2, 0xC0: 1, 0xD0: 1, 0xE0: 2}


def dividi(b):
    """Divide i byte di un pacchetto in messaggi MIDI completi (anche con lo 'stato corrente')."""
    out, stato, i = [], 0, 0
    while i < len(b):
        x = b[i]
        if x >= 0xF8:                                  # tempo reale (clock, start...): un byte da solo
            out.append(bytes([x])); i += 1; continue
        if x >= 0xF0:                                  # sistema comune / sysex: non ci servono, si salta
            stato = 0; i += 1
            while i < len(b) and b[i] < 0x80: i += 1
            continue
        if x >= 0x80:
            stato = x; i += 1
        if not stato:                                  # dati senza stato: si buttano
            i += 1; continue
        n = DATI[stato & 0xF0]
        if i + n > len(b):
            break
        out.append(bytes([stato]) + bytes(b[i:i + n])); i += n
    return out


class CAMD:
    def __init__(self, ip_amiga="192.168.0.101", porta_amiga=6820, porta_mac=6821):
        self.amiga = (ip_amiga, porta_amiga)
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.bind(("0.0.0.0", porta_mac))
        self.seq = random.randint(0, 0xffff)
        self.coda = queue.Queue()                      # (tempo di arrivo, byte del messaggio)
        self.ricevuti = 0
        self._fine = threading.Event()
        self._filo = None

    def _pacchetto(self, cmd):
        self.seq = (self.seq + 1) & 0xffffffff
        t = time.time()
        return struct.pack(">IIIIII", MAGIC | cmd, 0, self.seq, int(t), int(t * 1e6) % 1000000, 0)

    def collega(self, prove=15):
        self.s.settimeout(5)
        for _ in range(prove):
            self.s.sendto(self._pacchetto(INV), self.amiga)
            try:
                dati, _ = self.s.recvfrom(4096)
            except socket.timeout:
                raise RuntimeError("nessuna risposta dal driver CAMD udp dell'Amiga (CAMD caricata? rete accesa?)")
            if len(dati) >= 24 and struct.unpack(">I", dati[:4])[0] & 0xff == INV_OK:
                break
            print("L'Amiga e' ancora collegata a un altro ascoltatore, riprovo...", flush=True)
            time.sleep(3)
        else:
            raise RuntimeError("l'Amiga rifiuta il collegamento CAMD")
        self._filo = threading.Thread(target=self._ascolta, daemon=True)
        self._filo.start()

    def _ascolta(self):
        self.s.settimeout(0.5)
        ultimo = time.monotonic()
        while not self._fine.is_set():
            if time.monotonic() - ultimo > 1.5:        # tiene viva la connessione
                try:
                    self.s.sendto(self._pacchetto(CLOCK), self.amiga)
                except OSError:
                    pass
                ultimo = time.monotonic()
            try:
                dati, _ = self.s.recvfrom(70000)
            except socket.timeout:
                continue
            except OSError:
                break
            if len(dati) < 24:
                continue
            magic, _, _, _, _, lung = struct.unpack(">IIIIII", dati[:24])
            if magic & 0xffffff00 != MAGIC or magic & 0xff != MSG:
                continue
            ora = time.monotonic()
            for m in dividi(dati[24:24 + lung]):
                if m[0] < 0xF8:                        # il clock MIDI per ora non serve al plugin
                    self.coda.put((ora, m)); self.ricevuti += 1

    def prendi(self):
        """Tutti i messaggi arrivati dall'ultima volta: lista di byte."""
        out = []
        while True:
            try:
                out.append(self.coda.get_nowait()[1])
            except queue.Empty:
                return out

    def chiudi(self):
        self._fine.set()
        if self._filo:
            self._filo.join(1.0)
        try:
            self.s.sendto(self._pacchetto(EXIT), self.amiga)
        except OSError:
            pass
        self.s.close()
