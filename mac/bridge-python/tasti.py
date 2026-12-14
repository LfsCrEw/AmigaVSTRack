#!/usr/bin/env python3
"""tasti.py - Amiga VST Rack: i tasti premuti nella finestra del plugin sull'Amiga arrivano al plugin sul Mac
(07/12/2026) - SkIzZoLFs / LfsCrew

Dall'Amiga (RackFinestra 0.6) arriva "TAST": u8 tipo, u8 valore, u8 modificatori
  tipo 0 = carattere (valore = byte ISO-8859-1, gia' tradotto dalla keymap dell'Amiga)
  tipo 1 = tasto speciale (valore = SPECIALI qui sotto)
  modificatori: 1 Shift, 2 Ctrl, 4 Alt, 8 Amiga (sul Mac diventa Cmd: Amiga+C/V/X/A/Z = copia/incolla/...)

Il carattere si trasforma nel tasto VERO del Mac che lo scrive con la tastiera scelta sul Mac (italiana, americana...):
la tabella si costruisce una volta sola con UCKeyTranslate. PRUDENZA: le funzioni TIS di macOS vanno chiamate dal
filo principale (macOS 14+ si ferma altrimenti): prepara() si chiama all'avvio del Bridge, prima dei fili.
Al tasto si attacca anche il carattere stesso (CGEventKeyboardSetUnicodeString): i plugin che leggono il testo e non
il tasto ricevono comunque la lettera giusta.
"""
import ctypes, ctypes.util

# tasti speciali: numero che manda l'Amiga -> codice del tasto sul Mac (kVK_*)
SPECIALI = {1: 0x24,   # Return
            2: 0x4C,   # Enter del tastierino
            3: 0x33,   # Backspace
            4: 0x75,   # Del (cancella avanti)
            5: 0x30,   # Tab
            6: 0x35,   # Esc
            7: 0x7E,   # su
            8: 0x7D,   # giu'
            9: 0x7C,   # destra
            10: 0x7B,  # sinistra
            11: 0x73,  # Home
            12: 0x77}  # End

_tabella = None             # carattere -> (codice tasto, shift, option)


def prepara():
    """Tabella carattere -> tasto della tastiera attuale del Mac. Dal filo principale (vedi sopra)."""
    global _tabella
    if _tabella is not None:
        return _tabella
    t = {}
    try:
        V = ctypes.c_void_p
        carbon = ctypes.cdll.LoadLibrary("/System/Library/Frameworks/Carbon.framework/Carbon")
        cf = ctypes.cdll.LoadLibrary(ctypes.util.find_library("CoreFoundation"))
        carbon.TISCopyCurrentKeyboardLayoutInputSource.restype = V
        carbon.TISGetInputSourceProperty.restype = V
        carbon.TISGetInputSourceProperty.argtypes = [V, V]
        carbon.LMGetKbdType.restype = ctypes.c_uint8
        carbon.UCKeyTranslate.restype = ctypes.c_int32
        carbon.UCKeyTranslate.argtypes = [V, ctypes.c_uint16, ctypes.c_uint16, ctypes.c_uint32, ctypes.c_uint32,
                                          ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint32), ctypes.c_ulong,
                                          ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.c_uint16)]
        cf.CFDataGetBytePtr.restype = V
        cf.CFDataGetBytePtr.argtypes = [V]
        cf.CFRelease.argtypes = [V]
        chiave = V.in_dll(carbon, "kTISPropertyUnicodeKeyLayoutData")
        src = carbon.TISCopyCurrentKeyboardLayoutInputSource()
        dati = carbon.TISGetInputSourceProperty(src, chiave)
        if dati:
            lay = cf.CFDataGetBytePtr(dati)
            tipo_tast = carbon.LMGetKbdType()
            buf = (ctypes.c_uint16 * 4)()
            for shift, opt in ((0, 0), (1, 0), (0, 1), (1, 1)):          # prima i tasti senza modificatori
                mod = (2 if shift else 0) | (8 if opt else 0)            # (shiftKey >> 8), (optionKey >> 8)
                for kc in range(128):
                    if kc in (0x24, 0x30, 0x31, 0x33, 0x35, 0x4C) or 0x41 <= kc <= 0x5C:   # speciali e tastierino
                        continue
                    morto, n = ctypes.c_uint32(0), ctypes.c_ulong(0)
                    if carbon.UCKeyTranslate(lay, kc, 0, mod, tipo_tast, 1, ctypes.byref(morto), 4,
                                             ctypes.byref(n), buf) == 0 and n.value == 1:
                        c = chr(buf[0])
                        if c.isprintable() and c not in t:
                            t[c] = (kc, shift, opt)
        if src:
            cf.CFRelease(src)
    except Exception as e:
        print("tasti: tastiera del Mac non letta:", e, flush=True)
    t[" "] = (0x31, 0, 0)
    _tabella = t
    return t


def traduci(tipo, valore, mod):
    """-> (codice tasto Mac, flag Quartz, testo da attaccare o None), oppure None se il tasto non si sa fare."""
    import Quartz
    tab = _tabella if _tabella is not None else {}
    flag = ((Quartz.kCGEventFlagMaskControl if mod & 2 else 0) | (Quartz.kCGEventFlagMaskCommand if mod & 8 else 0))
    if tipo == 1:
        kc = SPECIALI.get(valore)
        if kc is None:
            return None
        flag |= (Quartz.kCGEventFlagMaskShift if mod & 1 else 0) | (Quartz.kCGEventFlagMaskAlternate if mod & 4 else 0)
        return kc, flag, None
    c = bytes([valore]).decode("latin-1")
    voce = tab.get(c) or tab.get(c.lower())
    if mod & (2 | 8):                                    # Ctrl/Cmd + lettera: conta il tasto, non il testo
        if not voce:
            return None
        kc, sh, opt = voce
        if mod & 1:
            flag |= Quartz.kCGEventFlagMaskShift
        return kc, flag, None
    if voce and voce == tab.get(c):
        kc, sh, opt = voce
        flag |= (Quartz.kCGEventFlagMaskShift if sh else 0) | (Quartz.kCGEventFlagMaskAlternate if opt else 0)
        return kc, flag, c
    return None, 0, c                                     # carattere che la tastiera del Mac non ha: solo il testo


def codici_audiogridder(tipo, valore, mod):
    """Senza permesso Accessibilita': i codici per il messaggio Key (67) di AudioGridder (Shift 0x38, Option 0x3A,
    Control 0x3B; Cmd+C/V/X/A diventano i suoi codici copia/incolla/taglia/tutto). None = non si sa fare."""
    r = traduci(tipo, valore, mod)
    if not r or r[0] is None:
        return None
    import Quartz
    kc, flag, _ = r
    if mod & 8:
        lettera = bytes([valore]).decode("latin-1").lower()
        speciale = {"c": 0xF0, "v": 0xF1, "x": 0xF2, "a": 0xF3}.get(lettera)
        return [speciale] if speciale else None
    cod = []
    if flag & Quartz.kCGEventFlagMaskShift:
        cod.append(0x38)
    if flag & Quartz.kCGEventFlagMaskAlternate:
        cod.append(0x3A)
    if flag & Quartz.kCGEventFlagMaskControl:
        cod.append(0x3B)
    return cod + [kc]


if __name__ == "__main__":
    t = prepara()
    print(len(t), "caratteri")
    for c in "-.,0123456789aAzZ@#èéò+*/ ":
        print(repr(c), t.get(c), traduci(0, ord(c) if ord(c) < 256 else 63, 0))
