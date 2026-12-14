#!/usr/bin/env python3
"""crea_dati_decomp.py - AmigaVSTRack Fase A4, prova 3 (06/12/2026) - SkIzZoLFs / LfsCrew
Prende immagini vere di plugin (solo per la prova, restano sul Mac e sull'Amiga di prova), le porta in RGB24
come lo schermo SAGA e le salva compresse in due modi, per DecompTest sull'Amiga:
  .rle  RLE nostro a pixel: byte c; c&0x80 -> ripeti (c&0x7F)+1 volte il pixel che segue (3 byte),
        altrimenti c+1 pixel copiati cosi' come sono.
  .lz4  blocco LZ4 (formato pubblico "LZ4 block", senza cornice)
Ogni file: "DCMP" | tipo u32 (0 raw, 1 rle, 2 lz4) | byte originali u32 | byte compressi u32 | dati   (Big Endian)
"""
import os, struct, sys
from PIL import Image
import lz4.block

IMG = [
    ("octo",  "/Library/Audio/Plug-Ins/Components/Octopus.component/Contents/Resources/bmp00191.png"),
    ("ax73",  "/Library/Audio/Plug-Ins/Components/Martinic AX73.component/Contents/Resources/Base.png"),
    ("multi", "/Library/Audio/Plug-Ins/Components/Sonalksis MultiLimit.component/Contents/Resources/bmp00133.png"),
]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "dati_decomp")

def rle(px):
    n = len(px) // 3
    out = bytearray(); i = 0
    while i < n:
        p = px[3*i:3*i+3]; j = i + 1
        while j < n and j - i < 128 and px[3*j:3*j+3] == p: j += 1
        if j - i >= 2:
            out.append(0x80 | (j - i - 1)); out += p; i = j
        else:
            k = i + 1
            while k < n and k - i < 128 and not (k + 1 < n and px[3*k:3*k+3] == px[3*k+3:3*k+6]): k += 1
            out.append(k - i - 1); out += px[3*i:3*k]; i = k
    return bytes(out)

def scrivi(nome, tipo, raw, dati):
    with open(os.path.join(OUT, nome), "wb") as f:
        f.write(b"DCMP" + struct.pack(">III", tipo, len(raw), len(dati)) + dati)

os.makedirs(OUT, exist_ok=True)
for nome, path in IMG:
    im = Image.open(path).convert("RGB")
    w, h = im.size
    for suf, box in (("_800", (0, 0, min(800, w), min(600, h))),
                     ("_100", (w // 2 - 50, h // 2 - 50, w // 2 + 50, h // 2 + 50))):
        raw = im.crop(box).tobytes()
        r = rle(raw); l = lz4.block.compress(raw, mode="high_compression", compression=12, store_size=False)
        assert lz4.block.decompress(l, uncompressed_size=len(raw)) == raw
        base = nome + suf
        scrivi(base + ".raw", 0, raw, raw); scrivi(base + ".rle", 1, raw, r); scrivi(base + ".lz4", 2, raw, l)
        cw, ch = box[2] - box[0], box[3] - box[1]
        print(f"{base:10s} {cw}x{ch}: grezzo {len(raw)//1024:4d} KB  RLE {len(r)//1024:4d} KB ({100*len(r)//len(raw):3d}%)"
              f"  LZ4 {len(l)//1024:4d} KB ({100*len(l)//len(raw):3d}%)")
