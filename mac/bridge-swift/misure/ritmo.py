"""ritmo.py - Amiga VST Rack (08/12/2026) - SkIzZoLFs / LfsCrew
Confronta le note di un modulo OctaMED (MMD0/MMD1/MMD2) con il diario delle note del Bridge:
  python3 ritmo.py modulo.med [diario_note.txt]
Per ogni ascolto (pause > 0,7 s lo dividono): note agganciate al modulo, scarto dal ritmo perfetto
(medio, 95%, massimo, quante oltre 20 ms) e scatti fra note vicine.
Nota MIDI = nota MED - 1 (provato sul modulo mmazziaama, 08/12/2026)."""
import struct, sys, os

def leggi_modulo(p):
    b = open(p, 'rb').read()
    u16 = lambda o: struct.unpack('>H', b[o:o+2])[0]; u32 = lambda o: struct.unpack('>I', b[o:o+4])[0]
    tipo = b[:4].decode('latin-1'); song = u32(8); blk = u32(16)
    midich = [b[song + i*8 + 4] for i in range(63)]
    nb = u16(song + 504); sl = u16(song + 506)
    if tipo in ('MMD2', 'MMD3'):
        pst = u32(song + 508); sect = u32(song + 512); nps = u16(song + 522)
        seqs = []
        for k in range(nps):
            q = u32(pst + 4*k); L = u16(q + 40); seqs.append([u16(q + 42 + 2*j) for j in range(L)])
        ordine = [x for s in [u16(sect + 2*j) for j in range(sl)] for x in seqs[s] if x < 0x8000]
    else:
        ordine = list(b[song + 508:song + 508 + sl])
    blocchi = []
    for k in range(nb):
        o = u32(blk + 4*k); righe = []
        if tipo == 'MMD0':
            nt, nl, d = b[o], b[o+1] + 1, o + 2
            for r in range(nl):
                riga = []
                for t in range(nt):
                    x = b[d:d+3]; d += 3
                    riga.append((x[0] & 0x3f, ((x[0] & 0x80) >> 3) | ((x[0] & 0x40) >> 1) | (x[1] >> 4)))
                righe.append(riga)
        else:
            nt, nl, d = u16(o), u16(o+2) + 1, o + 8
            for r in range(nl):
                riga = []
                for t in range(nt):
                    x = b[d:d+4]; d += 4; riga.append((x[0] & 0x7f, x[1] & 0x3f))
                righe.append(riga)
        blocchi.append(righe)
    att, g = [], 0
    for bl in ordine:
        for riga in blocchi[bl]:
            for n, i in riga:
                if n and i and midich[i-1]: att.append((g, n - 1))
            g += 1
    return att, g

def main():
    att, G = leggi_modulo(sys.argv[1])
    dp = sys.argv[2] if len(sys.argv) > 2 else os.path.expanduser("~/Library/Logs/AmigaVSTBridge/diario_note.txt")
    d = [l.split('\t') for l in open(dp) if l.strip()]
    t = [float(x[0]) for x in d]; n = [int(x[2]) for x in d]
    print(f'modulo: {len(att)} note MIDI in {G} righe; diario: {len(d)} note in {t[-1]-t[0]:.0f} s')
    inizi = [0] + [i for i in range(1, len(n)) if t[i] - t[i-1] > 0.7] + [len(n)]
    tutti = []; senza = 0
    for a, b in zip(inizi, inizi[1:]):
        if b - a < 30: continue
        st = next((s for s in range(len(att)) if all(att[(s+k) % len(att)][1] in
                   [n[a+k+o] for o in (-2, -1, 0, 1, 2) if a <= a+k+o < b] for k in range(20))), None)
        if st is None: print(f'  ascolto di {b-a} note: non agganciato al modulo'); continue
        j = st; pts = []
        for i in range(a, b):
            for q in range(j, j + 6):
                if att[q % len(att)][1] == n[i]:
                    pts.append(((q // len(att)) * G + att[q % len(att)][0], t[i]))
                    j = q + 1 if q >= j + 3 else (j + 1 if q == j else j)
                    break
            else: senza += 1
        m = len(pts); mx = sum(p[0] for p in pts) / m; my = sum(p[1] for p in pts) / m
        s = sum((x-mx)*(y-my) for x, y in pts) / sum((x-mx)**2 for x, _ in pts)
        sc = sorted(abs((y - (my + s*(x-mx))) * 1000) for x, y in pts); tutti += sc
        print(f'  ascolto {t[b-1]-t[a]:.0f} s: {b-a} note, riga {s*1000:.2f} ms, medio {sum(sc)/m:.1f} ms, '
              f'95% {sc[int(.95*m)]:.1f}, max {sc[-1]:.1f}, oltre 20 ms {sum(x > 20 for x in sc)}')
    tutti.sort(); m = len(tutti)
    if m: print(f'TOTALE: medio {sum(tutti)/m:.2f} ms, 95% {tutti[int(.95*m)]:.1f} ms, max {tutti[-1]:.1f} ms, '
                f'oltre 20 ms {sum(x > 20 for x in tutti)}, note non agganciate {senza}')

main()
