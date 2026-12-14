"""Conta i buchi e i blocchi lenti nel log del Bridge (~/Library/Logs/AmigaVSTBridge/bridge.log)."""
import re, sys, os
p = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/Library/Logs/AmigaVSTBridge/bridge.log")
L = open(p).read().splitlines()
prev = {}; tot = {}; spike = []; n = 0
for l in L:
    if 'slot, rete' not in l: continue
    n += 1
    mx = float(re.search(r'max ([\d.]+) ms', l).group(1))
    out = []
    for m in re.finditer(r'Arne (\d+): coda (\d+) buchi (\d+)', l):
        k, b = m.group(1), int(m.group(3)); d = b - prev.get(k, b); prev[k] = b
        if d > 0: tot[k] = tot.get(k, 0) + d; out.append(f'Arne{k} +{d}')
    if mx > 40 or out: spike.append(f'{l[:8]} blocco max {mx:.0f} ms {" ".join(out)}')
print(f'{n} righe da 5 s ({n*5/60:.0f} min). buchi nuovi per canale: {tot}. momenti con blocco >40 ms o buchi: {len(spike)}')
for s in spike: print(' ', s)
