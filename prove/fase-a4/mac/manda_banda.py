#!/usr/bin/env python3
"""manda_banda.py - AmigaVSTRack Fase A4, prova 1 (06/12/2026) - SkIzZoLFs / LfsCrew
Manda dati in TCP a BandaTCP sull'Amiga il piu' in fretta possibile (o a un ritmo fisso)
per misurare quanti KB/s regge Miami verso la Vampire.

Uso: python3 manda_banda.py [--ip 192.168.0.101] [--porta 9001] [--secondi 15] [--pezzo 65536] [--kbs 0]
"""
import argparse, os, signal, socket, time
signal.signal(signal.SIGTERM, signal.default_int_handler)
ap = argparse.ArgumentParser()
ap.add_argument("--ip", default="192.168.0.101")
ap.add_argument("--porta", type=int, default=9001)
ap.add_argument("--secondi", type=float, default=15)
ap.add_argument("--pezzo", type=int, default=65536, help="byte per send()")
ap.add_argument("--kbs", type=float, default=0, help="limite KB/s (0 = il piu' veloce possibile)")
ap.add_argument("--nodelay", action="store_true")
a = ap.parse_args()

dati = os.urandom(a.pezzo)          # dati casuali: come immagini gia' compresse
s = socket.create_connection((a.ip, a.porta), timeout=5)
if a.nodelay:
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
print(f"Collegato a {a.ip}:{a.porta}, mando per {a.secondi} s a pezzi da {a.pezzo} byte"
      + (f", limite {a.kbs} KB/s" if a.kbs else ", al massimo"))
t0 = t_st = time.monotonic(); tot = fin = 0
try:
    while True:
        ora = time.monotonic()
        if ora - t0 >= a.secondi:
            break
        if a.kbs:
            dovuti = a.kbs * 1024 * (ora - t0)
            if tot > dovuti:
                time.sleep(min(0.01, (tot - dovuti) / (a.kbs * 1024)))
                continue
        s.sendall(dati)
        tot += len(dati); fin += len(dati)
        if ora - t_st >= 2:
            print(f"  mac: {fin / 1024 / (ora - t_st):7.1f} KB/s  (totale {tot // 1024} KB)", flush=True)
            fin = 0; t_st = ora
except KeyboardInterrupt:
    pass
s.close()
dt = time.monotonic() - t0
print(f"Fine: {tot // 1024} KB in {dt:.1f} s = {tot / 1024 / dt:.1f} KB/s (visto dal Mac, comprende i buffer di rete)")
