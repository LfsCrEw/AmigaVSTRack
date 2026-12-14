#!/usr/bin/env python3
"""manda_cubase.py - AmigaVSTRack Fase A1b (06/12/2026) - SkIzZoLFs / LfsCrew

Prende l'audio da un ingresso del Mac (default "MMAudio Device": in Cubase mettere l'uscita
su MMAudio Device) e lo manda a RackA1 sull'Amiga, con lo stesso protocollo del mandasinusoide.

Due orologi diversi: il Mac a 48000 Hz, Arne a 47931 Hz. Per non accumulare ritardo
il suono passa da un ricampionatore semplice (interpolazione lineare) con il rapporto
corretto piano piano in base a quanto audio aspetta nella coda del Mac.
(Prova: nel Bridge vero si usera' un ricampionatore buono, es. r8brain MIT.)

Uso: python3 manda_cubase.py [--ip 192.168.0.101] [--dispositivo MMAudio] [--obiettivo 8] [--durata s]
"""
import argparse, signal, socket, struct, sys, threading, time
import numpy as np
import sounddevice as sd
signal.signal(signal.SIGTERM, signal.default_int_handler)

ap = argparse.ArgumentParser()
ap.add_argument("--ip", default="192.168.0.101")
ap.add_argument("--porta", type=int, default=9000)
ap.add_argument("--dispositivo", default="MMAudio Device")
ap.add_argument("--sr", type=int, default=0, help="frequenza dell'ingresso del Mac (0 = quella del dispositivo)")
ap.add_argument("--frame", type=int, default=256)
ap.add_argument("--obiettivo", type=int, default=8)
ap.add_argument("--guadagno", type=float, default=1.0)
ap.add_argument("--durata", type=float, default=0)
ap.add_argument("--hz", type=float, default=3546895 / 74)
a = ap.parse_args()
if not a.sr:
    a.sr = int(sd.query_devices(a.dispositivo, "input")["default_samplerate"])

# ---- coda del Mac: l'audio che arriva da Cubase ----
blocca = threading.Lock()
fifo = np.zeros((0, 2), dtype=np.float32)
conta = {"tagli": 0, "vuoti": 0, "avvisi": 0, "entrati": 0}
def arriva(indata, frames, t, status):
    global fifo
    with blocca:
        if status: conta["avvisi"] += 1
        conta["entrati"] += frames
        fifo = np.concatenate((fifo, indata[:, :2].copy()))
        if len(fifo) > a.sr:                 # piu' di 1 s: qualcosa e' fermo, si butta il vecchio
            fifo = fifo[-a.sr // 10:]
            conta["tagli"] += 1

FIFO_OBIETTIVO = 4096                         # campioni da tenere nella coda del Mac (~93 ms a 44100): i blocchi partono a gruppi
base = a.sr / a.hz                            # 1,00144: quanti campioni Mac per un campione Arne
pos = 0.0                                     # posizione frazionaria nella fifo
correzione = 1.0
integrale = 0.0
def blocco():
    global fifo, pos, correzione, integrale
    with blocca:
        livello = len(fifo)
        # correzione lenta: coda troppo piena -> si consuma un filo piu' in fretta
        # correzione "integrale": finche' la coda e' sopra (o sotto) l'obiettivo il rapporto continua a spostarsi,
        # cosi' trova da solo la differenza vera fra i due orologi (prima versione: solo proporzionale, la coda saliva)
        err = (livello - FIFO_OBIETTIVO) / FIFO_OBIETTIVO
        integrale = min(0.01, max(-0.01, integrale + 0.000002 * err))
        correzione = 1.0 + integrale + 0.002 * err          # parte fissa (orologi) + spinta per rientrare
        correzione = min(1.01, max(0.99, correzione))
        passo = base * correzione
        serve = int(pos + passo * a.frame) + 2
        if livello < serve:                   # non c'e' abbastanza audio: silenzio
            out = np.zeros((a.frame, 2), dtype=np.float32)
            conta["vuoti"] += 1
        else:
            idx = pos + passo * np.arange(a.frame)
            i0 = idx.astype(np.int64); f = (idx - i0)[:, None]
            out = fifo[i0] * (1 - f) + fifo[i0 + 1] * f
            pos = pos + passo * a.frame
            via = int(pos)
            fifo = fifo[via:]
            pos -= via
    pcm = np.clip(out * a.guadagno * 32767.0, -32768, 32767).astype(">i2")
    return pcm.tobytes(), livello

dest = (a.ip, a.porta)
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("", 0)); s.settimeout(0.2)
seq = 0xFFFF; mandati = 0; ultimo_livello = 0
def manda(n):
    global seq, mandati, ultimo_livello
    for _ in range(n):
        seq = (seq + 1) & 0xFFFF
        dati, ultimo_livello = blocco()
        s.sendto(b"ARNE" + struct.pack(">HH", seq, a.frame) + dati, dest)
        mandati += 1

ingresso = sd.InputStream(device=a.dispositivo, samplerate=a.sr, channels=2, dtype="float32",
                          blocksize=256, callback=arriva)
ingresso.start()
print(f"Ascolto '{a.dispositivo}' a {a.sr} Hz e mando a {a.ip}:{a.porta} (Arne {a.hz:.1f} Hz). Ctrl+C per finire.")
time.sleep(0.05)
manda(a.obiettivo)
t0 = t_stampa = ultimo_fill = time.monotonic()
fill = 0; buchi = suonati = coda = 0; coda_min, coda_max = 999, 0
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
            fill += 1; ultimo_fill = ora
            in_volo = (seq - ultimo_seq) & 0xFFFF
            if in_volo > 1000: in_volo = 0
            serve = a.obiettivo - coda - in_volo
            if serve > 0: manda(serve)
            coda_min, coda_max = min(coda_min, coda), max(coda_max, coda)
        elif ora - ultimo_fill > 1.0:
            manda(a.obiettivo); ultimo_fill = ora
        if ora - t_stampa >= 5:
            t_stampa = ora
            print(f"[{ora - t0:6.0f}s] mandati {mandati}  coda Amiga {coda} (min {coda_min} max {coda_max})"
                  f"  BUCHI {buchi}  | coda Mac {ultimo_livello}  corr {correzione:.5f}"
                  f"  entrati {conta['entrati']}  vuoti {conta['vuoti']} tagli {conta['tagli']} avvisi {conta['avvisi']}", flush=True)
            coda_min, coda_max = 999, 0
except KeyboardInterrupt:
    print(f"\nFine: mandati {mandati}, suonati {suonati}, buchi {buchi}")
finally:
    ingresso.stop(); ingresso.close()
