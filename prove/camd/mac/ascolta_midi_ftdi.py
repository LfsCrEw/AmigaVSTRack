#!/usr/bin/env python3
"""Legge il MIDI classico dalla porta seriale dell'Amiga tramite il cavo FTDI (31250 baud) e lo stampa.
Prova AmigaVSTRack. Il monitor SashimiV deve essere CHIUSO (la porta è una sola).
Uso: ~/esp-tools/bin/python ascolta_midi_ftdi.py [porta] [baud]
"""
import sys, time, glob, serial

porta = sys.argv[1] if len(sys.argv) > 1 else (glob.glob("/dev/cu.usbserial*") or [""])[0]
baud = int(sys.argv[2]) if len(sys.argv) > 2 else 31250
NOMI = ["C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"]
LUNG = {0x80: 2, 0x90: 2, 0xA0: 2, 0xB0: 2, 0xC0: 1, 0xD0: 1, 0xE0: 2}

def descrivi(m):
    st = m[0] & 0xF0; ch = (m[0] & 0x0F) + 1
    if st in (0x80, 0x90):
        on = st == 0x90 and m[2] > 0
        return f"{'NOTE ON ' if on else 'NOTE OFF'} can {ch:2}  {NOMI[m[1] % 12]}{m[1] // 12 - 1}  vel {m[2]}"
    if st == 0xB0: return f"CC       can {ch:2}  n.{m[1]} = {m[2]}"
    if st == 0xC0: return f"PROGRAM  can {ch:2}  {m[1]}"
    if st == 0xE0: return f"PITCH    can {ch:2}  {(m[2] << 7 | m[1]) - 8192}"
    return " ".join(f"{x:02X}" for x in m)

s = serial.Serial(porta, baud, timeout=0.2)
print(f"Ascolto MIDI su {porta} a {baud} baud. Ctrl+C per uscire.\n", flush=True)
stato, dati, tot = None, [], 0
try:
    while True:
        for b in s.read(256):
            tot += 1
            if b >= 0xF8:                       # clock, start, stop: messaggi di un byte
                print(f"{time.strftime('%H:%M:%S')}  tempo reale {b:02X}", flush=True); continue
            if b >= 0x80:
                stato, dati = (b if b < 0xF0 else None), []; continue
            if stato is None:
                print(f"byte senza stato: {b:02X}", flush=True); continue
            dati.append(b)
            if len(dati) == LUNG[stato & 0xF0]:  # anche "running status": lo stato resta
                print(f"{time.strftime('%H:%M:%S')}  {descrivi([stato] + dati)}", flush=True); dati = []
except KeyboardInterrupt:
    print(f"\nFine. Byte ricevuti: {tot}")
