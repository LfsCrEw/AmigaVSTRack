#!/usr/bin/env python3
"""leggi_diario.py - Amiga VST Rack: misura il ritmo delle note dal diario del Bridge (diario_note.txt).
Note della stessa riga di OctaMED = arrivate entro 3 ms. Fra una riga e l'altra: quanto balla il tempo."""
import os, statistics, sys
f = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "diario_note.txt")
r = [l.split("\t") for l in open(f) if l.count("\t") == 4]
t = [float(x[0]) for x in r]
print(f"{len(t)} note, strade: {sorted(set(x[4].strip() for x in r))}, canali: {sorted(set(int(x[1]) for x in r))}")
gruppi, g = [], [t[0]] if t else []
for a in t[1:]:
    if a - g[0] <= 0.003: g.append(a)
    else: gruppi.append(g); g = [a]
if g: gruppi.append(g)
larg = [1000 * (x[-1] - x[0]) for x in gruppi if len(x) > 1]
print(f"{len(gruppi)} momenti; accordi (piu' note insieme): {len(larg)}, distanza max fra note dello stesso accordo {max(larg) if larg else 0:.1f} ms")
d = [1000 * (b[0] - a[0]) for a, b in zip(gruppi, gruppi[1:]) if b[0] - a[0] < 1.0]
if len(d) > 4:
    passo = statistics.median(d)
    err = [x - passo * round(x / passo) for x in d if round(x / passo) >= 1]
    print(f"passo piu' comune {passo:.1f} ms; scarto dal passo: medio {statistics.mean(abs(e) for e in err):.1f} ms, "
          f"95% sotto {sorted(abs(e) for e in err)[int(len(err) * 0.95)]:.1f} ms, max {max(abs(e) for e in err):.1f} ms")
