#!/usr/bin/env python3
"""manda_sinusoide.py - AmigaVSTRack Fase A1 (06/12/2026) - SkIzZoLFs / LfsCrew

Manda una sinusoide all'Amiga (RackA1) in UDP, 16 bit stereo Big Endian.
Il ritmo lo da' la Vampire: ogni pacchetto FILL dice quanti blocchi ha in coda,
e qui si manda solo quello che manca per tenerla a "obiettivo" blocchi.

  Mac -> Amiga  "ARNE" | seq u16 | frame u16 | PCM (frame*4 byte)
  Amiga -> Mac  "FILL" | ultimo seq u16 | in coda u16 | buchi u32 | suonati u32

Uso: python3 manda_sinusoide.py [--ip 192.168.0.101] [--porta 9000] [--nota 440]
                                [--frame 256] [--obiettivo 5] [--hz 47931] [--durata secondi]
Ctrl+C per finire.
"""
import argparse, array, math, signal, socket, struct, sys, time
signal.signal(signal.SIGTERM, signal.default_int_handler)  # anche kill lo ferma per bene

ap = argparse.ArgumentParser()
ap.add_argument("--ip", default="192.168.0.101")
ap.add_argument("--porta", type=int, default=9000)
ap.add_argument("--nota", type=float, default=440.0, help="frequenza della sinusoide (Hz)")
ap.add_argument("--volume", type=float, default=0.5, help="0..1")
ap.add_argument("--frame", type=int, default=256, help="frame per blocco (uguale a FRAME di RackA1)")
ap.add_argument("--obiettivo", type=int, default=5, help="blocchi da tenere nella coda dell'Amiga")
ap.add_argument("--durata", type=float, default=0, help="secondi, poi si ferma da solo (0 = fino a Ctrl+C)")
ap.add_argument("--hz", type=float, default=3546895 / 74, help="frequenza di Arne (PER 74 = 47931 Hz)")
a = ap.parse_args()

dest = (a.ip, a.porta)
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("", 0))
s.settimeout(0.2)

passo = 2 * math.pi * a.nota / a.hz
fase = 0.0
amp = int(32767 * max(0.0, min(1.0, a.volume)))

def blocco():
    """un blocco di sinusoide, stesso suono a sinistra e a destra, Big Endian"""
    global fase
    v = array.array("h", [0]) * (a.frame * 2)
    for i in range(a.frame):
        x = int(amp * math.sin(fase))
        v[2 * i] = x
        v[2 * i + 1] = x
        fase += passo
    fase %= 2 * math.pi
    if sys.byteorder == "little":
        v.byteswap()
    return v.tobytes()

seq = 0xFFFF            # ultimo numero mandato (il primo sara' 0)
mandati = 0
def manda(n):
    global seq, mandati
    for _ in range(n):
        seq = (seq + 1) & 0xFFFF
        s.sendto(b"ARNE" + struct.pack(">HH", seq, a.frame) + blocco(), dest)
        mandati += 1

print(f"Mando a {a.ip}:{a.porta}: nota {a.nota} Hz, blocchi da {a.frame} frame, "
      f"obiettivo {a.obiettivo} blocchi in coda, Arne a {a.hz:.1f} Hz. Ctrl+C per finire.")
manda(a.obiettivo)
t0 = time.monotonic()
t_stampa = t0
ultimo_fill = t0
fill = 0
coda_min, coda_max = 999, 0
primo = None            # (tempo, suonati) per misurare il ritmo dell'Amiga con l'orologio del Mac
ult = None
buchi = suonati = coda = 0
try:
    while True:
        try:
            p, _ = s.recvfrom(64)
        except socket.timeout:
            p = None
        ora = time.monotonic()
        if a.durata and ora - t0 >= a.durata:
            raise KeyboardInterrupt
        if p and len(p) >= 16 and p[:4] == b"FILL":
            ultimo_seq, coda, buchi, suonati = struct.unpack(">HHII", p[4:16])
            fill += 1
            ultimo_fill = ora
            in_volo = (seq - ultimo_seq) & 0xFFFF
            if in_volo > 1000:      # numeri strani (RackA1 ripartito): si riparte
                in_volo = 0
            serve = a.obiettivo - coda - in_volo
            if serve > 0:
                manda(serve)
            coda_min, coda_max = min(coda_min, coda), max(coda_max, coda)
            if suonati > 0:
                if primo is None:
                    primo = (ora, suonati)
                ult = (ora, suonati)
        elif ora - ultimo_fill > 1.0:
            # l'Amiga non risponde (non ancora partito, o pacchetti persi): riprova
            manda(a.obiettivo)
            ultimo_fill = ora
        if ora - t_stampa >= 5:
            t_stampa = ora
            ritmo = ""
            if primo and ult and ult[0] > primo[0]:
                hz = (ult[1] - primo[1]) * a.frame / (ult[0] - primo[0])
                ritmo = f"  Amiga suona a ~{hz:.0f} Hz"
            print(f"[{ora - t0:6.0f}s] mandati {mandati}  FILL {fill}  coda {coda} (min {coda_min} max {coda_max})"
                  f"  suonati {suonati}  BUCHI {buchi}{ritmo}", flush=True)
            coda_min, coda_max = 999, 0
except KeyboardInterrupt:
    print(f"\nFine: mandati {mandati} blocchi, FILL ricevuti {fill}, suonati {suonati}, buchi {buchi}")
