#!/usr/bin/env python3
"""Finta Amiga + finto AudioGridder: prova il Bridge intero in locale, su porte che non toccano quelle vere.
uso: finti.py <programma bridge> [wine <finta AudioGridderServer.exe>]   (circa 40 s); PORTE=n sposta tutte le porte di n"""
import socket, struct, threading, time, sys, os, subprocess, tempfile, array, json, math
FREQ = 3546895/74; B = 256
REGIA, FIN, SUONO, AG, OPER = [x + int(os.environ.get('PORTE', 0)) for x in (19003, 19002, 19100, 25056, 25088)]
WINE = sys.argv[2:3]
male = 0
def ok(c, t):
    global male
    if not c: male += 1
    print(("ok  " if c else "NO  ") + t, flush=True)
def tutto(s, n):
    b = bytearray()
    while len(b) < n:
        x = s.recv(n-len(b))
        if not x: raise EOFError
        b += x
    return bytes(b)
def tcp(porta):
    s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(("127.0.0.1", porta)); s.listen(16); return s
def filo(f, *a): threading.Thread(target=f, args=a, daemon=True).start()

# ---------------- finto AudioGridder ----------------
class P: pass
plugin = []; posizioni = []; eventi = []
def ms(s): s = s.encode(); return (bytes([0xA0 | len(s)]) if len(s) < 32 else bytes([0xD9, len(s)])) + s
def lista():
    v = [("VST3-Sint-1", "Sint", "Ditta", "VST3", 1), ("VST3-Eco-2", "Eco", "Ditta", "VST3", 0), ("VST-Alfa-3", "Alfa", "Zeta", "VST", 1)]
    r = bytes([0x81]) + ms("plugins") + bytes([0x90 | len(v)])
    for i, n, c, t, s in v: r += bytes([0x85]) + ms("id") + ms(i) + ms("name") + ms(n) + ms("company") + ms(c) + ms("type") + ms(t) + ms("isInstrument") + bytes([0xC3 if s else 0xC2])
    return r
def bin_(b): return struct.pack("<i", len(b)) + b
def ag_comandi(p):
    s = p.c[0]
    def m(t, d): s.sendall(struct.pack("<ii", t, len(d)) + d)
    try:
        m(10, bin_(lista()))
        while True:
            t, n = struct.unpack("<ii", tutto(s, 8)); d = tutto(s, n)
            eventi.append((p, t, d))
            if t == 20:
                j = json.loads(d[4:]); p.pid = j["id"]; time.sleep(0.2)
                if "Rotto" in p.pid: m(21, bin_(json.dumps({"success": False, "err": "file \"manca\""}).encode())); continue
                m(21, bin_(json.dumps({"success": True, "err": "", "latency": p.lat()}).encode())); m(22, bin_(b"")); m(23, bin_(b""))
            elif t == 60:                           # misura del plugin, come la prima immagine del server
                d = struct.pack("<4idQ", 400, 300, 400, 300, 1.0, 4) + b"boh!"; p.c[3].sendall(struct.pack("<ii", 64, len(d)) + d)
            elif t == 70: m(72, bin_(p.stato))
            elif t == 71:
                t, n = struct.unpack("<ii", tutto(s, 8)); p.stato = tutto(s, n)[4:]
            elif t == 1: return
    except (EOFError, OSError): pass
def ag_audio(p):
    s = p.c[2]; coda = [0.0]*600
    try:
        while True:
            cin, nin, cout, nout, nm = struct.unpack("<5i", tutto(s, 40)[:20])
            x = array.array("f", tutto(s, cin*nin*4)) if cin else None
            note = []
            for _ in range(nm):
                q, l = struct.unpack("<ii", tutto(s, 8)); note.append((q, tutto(s, l)))
            pos = tutto(s, 104)
            if getattr(p, "muori", False): p.c[2].close(); return
            if p.pid and "Sint" in p.pid: posizioni.append((time.monotonic(), struct.unpack("<d", pos[64:72])[0], struct.unpack("<d", pos[48:56])[0], pos[97] & 8))
            if x is None:
                y = [0.0]*B
                for q, n in note:
                    if n[0] & 0xF0 == 0x90 and n[2]: y[q] = n[2]/127*0.8; p.note.append((time.monotonic(), q, n))
                out = array.array("f", y + y)
            else:                                   # eco: ritardo di 100 campioni dichiarato, meta' volume
                coda = coda[-100:] + [v*0.5 for v in x[:B]]
                y = coda[:B]; out = array.array("f", y + y)
            s.sendall(struct.pack("<4i", 2, B, 0, p.lat()) + out.tobytes())
    except (EOFError, OSError): pass
def ag_server():
    g = tcp(AG); porta = OPER
    while True:
        c, _ = g.accept()
        try: h = tutto(c, 64)
        except (EOFError, OSError): c.close(); continue
        ver, ci, co = struct.unpack("<iii", h[:12]); fr, n = struct.unpack("<di", h[16:28])
        p = P(); p.ci = ci; p.fr = fr; p.n = n; p.ver = ver; p.pid = ""; p.stato = b"STATO" + bytes(range(256))*300; p.note = []
        p.lat = lambda p=p: 100 if "Eco" in p.pid else 0
        l = tcp(porta); c.sendall(struct.pack("<iii", ver, 0, porta) + bytes(24)); c.close(); porta += 1
        p.c = [l.accept()[0] for _ in range(4)]; l.close()
        plugin.append(p); filo(ag_comandi, p); filo(ag_audio, p)

# ---------------- finto RackA1 ----------------
class RackA1:
    def __init__(s, ch):
        s.ch = ch; s.u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.u.bind(("127.0.0.1", SUONO+ch)); s.u.settimeout(0.001)
        s.coda = {}; s.primo = None; s.ultimo = 0; s.buchi = 0; s.suonati = 0; s.da = None; s.muto_fino = 0; s.onda = []; s.avviato = False; s.ric = 0; s.strani = 0
        filo(s.gira)
    def gira(s):
        pr = None
        while True:
            try:
                while True:
                    d, s.da = s.u.recvfrom(4096)
                    if d[:4] != b"ARNE" or len(d) != 8+B*4 or struct.unpack(">H", d[6:8])[0] != B: s.strani += 1; continue
                    s.coda[struct.unpack(">H", d[4:6])[0]] = d[8:]; s.ric += 1
                    if pr is None: pr = time.monotonic() + 0.02; s.ultimo = (struct.unpack(">H", d[4:6])[0]-1) & 0xFFFF
                    if len(s.coda) > 100: break
            except socket.timeout: pass
            ora = time.monotonic()
            while pr and ora >= pr:
                pr += B/FREQ; q = (s.ultimo+1) & 0xFFFF
                if q in s.coda:
                    d = s.coda.pop(q); s.ultimo = q; s.suonati += 1; s.onda.append((pr, d))
                else: s.buchi += 1
                if ora > s.muto_fino and s.da:
                    s.u.sendto(b"FILL" + struct.pack(">HHIIIIIIII", s.ultimo, len(s.coda), s.buchi, s.suonati, 0, 0, 0, 1200, 300, 800), s.da)
    def impulsi(s, dal):
        r = []
        for t, d in s.onda:
            if t < dal: continue
            a = array.array("h", d); a.byteswap()
            for i in range(0, len(a), 2):
                if abs(a[i]) > 300: r.append((t + i/2/FREQ, a[i]))
        return r

# ---------------- finto VSTRack + RackFinestra ----------------
ric = []; lk = threading.Lock()
def leggi(s):
    try:
        while True:
            h = tutto(s, 8); d = tutto(s, struct.unpack(">I", h[4:])[0])
            with lk: ric.append((time.monotonic(), h[:4].decode(), d))
    except (EOFError, OSError): pass
def msg(t, d=b""): return t.encode() + struct.pack(">I", len(d)) + d
def aspetta(f, sec=6):
    fine = time.monotonic()+sec
    while time.monotonic() < fine:
        with lk: l = list(ric)
        for x in l:
            if f(x): return x
        time.sleep(0.02)
def slot(n, st): return lambda x: x[1] == "SLOT" and x[2][0] == n and x[2][1] == st
def scorda():
    with lk: ric.clear()

def mouse(f):
    def m(*a): f.sendall(msg("MOUS", struct.pack(">BBHHh", *a)))
    m(1, 0, 120, 80, 0); time.sleep(0.2); m(3, 0, 130, 90, 0); time.sleep(0.1); m(2, 0, 131, 91, 0); time.sleep(0.6)
    m(10, 0, 50, 60, 120); m(4, 0, 30, 40, 0); m(5, 0, 30, 40, 0)
    for v in ((0, 65, 0), (0, 0xE8, 0), (1, 10, 0), (0, 99, 8)): f.sendall(msg("TAST", bytes(v)))
    f.settimeout(0.1); fine = time.monotonic()+1.5
    while time.monotonic() < fine:
        try: f.recv(65536)
        except OSError: pass
    f.settimeout(5)
    if not WINE: return
    t = open(registro).read().split("\n"); print("plugin finto:", t)
    ok("giu 120 80" in t and "trascina 130 90" in t and "su 131 91" in t, "clic e trascinamento nel punto giusto")
    ok("rotella 120 0" in t and "destro 30 40" in t, "rotella e tasto destro")
    ok("testo 65 0" in t and "testo 232 0" in t and "tasto 37 0" in t and "tasto 67 1" in t, "tasti: A, e accentata, freccia, Amiga+C -> Ctrl+C")

if __name__ == "__main__":
    filo(ag_server); lfin = tcp(FIN)
    dati = tempfile.mkdtemp(); amb = dict(os.environ, BRIDGE_DATI=dati)
    registro = dati + "/plugin.txt"
    if WINE: subprocess.Popen([WINE[0], sys.argv[3], "Z:" + registro], stderr=subprocess.DEVNULL)
    cmd = WINE + [sys.argv[1], "--porta-regia", REGIA, "--porta-finestra", FIN, "--base-suono", SUONO, "--porta-ag", AG, "--amiga", "127.0.0.1", "--lingua", "italiano"] + (["--chiudi-dopo", 50] if WINE else [])
    pr = subprocess.Popen([str(x) for x in cmd], env=amb, stderr=open(dati+"/err.txt", "wb"))
    s = None
    for _ in range(150):
        try: s = socket.create_connection(("127.0.0.1", REGIA)); break
        except OSError: time.sleep(0.2)
    ok(s is not None, "la regia risponde"); filo(leggi, s)
    note = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    def midi(*b): note.sendto(b"MIDI" + bytes(b), ("127.0.0.1", REGIA))
    x = aspetta(lambda x: x[1] == "SERV"); ok(x and x[2][1:].split(b"\0")[0] == b"1.0yW6", "SERV con la versione: %r" % (x and x[2]))
    s.sendall(msg("ELEN") + msg("ELEF"))
    x = aspetta(lambda x: x[1] == "PFIN"); y = aspetta(lambda x: x[1] == "EFIN"); ok(x and x[2] == b"\0\2" and y and y[2] == b"\0\1", "elenco: 2 strumenti, 1 effetto")
    pl = [x[2] for x in ric if x[1] == "PLUG"]; ok(pl[0][4:] == b"VST-Alfa-3\0Alfa\0Zeta" and pl[1][2] == 0, "PLUG: ordine e formato")
    s.sendall(msg("RISE", bytes([0x88])) + msg("TEMP", struct.pack(">HBB", 1200, 0, 1)))
    r13, r5 = RackA1(13), RackA1(5)
    s.sendall(msg("CARI", bytes([0, 1, 13, 100]) + b"VST3-Sint-1\0"))
    ok(aspetta(slot(0, 1)), "slot 0 si carica"); ok(aspetta(slot(0, 2)), "slot 0 pronto"); x = aspetta(lambda x: x[1] == "CANA" and x[2] != b"\0\0"); ok(x and x[2] == b"\x20\0", "CANA = canale 13")
    p0 = [p for p in plugin if p.pid == "VST3-Sint-1"][-1]; ok(p0.ver == 13 and abs(p0.fr-FREQ) < 1e-6 and p0.n == B, "handshake: protocollo, frequenza, blocco")
    s.sendall(msg("CARI", bytes([3, 1, 14, 100]) + b"VST3-Rotto-9\0")); x = aspetta(slot(3, 3)); ok(x and b"manca" in x[2], "plugin rotto -> errore con il motivo"); s.sendall(msg("TOGL", b"\3"))
    time.sleep(2)
    t0 = time.monotonic(); tn = []
    for k in range(16): midi(0x90, 60+k, 100); tn.append(time.monotonic()); time.sleep(0.0917)
    time.sleep(0.6)
    im = r13.impulsi(t0); ok(len(im) == 16, "16 note -> %d impulsi sul canale 13" % len(im))
    if len(im) == 16:
        d = [i[0]-t for i, t in zip(im, tn)]; ok(max(d)-min(d) < 0.006, "ritardo nota->suono %.1f ms, ballo %.2f ms" % (sum(d)/16*1000, (max(d)-min(d))*1000))
        ok(abs(im[0][1] - 100/127*0.8*32767) < 3, "ampiezza esatta")
    ok(r13.buchi < 3 and r13.strani == 0, "buchi %d, pacchetti strani %d" % (r13.buchi, r13.strani)); x = aspetta(lambda x: x[1] == "LEDM"); ok(x and x[2] == b"\0\1", "LED MIDI slot 0")
    midi(0x93, 60, 100); time.sleep(0.2); ok(len(p0.note) == 16, "canale MIDI 4 non arriva allo slot sul canale 1")
    # l'Amiga tace 250 ms: il Bridge continua da solo
    b0 = r13.buchi; r13.muto_fino = time.monotonic()+0.25; time.sleep(0.6); ok(r13.buchi - b0 == 0, "FILL fermi 250 ms: %d buchi" % (r13.buchi-b0))
    # clock MIDI 140
    scorda(); midi(0xFA); t = time.monotonic()
    for k in range(24*6):
        while time.monotonic() < t + k*60/140/24: time.sleep(0.0005)
        midi(0xF8)
    x = aspetta(lambda x: x[1] == "TEMR" and x[2] == struct.pack(">HB", 1400, 7), 3); ok(x, "TEMR 140 BPM esterno in play")
    ok(abs(posizioni[-1][1]-140) < 0.01, "BPM al plugin %.2f" % posizioni[-1][1]); midi(0xFC)
    # MIXER: riga 1 prende il 13 con Eco (latenza 100), esce sul 5
    s.sendall(msg("CARI", bytes([16, 0, 0, 100]) + b"VST3-Eco-2\0")); ok(aspetta(slot(16, 2)), "effetto pronto")
    s.sendall(msg("MIXR", bytes([0, 13, 5, 100, 0, 1, 13, 1]))); time.sleep(1.5); t0 = time.monotonic(); midi(0x90, 70, 100); time.sleep(0.6)
    a, b = r5.impulsi(t0), r13.impulsi(t0); ok(len(a) == 1 and len(b) == 0 and abs(a[0][1]-100/127*0.4*32767) < 3, "MIXER: suono sul 5 a meta' volume, 13 zitto (%d/%d)" % (len(a), len(b)))
    s.sendall(msg("MIXR", bytes([0, 13, 5, 100, 0, 0, 13, 1]))); time.sleep(1.5); t0 = time.monotonic(); midi(0x90, 71, 100); time.sleep(0.6)
    a, b = r5.impulsi(t0), r13.impulsi(t0); ok(len(a) == 1 and len(b) == 1 , "MIXER senza zitto: tutti e due")
    s.sendall(msg("MIXR", bytes([0, 0, 5, 100, 0, 0, 0, 0])))
    # stato
    scorda(); s.sendall(msg("LEGG", b"\0")); aspetta(lambda x: x[1] == "SPEZ" and x[2][1]); st = b"".join(x[2][2:] for x in ric if x[1] == "SPEZ"); ok(st == p0.stato, "stato letto a pezzi: %d byte" % len(st))
    n = bytes(reversed(st))
    for i in range(0, len(n), 30000): s.sendall(msg("SCRI", bytes([0, i+30000 >= len(n)]) + n[i:i+30000]))
    time.sleep(0.5); ok(p0.stato == n, "stato riscritto uguale")
    # finestra
    s.sendall(msg("GUI ", b"\0")); lfin.settimeout(5); f, _ = lfin.accept(); f.settimeout(1); w = None; q = 0; nr = 0; f.sendall(msg("CAPA", b"\1")); fine = time.monotonic()+2.5
    while time.monotonic() < fine:
        try: h = tutto(f, 8)
        except TimeoutError: break
        d = tutto(f, struct.unpack(">I", h[4:])[0])
        if h[:4] == b"WIND": w = struct.unpack(">HH", d[:4]) + (d[4:],)
        q += h[:4] == b"QFIN"; nr += h[:4] == b"RECT"
    # in Wine senza schermo le finestre degli altri programmi si fotografano nere: una sola immagine, ferma (il disegno lo prova foto_prova.cpp)
    x = aspetta(lambda x: x[1] == "AVVI" and b"amministratore" in x[2], 1); ok(bool(x) == ("ALTO" in os.environ), "avviso sull'Amiga per il server da amministratore: %r" % (x and x[2]))
    ok(w == (400, 300, b"Sint") and (q > 10 or WINE and q), "finestra: %r, %d immagini, %d rettangoli in 2,5 s" % (w, q, nr))
    mouse(f); f.sendall(msg("CHIU"))
    time.sleep(0.5); ok(any(t == 60 for p, t, d in eventi if p is p0) and any(t == 61 for p, t, d in eventi if p is p0), "finestra mostrata e nascosta sul server")
    # registrazione
    s.sendall(msg("REGI", bytes([1, 0, 0]) + (("Z:" if WINE else "") + dati + "/reg").encode() + b"\0")); time.sleep(0.5); midi(0x90, 60, 127); time.sleep(1.5); s.sendall(msg("REGI", bytes([0, 0, 0]))); x = aspetta(lambda x: x[1] == "REGS" and x[2][0] == 0)
    try:
        wv = open(dati + "/reg/" + os.listdir(dati + "/reg")[0], "rb").read(); ok(wv[:4] == b"RIFF" and struct.unpack("<I", wv[40:44])[0] == len(wv)-44 and any(wv[44:]), "WAV di %d byte" % len(wv))
    except Exception as e: ok(False, "registrazione: %r %r" % (e, x))
    # un plugin che muore
    scorda(); p0.muori = True; x = aspetta(slot(0, 3)); ok(x, "plugin morto -> slot in errore, il Bridge resta su")
    # il rack torna
    s.close(); time.sleep(0.7); s = socket.create_connection(("127.0.0.1", REGIA)); scorda(); filo(leggi, s); s.sendall(msg("STAT")); ok(aspetta(lambda x: x[1] == "SLOT" and x[2][0] == 27), "rack ricollegato, 28 slot")
    s.sendall(msg("XXXX", b"abc") + msg("CARI", b"\xff") + msg("MIXR") + msg("IMPO", b"\0")); time.sleep(0.3); ok(pr.poll() is None, "messaggi sconosciuti o monchi: ancora vivo")
    if not WINE: pr.terminate()
    pr.wait(60)
    ok(pr.returncode == 0 and (not WINE or any(t == 1 for p, t, d in eventi)), "chiusura pulita, plugin scaricati (esito %r)" % pr.returncode)
    e = open(dati+"/err.txt").read(); brutto = [r for r in e.splitlines() if "Sanitizer" in r or "runtime error" in r]
    ok(not brutto, "nessun errore di memoria/thread: %s" % brutto[:5]); print("dati:", dati, "\n%d sbagliati" % male); sys.exit(male != 0)
