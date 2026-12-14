#!/usr/bin/env python3
"""ag.py - AmigaVSTRack Fase A2 (06/12/2026) - SkIzZoLFs / LfsCrew

Client NOSTRO del protocollo di AudioGridder 1.2.0 (protocollo versione 13), senza JUCE.
Scritto leggendo i sorgenti di AudioGridder (MIT, Andreas Pohl): Common/Source/Message.hpp,
Server/Source/Server.cpp e Worker.cpp, Plugin/Source/Client.cpp. Nessun codice copiato.

Sul filo viaggiano strutture C++ del Mac (little endian, allineamento naturale):
  HandshakeRequest  64 byte  -> HandshakeResponse 36 byte (porta del "worker")
  poi 4 collegamenti al worker, in quest'ordine: comandi (andata e risposte), comandi dal server, audio, schermo
  messaggio = {int tipo; int lunghezza} + contenuto (JSON, msgpack, numeri...)
  audio: RequestHeader 40 byte + canali float + eventi MIDI {int campione; int lunghezza}+byte + PositionInfo di JUCE
         ResponseHeader 16 byte + canali float + eventi MIDI
"""
import json, os, random, socket, struct, threading, time
import msgpack

PROTOCOLLO = 13

# tipi dei messaggi (Message.hpp)
T_QUIT, T_RESULT, T_PLUGINLIST = 1, 2, 10
T_ADDPLUGIN, T_ADDPLUGINRESULT, T_DELPLUGIN, T_PLUGINSTATUS = 20, 21, 30, 40
T_EDITPLUGIN, T_HIDEPLUGIN, T_SCREENCAPTURE, T_MOUSE = 60, 61, 64, 66
T_KEY = 67
T_PARAMETERS, T_PRESETS = 100, 110
T_GETSETTINGS, T_SETSETTINGS, T_SETTINGS = 70, 71, 72

NOMI_TIPI = {1: "Quit", 2: "Result", 10: "PluginList", 20: "AddPlugin", 21: "AddPluginResult", 30: "DelPlugin",
             40: "PluginStatus", 60: "EditPlugin", 61: "HidePlugin", 64: "ScreenCapture", 100: "Parameters",
             110: "Presets", 111: "Preset", 101: "ParameterValue",
             102: "GetParameterValue", 103: "GetAllParameterValues", 104: "ParameterGesture"}


def leggi_tutto(s, n):
    b = bytearray()
    while len(b) < n:
        p = s.recv(n - len(b))
        if not p:
            raise ConnectionError("il server ha chiuso il collegamento")
        b += p
    return bytes(b)


class AG:
    def __init__(self, host="127.0.0.1", porta=55056, frequenza=47931.0, blocco=256, canali_in=0, canali_out=2,
                 su_immagine=None):
        self.host, self.porta = host, porta
        self.frequenza, self.blocco = frequenza, blocco
        self.canali_in, self.canali_out = canali_in, canali_out
        self.cmd = self.cmd_srv = self.audio = self.schermo = None
        self._lock_cmd = threading.Lock()   # sul collegamento dei comandi scrivono piu' fili (mouse della finestra)
        self.su_immagine = su_immagine  # funzione(larghezza, altezza, scala, byte dell'immagine) per lo schermo del plugin
        self.pos_info = None          # grandezza della PositionInfo di JUCE (si misura, vedi misura_posinfo)

    # ---------- collegamento ----------
    def collega(self):
        s = socket.create_connection((self.host, self.porta), timeout=5)
        cid = random.getrandbits(64)
        attivi = (1 << self.canali_out) - 1 if self.canali_in == 0 else 0xFFFFFFFFFFFFFFFF
        #  version chIn chOut chSC  rate  spb  double pad3 | clientId | flags unused1 pad6 | activeCh | unused2 pad6
        req = struct.pack("<iiiidi?3xQBB6xQH6x", PROTOCOLLO, self.canali_in, self.canali_out, 0,
                          float(self.frequenza), self.blocco, False, cid, 0, 0, attivi, 0)
        assert len(req) == 64
        s.sendall(req)
        r = struct.unpack("<iIi6I", leggi_tutto(s, 36))
        s.close()
        versione, flag, porta_worker = r[0], r[1], r[2]
        print(f"handshake: server protocollo {versione}, flag {flag}, porta del worker {porta_worker}")
        conn = []
        for nome in ("comandi", "comandi dal server", "audio", "schermo"):
            c = socket.create_connection((self.host, porta_worker), timeout=10)
            c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            conn.append(c)
            time.sleep(0.05)      # il worker li accetta uno alla volta, in quest'ordine
        self.cmd, self.cmd_srv, self.audio, self.schermo = conn
        # il server manda messaggi suoi (cambi di parametri, stato del plugin) e immagini: vanno letti sempre,
        # altrimenti i suoi buffer si riempiono e il server si ferma. Per ora si contano e si buttano.
        self.arrivati = {}
        threading.Thread(target=self._svuota, args=(self.cmd_srv, "server"), daemon=True).start()
        if self.su_immagine:
            threading.Thread(target=self._leggi_schermo, daemon=True).start()
        else:
            threading.Thread(target=self._svuota, args=(self.schermo, "schermo"), daemon=True).start()
        return porta_worker

    def _svuota(self, c, nome):
        c.settimeout(None)
        try:
            while True:
                b = c.recv(65536)
                if not b:
                    break
                self.arrivati[nome] = self.arrivati.get(nome, 0) + len(b)
        except OSError:
            pass

    def _leggi_schermo(self):
        """ScreenCapture (64): {int w, h, wPadded, hPadded; double scala; size_t n} 32 byte + immagine compressa
        (WebP se il server usa FFmpeg, PNG o JPEG se usa la cattura 'nativa'). w=0: un altro client ha preso lo schermo."""
        c = self.schermo
        c.settimeout(None)
        try:
            while True:
                tipo, n = struct.unpack("<ii", leggi_tutto(c, 8))
                d = leggi_tutto(c, n) if n > 0 else b""
                self.arrivati["schermo"] = self.arrivati.get("schermo", 0) + 8 + n
                if tipo != T_SCREENCAPTURE or len(d) < 32:
                    continue
                w, h, wp, hp, scala, nb = struct.unpack("<iiiidQ", d[:32])
                self.su_immagine(w, h, wp, hp, scala, d[32:32 + nb])
        except (OSError, ConnectionError):
            pass

    def chiudi(self):
        try:
            if self.cmd: self.nascondi()
        except OSError:
            pass
        try:                              # saluto: il worker del server si chiude in ordine (Worker::handleMessage Quit)
            if self.cmd: self.manda(T_QUIT)
        except OSError:
            pass
        for c in (self.cmd, self.cmd_srv, self.audio, self.schermo):
            try:
                if c: c.close()
            except OSError:
                pass

    # ---------- messaggi ----------
    def manda(self, tipo, dati=b"", s=None):
        with self._lock_cmd:
            (s or self.cmd).sendall(struct.pack("<ii", tipo, len(dati)) + dati)

    def ricevi(self, s=None, attesa=10.0):
        s = s or self.cmd
        s.settimeout(attesa)
        tipo, n = struct.unpack("<ii", leggi_tutto(s, 8))
        return tipo, (leggi_tutto(s, n) if n > 0 else b"")

    @staticmethod
    def binario(d):                      # BinaryPayload: int lunghezza + byte
        n = struct.unpack("<i", d[:4])[0]
        return d[4:4 + n]

    def lista_plugin(self):
        tipo, d = self.ricevi(attesa=30)
        if tipo != T_PLUGINLIST:
            raise RuntimeError(f"aspettavo PluginList, arrivato {NOMI_TIPI.get(tipo, tipo)}")
        return msgpack.unpackb(self.binario(d), raw=False)

    def carica_plugin(self, pid, attesa=60):
        j = json.dumps({"id": pid, "settings": "", "layout": "", "monoChannels": 0}).encode()
        self.manda(T_ADDPLUGIN, struct.pack("<i", len(j)) + j)
        tipo, d = self.ricevi(attesa=attesa)
        if tipo != T_ADDPLUGINRESULT:
            raise RuntimeError(f"aspettavo AddPluginResult, arrivato {NOMI_TIPI.get(tipo, tipo)}")
        ris = json.loads(self.binario(d))
        if not ris.get("success"):
            raise RuntimeError("il server non ha caricato il plugin: " + str(ris.get("err")))
        # poi arrivano i preset e i parametri (si leggono e per ora si mettono da parte)
        altri = []
        for _ in range(2):
            t, dd = self.ricevi(attesa=attesa)
            altri.append(NOMI_TIPI.get(t, t))
        return ris, altri

    def mostra(self, indice=0, canale=0, x=0, y=0):
        """Apre la finestra originale del plugin sullo schermo del Mac (EditPlugin, editplugin_t = 4 int)."""
        self.manda(T_EDITPLUGIN, struct.pack("<iiii", indice, canale, x, y))

    def mouse(self, tipo, x, y, shift=False, ctrl=False, alt=False, rotella=0):
        """Mouse (66), mouseevent_t 28 byte: u8 tipo, 3 vuoti, float x, y (punti dentro la finestra del plugin),
        bool shift, ctrl, alt, 1 vuoto, float deltaX, deltaY, bool isSmooth, 3 vuoti.
        Il server lo fa diventare un VERO evento del mouse del Mac nel punto giusto dello schermo."""
        dy = rotella / 120.0 if rotella else 0.0
        self.manda(T_MOUSE, struct.pack("<B3xff???xff?3x", tipo, float(x), float(y), shift, ctrl, alt, 0.0, dy, False))

    def tasti(self, codici):
        """Key (67), BinaryPayload: int numero di byte + u16 per tasto (codici del Mac, kVK_*; 0x38 Shift, 0x3A Option,
        0x3B Control insieme al tasto). Il server lo fa diventare un tasto vero del Mac (07/12/2026)."""
        d = struct.pack("<%dH" % len(codici), *codici)
        self.manda(T_KEY, struct.pack("<i", len(d)) + d)

    # ---------- stato del plugin (per "Salva config" del rack) ----------
    def leggi_stato(self, attesa=60):
        """GetPluginSettings (70, NumberPayload = indice) -> PluginSettings (72, StringPayload: int + testo).
        Il testo e' quello di AudioGridder (base64 dello stato di JUCE, '|' fra i canali): per noi sono byte opachi."""
        self.manda(T_GETSETTINGS, struct.pack("<i", 0))
        fine = time.monotonic() + attesa
        while True:
            tipo, d = self.ricevi(attesa=max(1.0, fine - time.monotonic()))
            if tipo == T_SETTINGS:
                return self.binario(d) if len(d) >= 4 else b""
            if time.monotonic() > fine:
                raise RuntimeError("il server non ha mandato lo stato del plugin")

    def scrivi_stato(self, dati):
        """SetPluginSettings (71, indice) SUBITO seguito da PluginSettings (72): il server li legge di fila,
        quindi partono insieme (in mezzo non deve entrare un clic del mouse)."""
        a = struct.pack("<ii", T_SETSETTINGS, 4) + struct.pack("<i", 0)
        b = struct.pack("<ii", T_SETTINGS, 4 + len(dati)) + struct.pack("<i", len(dati)) + dati
        with self._lock_cmd:
            self.cmd.sendall(a + b)

    def nascondi(self):
        self.manda(T_HIDEPLUGIN, struct.pack("<i", 0))

    # ---------- audio ----------
    def manda_blocco(self, midi=(), audio_in=None, pos_info=None):
        """Un blocco: chiede al server 'blocco' campioni su canali_out canali, con gli eventi MIDI dati
        (lista di (campione, bytes)). Torna (canali di float, latenza)."""
        self.manda_richiesta(midi, audio_in, pos_info)
        return self.leggi_risposta_audio()

    def manda_richiesta(self, midi=(), audio_in=None, pos_info=None):
        """Solo la richiesta: il motore del MIXER manda a tutti i plugin e POI legge le risposte (lavorano in parallelo).
        audio_in: canali_in canali di 'blocco' float32 little endian, uno dopo l'altro."""
        n_in = 0 if audio_in is None else self.canali_in
        hdr = struct.pack("<iiiii?16s3x", n_in, self.blocco if n_in else 0, self.canali_out, self.blocco,
                          len(midi), False, os.urandom(16))
        assert len(hdr) == 40
        parti = [hdr]
        if n_in:
            parti.append(audio_in)
        for campione, byte in midi:
            parti.append(struct.pack("<ii", campione, len(byte)) + bytes(byte))
        parti.append(b"\0" * (self.pos_info if pos_info is None else pos_info))
        self.audio.sendall(b"".join(parti))

    def leggi_risposta_audio(self, attesa=2.0):
        self.audio.settimeout(attesa)
        canali, campioni, n_midi, latenza = struct.unpack("<iiii", leggi_tutto(self.audio, 16))
        pcm = leggi_tutto(self.audio, canali * campioni * 4)
        for _ in range(n_midi):
            _, n = struct.unpack("<ii", leggi_tutto(self.audio, 8))
            leggi_tutto(self.audio, n)
        return canali, campioni, pcm, latenza

    def misura_posinfo(self, massimo=512):
        """La grandezza della PositionInfo di JUCE non e' scritta da nessuna parte: si misura.
        Si manda l'intestazione (solo MIDI, nessun audio) e poi zeri a gruppi di 8 byte finche' il server risponde."""
        hdr = struct.pack("<iiiii?16s3x", 0, 0, self.canali_out, self.blocco, 0, False, os.urandom(16))
        self.audio.sendall(hdr)
        self.audio.settimeout(0.15)
        mandati = 0
        while mandati < massimo:
            self.audio.sendall(b"\0" * 8)
            mandati += 8
            try:
                primo = self.audio.recv(16, socket.MSG_PEEK)
                if primo:
                    break
            except socket.timeout:
                continue
        else:
            raise RuntimeError("il server non risponde: PositionInfo piu' grande di %d byte?" % massimo)
        self.pos_info = mandati
        self.leggi_risposta_audio()
        return mandati
