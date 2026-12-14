#!/usr/bin/env python3
"""Ascolta le note MIDI che arrivano dal driver CAMD 'udp' dell'Amiga e le stampa.
Solo per la prova OctaMED -> CAMD (AmigaVSTRack). Uso: python3 ascolta_camd.py [ip_amiga]
"""
import socket, struct, sys, time, random

AMIGA = (sys.argv[1] if len(sys.argv) > 1 else "192.168.0.101", 6820)
MAGIC = 0x43414d00
INV, INV_OK, EXIT, MSG, SYSEX, CLOCK = 0x49, 0x4f, 0x45, 0x4d, 0x53, 0x43
NOMI = ["C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"]

def pacchetto(cmd, seq):
    t = time.time()
    return struct.pack(">IIIIII", MAGIC | cmd, 0, seq, int(t), int(t * 1e6) % 1000000, 0)

def descrivi(b):
    st = b[0] & 0xF0; ch = (b[0] & 0x0F) + 1
    if st in (0x80, 0x90) and len(b) >= 3:
        nome = "NOTE ON " if st == 0x90 and b[2] > 0 else "NOTE OFF"
        return f"{nome} can {ch:2}  {NOMI[b[1] % 12]}{b[1] // 12 - 1}  vel {b[2]}"
    if st == 0xB0: return f"CC       can {ch:2}  n.{b[1]} = {b[2]}"
    if st == 0xC0: return f"PROGRAM  can {ch:2}  {b[1]}"
    if st == 0xE0: return f"PITCH    can {ch:2}  {(b[2] << 7 | b[1]) - 8192}"
    return "altro    " + " ".join(f"{x:02X}" for x in b)

s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("0.0.0.0", 6821))
seq = random.randint(0, 0xffff)
s.settimeout(5)
for prova in range(15):          # il driver accetta un solo Mac: se ne ricorda uno vecchio, lo lascia dopo un po'
    s.sendto(pacchetto(INV, seq), AMIGA)
    try:
        dati, _ = s.recvfrom(4096)
    except socket.timeout:
        sys.exit("Nessuna risposta dall'Amiga: CAMD caricata? (lancia midi-info) Rete accesa?")
    if struct.unpack(">I", dati[:4])[0] & 0xff == INV_OK:
        break
    print("L'Amiga è ancora collegata a un altro ascoltatore, riprovo...", flush=True)
    time.sleep(3)
else:
    sys.exit("L'Amiga rifiuta il collegamento")
print("Collegato all'Amiga. Suona da OctaMED sulla porta udp.out.0 (Ctrl+C per uscire)\n", flush=True)
s.settimeout(1)
ultimo = time.monotonic(); n = 0
try:
    while True:
        if time.monotonic() - ultimo > 1.5:           # tiene viva la connessione
            seq += 1; s.sendto(pacchetto(CLOCK, seq), AMIGA); ultimo = time.monotonic()
        try:
            dati, _ = s.recvfrom(70000)
        except socket.timeout:
            continue
        magic, porta, _, _, _, lung = struct.unpack(">IIIIII", dati[:24])
        cmd = magic & 0xff
        if cmd == MSG:
            msg = dati[24:24 + lung]
            n += 1
            print(f"{time.strftime('%H:%M:%S')}  porta {porta}  {descrivi(msg)}", flush=True)
        elif cmd == SYSEX:
            print(f"SYSEX {lung} byte", flush=True)
except KeyboardInterrupt:
    pass
finally:
    seq += 1; s.sendto(pacchetto(EXIT, seq), AMIGA)
    print(f"\nFine. Messaggi ricevuti: {n}")
