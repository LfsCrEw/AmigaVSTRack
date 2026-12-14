#!/usr/bin/env python3
"""bridge.py - AmigaVSTRack Fase A2 (06/12/2026) - SkIzZoLFs / LfsCrew

Il primo Bridge: un plugin caricato in AudioGridder Server suona sulla Vampire.
  AudioGridder (47931 Hz, blocchi da 256) --ag.py--> questo programma --UDP "ARNE"--> RackA1 su Arne
La Vampire fa da orologio: ogni FILL di RackA1 dice quanti blocchi mancano, e solo allora
si chiedono ad AudioGridder (che quindi lavora alla stessa frequenza di Arne: niente ricampionamento).

Uso:
  python3 bridge.py --lista [--filtro arturia]       elenca gli strumenti che vede AudioGridder
  python3 bridge.py --plugin "Mini V" [--demo]        carica il plugin e lo fa suonare sulla Vampire
     --demo      suona da solo un arpeggio (per la prova, senza MIDI dall'Amiga)
     --durata s  si ferma da solo dopo s secondi
     --gui       apre la finestra originale del plugin sul Mac
     --finestra  porta la finestra del plugin sull'Amiga (RackFinestra acceso; vuol dire anche --gui)
     --midi camd suona le note che arrivano dall'Amiga (driver CAMD "udp", porta udp.out.0)
"""
import argparse, signal, socket, struct, sys, time
import numpy as np
from ag import AG

signal.signal(signal.SIGTERM, signal.default_int_handler)

ap = argparse.ArgumentParser()
ap.add_argument("--server", default="127.0.0.1")
ap.add_argument("--lista", action="store_true")
ap.add_argument("--filtro", default="")
ap.add_argument("--plugin", default="")
ap.add_argument("--demo", action="store_true")
ap.add_argument("--formato", default="", help="AudioUnit o VST3 (se vuoto: prima VST3, l'AU solo se manca)")
ap.add_argument("--durata", type=float, default=0)
ap.add_argument("--ip", default="192.168.0.101", help="Amiga con RackA1")
ap.add_argument("--porta", type=int, default=9000)
ap.add_argument("--obiettivo", type=int, default=8)
ap.add_argument("--volume", type=float, default=1.0)
ap.add_argument("--gui", action="store_true")
ap.add_argument("--finestra", action="store_true")
ap.add_argument("--porta-finestra", type=int, default=9002)
ap.add_argument("--cattura", default="mac", choices=["mac", "ag"],
                help="mac = foto nostra della sola finestra (niente puntatore/altre finestre); ag = foto di AudioGridder")
ap.add_argument("--banda-finestra", type=int, default=700, help="KB/s massimi per la finestra (0 = senza limite: la V4 perde pacchetti audio)")
ap.add_argument("--midi", default="", choices=["", "camd"])
a = ap.parse_args()

FREQ, BLOCCO = 3546895 / 74, 256


def campo(p, *nomi):
    for n in nomi:
        if isinstance(p, dict) and n in p:
            return p[n]
    return None


def e_strumento(p):
    v = campo(p, "isInstrument", "instrument")
    if v is not None:
        return bool(v)
    cat = str(campo(p, "category", "type") or "").lower()
    return "instrument" in cat or "synth" in cat


fin = None
if a.finestra and a.plugin and not a.lista:
    from finestra import FinestraAmiga
    fin = FinestraAmiga(a.ip, a.porta_finestra, titolo=a.plugin, banda=a.banda_finestra, sorgente=a.cattura)
    a.gui = True
ag = AG(host=a.server, frequenza=FREQ, blocco=BLOCCO, su_immagine=fin.nuova_immagine if fin else None)
if fin:
    fin.su_mouse = ag.mouse
ag.collega()
plugins = ag.lista_plugin()
if isinstance(plugins, dict):                          # la lista puo' essere dentro un oggetto
    plugins = campo(plugins, "plugins", "list") or list(plugins.values())

if a.lista or not a.plugin:
    if plugins:
        print("Campi di un plugin:", ", ".join(plugins[0].keys()) if isinstance(plugins[0], dict) else type(plugins[0]))
    f = a.filtro.lower()
    trovati = [p for p in plugins if e_strumento(p) and f in (str(campo(p, "name")) + " " + str(campo(p, "company", "manufacturer"))).lower()]
    for p in sorted(trovati, key=lambda p: str(campo(p, "name")).lower()):
        print(f"  {campo(p, 'name')!s:40s} {campo(p, 'company', 'manufacturer')!s:25s} {campo(p, 'type', 'format')!s:9s}  id={campo(p, 'id')}")
    print(f"{len(trovati)} strumenti (su {len(plugins)} plugin)")
    ag.chiudi()
    sys.exit(0)

# ---- scelta del plugin: il nome deve contenere quello chiesto; se ce ne sono piu' si preferisce l'AU, poi VST3 ----
cerca = a.plugin.lower()
cand = [p for p in plugins if cerca in str(campo(p, "name")).lower()
        and (not a.formato or str(campo(p, "type", "format")).lower() == a.formato.lower())]
if not cand:
    print(f"Nessun plugin con '{a.plugin}' nel nome."); ag.chiudi(); sys.exit(1)
# prima gli strumenti, poi il nome esatto, poi SEMPRE VST3 (regola dell'utente 06/12/2026: gli AU in AudioGridder
# fanno capricci, es. Battery 4 AU si blocca); l'AU solo se non c'e' altro (nella lista il formato si chiama "AudioUnit")
cand.sort(key=lambda p: (not e_strumento(p), str(campo(p, "name")).lower() != cerca,
                         {"vst3": 0, "vst": 1, "audiounit": 2}.get(str(campo(p, "type", "format")).lower(), 3)))
scelto = cand[0]
print(f"Carico: {campo(scelto, 'name')} ({campo(scelto, 'type', 'format')}) id={campo(scelto, 'id')}")
ris, altri = ag.carica_plugin(campo(scelto, "id"), attesa=240)   # Native Instruments ci mette anche minuti
print(f"Caricato. Risposta: {ris}  poi: {altri}")
print(f"PositionInfo di JUCE: {ag.misura_posinfo()} byte (misurata)")
if a.gui:
    ag.mostra()
    print("Finestra del plugin aperta sul Mac (puo' restare coperta; non ridurla nel Dock).")
if fin:
    fin.titolo = str(campo(scelto, "name"))
    fin.collega()
    print(f"Finestra collegata a RackFinestra su {a.ip}:{a.porta_finestra}.")
camd = None
if a.midi == "camd":
    from camd import CAMD
    camd = CAMD(ip_amiga=a.ip)
    camd.collega()
    print("MIDI dall'Amiga collegato: suona su udp.out.0 (midi-send, OctaMED...).")

# ---- arpeggio di prova: (nota, durata in blocchi) ----
ARP = [60, 64, 67, 72, 67, 64]
PASSO = int(0.25 * FREQ / BLOCCO)       # una nota ogni 0,25 s
LUNGA = int(0.20 * FREQ / BLOCCO)


def midi_del_blocco(n):
    ev = []
    if a.demo:
        k, r = divmod(n, PASSO)
        nota = ARP[k % len(ARP)]
        if r == 0:
            ev.append((0, bytes([0x90, nota, 100])))
        if r == LUNGA:
            ev.append((0, bytes([0x80, nota, 0])))
    if camd:
        ev += [(0, m) for m in camd.prendi()]
    return ev


amiga = (a.ip, a.porta)
u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
u.bind(("", 0)); u.settimeout(0.2)
seq = 0xFFFF; mandati = 0; t_ag_max = 0.0; t_ag_tot = 0.0; strani = 0; picco = 0


def manda(n):
    global seq, mandati, t_ag_max, t_ag_tot, strani, picco
    for _ in range(n):
        t = time.perf_counter()
        ch, ns, pcm, lat = ag.manda_blocco(midi_del_blocco(mandati))
        dt = time.perf_counter() - t
        t_ag_max = max(t_ag_max, dt); t_ag_tot += dt
        if ch < 1 or ns != BLOCCO:
            # risposta strana (nessun canale o blocco di altra misura): silenzio della misura giusta,
            # perche' RackA1 scarta i pacchetti con un numero di frame diverso da FRAME
            st = np.zeros((BLOCCO, 2), dtype=">i2"); ns = BLOCCO
            strani += 1
        else:
            x = np.frombuffer(pcm, dtype="<f4").reshape(ch, ns)
            if ch == 1:
                x = np.vstack((x, x))
            st = np.clip(x[:2].T * (32767.0 * a.volume), -32768, 32767).astype(">i2")
            picco = max(picco, int(np.abs(st.astype(np.int32)).max()))
        seq = (seq + 1) & 0xFFFF
        u.sendto(b"ARNE" + struct.pack(">HH", seq, ns) + st.tobytes(), amiga)
        mandati += 1


print(f"Suono verso {a.ip}:{a.porta} (RackA1 deve essere acceso). Ctrl+C per finire.")
manda(a.obiettivo)
t0 = t_st = ultimo_fill = time.monotonic()
fill = buchi = suonati = coda = 0; cmin, cmax = 999, 0; mandati_st = 0
# misure per i buchi: silenzio dell'Amiga (tempo massimo fra due FILL) e lentezza del Mac (FILL -> blocchi mandati)
buchi_base = None   # RackA1 conta buchi anche quando nessuno suona: si contano solo quelli da quando la coda e' piena
buco_fill = 0.0; reazione = 0.0; giro_max = 0.0; giro_prec = time.monotonic(); buchi_st = 0
try:
    while True:
        try:
            p, _ = u.recvfrom(64)
        except socket.timeout:
            p = None
        ora = time.monotonic()
        giro_max = max(giro_max, ora - giro_prec - (0.2 if p is None else 0)); giro_prec = ora
        if a.durata and ora - t0 >= a.durata:
            raise KeyboardInterrupt
        if p and len(p) >= 16 and p[:4] == b"FILL":
            ultimo, coda, buchi_tot, suonati = struct.unpack(">HHII", p[4:16])
            if buchi_base is None and coda >= a.obiettivo - 2:
                buchi_base = buchi_tot
            buchi = buchi_tot - buchi_base if buchi_base is not None else 0
            fill += 1; buco_fill = max(buco_fill, ora - ultimo_fill); ultimo_fill = ora
            in_volo = (seq - ultimo) & 0xFFFF
            if in_volo > 1000: in_volo = 0
            serve = a.obiettivo - coda - in_volo
            if serve > 0:
                manda(serve); reazione = max(reazione, time.monotonic() - ora)
            cmin, cmax = min(cmin, coda), max(cmax, coda)
        elif ora - ultimo_fill > 1.0:
            manda(a.obiettivo); ultimo_fill = ora
        if ora - t_st >= 5:
            n = mandati - mandati_st
            print(f"[{ora - t0:5.0f}s] blocchi {mandati}  coda Amiga {coda} (min {cmin} max {cmax})  BUCHI {buchi}"
                  f"  | AudioGridder: medio {1000 * t_ag_tot / max(1, n):.2f} ms, max {1000 * t_ag_max:.2f} ms per blocco"
                  + (f"  STRANI {strani}" if strani else "")
                  + f"  | volume max {100 * picco // 32767}%"
                  + f"  | FILL max {1000 * buco_fill:.0f} ms, Mac risponde max {1000 * reazione:.1f} ms, giro max {1000 * giro_max:.0f} ms"
                  + (f"  | finestra: {fin.st['mandate']} quadri, {fin.st['rett']} rett, {fin.st['byte'] // 1024} KB,"
                     f" saltate {fin.st['saltate']}  ms medio/max: {fin.riassunto_tempi()}" if fin else "")
                  + ("   <<< BUCHI NUOVI" if buchi != buchi_st else ""),
                  flush=True)
            if fin and fin.chiusa_da_amiga:
                print("Finestra chiusa dall'Amiga."); fin.chiusa_da_amiga = False
            buco_fill = reazione = giro_max = 0.0; buchi_st = buchi; picco = 0
            t_st = ora; mandati_st = mandati; t_ag_tot = 0.0; t_ag_max = 0.0; cmin, cmax = 999, 0
except KeyboardInterrupt:
    pass
finally:
    if fin:
        fin.chiudi()
    if camd:
        camd.chiudi()
        print(f"Messaggi MIDI arrivati dall'Amiga: {camd.ricevuti}")
    if a.demo or camd:
        try:
            ag.manda_blocco([(0, bytes([0xB0, 123, 0]))])     # All Notes Off
        except Exception:
            pass
    ag.chiudi()
    print(f"\nFine: {mandati} blocchi, suonati {suonati}, buchi {buchi}")
