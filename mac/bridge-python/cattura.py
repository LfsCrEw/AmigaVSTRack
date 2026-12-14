#!/usr/bin/env python3
"""cattura.py - AmigaVSTRack (06/12/2026) - SkIzZoLFs / LfsCrew

Fotografa SOLO la finestra del plugin con ScreenCaptureKit (macOS 12.3+), al posto della foto di AudioGridder:
  - niente puntatore del Mac, niente altre finestre sopra (anche se la finestra e' coperta)
  - immagini crude BGRA: niente WebP da decomprimere
La finestra si riconosce dal processo (la "sandbox" di AudioGridder che ospita il plugin) e dalla misura.
Serve il permesso "Registrazione schermo" per chi lancia Python.
"""
import threading, os, time
import numpy as np
import objc
import ScreenCaptureKit as SCK
import CoreMedia
import Quartz
from Foundation import NSObject
from AppKit import NSApplication

# ScreenCaptureKit vuole la sessione grafica di macOS gia' aperta (altrimenti: "CGS_REQUIRE_INIT")
NSApplication.sharedApplication()
Quartz.CGMainDisplayID()


def finestre_di(pid=None, nome_proc="AudioGridderServer", attesa=5.0):
    """Elenco delle finestre (SCWindow) visibili del processo: si aspetta la risposta di ScreenCaptureKit."""
    fatto = threading.Event()
    ris = {}

    def risposta(contenuto, errore):
        ris["c"], ris["e"] = contenuto, errore
        fatto.set()

    SCK.SCShareableContent.getShareableContentExcludingDesktopWindows_onScreenWindowsOnly_completionHandler_(
        True, False, risposta)
    if not fatto.wait(attesa) or ris.get("e") is not None or ris.get("c") is None:
        raise RuntimeError(f"ScreenCaptureKit non risponde: {ris.get('e')} (permesso Registrazione schermo?)")
    out = []
    for w in ris["c"].windows():
        app = w.owningApplication()
        if app is None:
            continue
        if pid is not None and app.processID() != pid:
            continue
        if pid is None and nome_proc not in str(app.applicationName()):
            continue
        f = w.frame()
        if f.size.width < 50 or f.size.height < 50:
            continue
        out.append(w)
    return out


class _Uscita(NSObject):
    """Riceve i fotogrammi da SCStream (protocollo SCStreamOutput)."""

    def initWithFunzione_(self, f):
        self = objc.super(_Uscita, self).init()
        if self is None:
            return None
        self.f = f
        return self

    def stream_didOutputSampleBuffer_ofType_(self, stream, sb, tipo):
        if tipo != SCK.SCStreamOutputTypeScreen:
            return
        pb = CoreMedia.CMSampleBufferGetImageBuffer(sb)
        if pb is None:                                   # fotogramma "uguale al precedente": niente immagine
            return
        Quartz.CVPixelBufferLockBaseAddress(pb, 1)
        try:
            w = Quartz.CVPixelBufferGetWidth(pb)
            h = Quartz.CVPixelBufferGetHeight(pb)
            bpr = Quartz.CVPixelBufferGetBytesPerRow(pb)
            base = Quartz.CVPixelBufferGetBaseAddress(pb)
            buf = base.as_buffer(bpr * h)
            a = np.frombuffer(buf, dtype=np.uint8).reshape(h, bpr // 4, 4)[:, :w, :]
            rgb = a[:, :, 2::-1].copy()                  # BGRA -> RGB (copia: il buffer torna a macOS)
        finally:
            Quartz.CVPixelBufferUnlockBaseAddress(pb, 1)
        self.f(rgb, time.monotonic())


def _schermo_di(finestra, attesa=5.0):
    """Lo schermo (SCDisplay) che contiene il centro della finestra."""
    fatto = threading.Event(); ris = {}

    def risposta(contenuto, errore):
        ris["c"] = contenuto; fatto.set()
    SCK.SCShareableContent.getShareableContentExcludingDesktopWindows_onScreenWindowsOnly_completionHandler_(
        True, False, risposta)
    if not fatto.wait(attesa) or ris.get("c") is None:
        return None
    f = finestra.frame()
    cx, cy = f.origin.x + f.size.width / 2, f.origin.y + f.size.height / 2
    for d in ris["c"].displays():
        r = d.frame()
        if r.origin.x <= cx < r.origin.x + r.size.width and r.origin.y <= cy < r.origin.y + r.size.height:
            return d
    return None


class CatturaFinestra:
    def __init__(self, finestra, su_immagine, fps=30, scala=1.0):
        """su_immagine(rgb numpy (h, w, 3), tempo) viene chiamata da un filo di macOS: deve essere veloce."""
        self.finestra = finestra
        f = finestra.frame()
        self.punti = (int(f.size.width), int(f.size.height))       # misura in punti (quella del mouse)
        cfg = SCK.SCStreamConfiguration.alloc().init()
        cfg.setWidth_(max(1, int(f.size.width * scala)))
        cfg.setHeight_(max(1, int(f.size.height * scala)))
        cfg.setShowsCursor_(False)
        cfg.setPixelFormat_(1111970369)                              # 'BGRA'
        cfg.setMinimumFrameInterval_(CoreMedia.CMTimeMake(1, fps))
        cfg.setQueueDepth_(3)
        # Si fotografa lo SCHERMO con dentro solo le finestre del programma del plugin, ritagliato sul plugin.
        # PROVATO 06/12/2026: con la sola finestra (desktopIndependentWindow) gli elenchi a tendina (preset di Mini V3)
        # non si vedevano, perche' sono finestrelle a parte dello stesso programma. Cosi' si vedono, e le finestre
        # degli altri programmi (Finder, ...) restano fuori lo stesso.
        filtro = None
        schermo = _schermo_di(finestra)
        if schermo is not None:
            o = schermo.frame().origin
            cfg.setSourceRect_(((f.origin.x - o.x, f.origin.y - o.y), (f.size.width, f.size.height)))
            filtro = SCK.SCContentFilter.alloc().initWithDisplay_includingApplications_exceptingWindows_(
                schermo, [finestra.owningApplication()], [])
        if filtro is None:
            filtro = SCK.SCContentFilter.alloc().initWithDesktopIndependentWindow_(finestra)
        self.uscita = _Uscita.alloc().initWithFunzione_(su_immagine)
        self.stream = SCK.SCStream.alloc().initWithFilter_configuration_delegate_(filtro, cfg, None)
        ok, err = self.stream.addStreamOutput_type_sampleHandlerQueue_error_(
            self.uscita, SCK.SCStreamOutputTypeScreen, None, None)
        if not ok:
            raise RuntimeError(f"addStreamOutput: {err}")

    def _aspetta(self, chiama):
        fatto = threading.Event(); ris = {}

        def fine(err):
            ris["e"] = err; fatto.set()
        chiama(fine)
        fatto.wait(5)
        if ris.get("e") is not None:
            raise RuntimeError(str(ris["e"]))

    def avvia(self):
        self._aspetta(self.stream.startCaptureWithCompletionHandler_)

    def ferma(self):
        try:
            self._aspetta(self.stream.stopCaptureWithCompletionHandler_)
        except RuntimeError:
            pass


# ---------------- clic diretti al processo del plugin ----------------
import ctypes, ctypes.util
_AS = ctypes.cdll.LoadLibrary("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices")
_AS.AXIsProcessTrusted.restype = ctypes.c_bool


def accessibilita_concessa():
    """Mandare eventi a un altro programma richiede il permesso 'Accessibilita'' per chi lancia Python."""
    return bool(_AS.AXIsProcessTrusted())


# tipi del mouse come AudioGridder (MouseEvType): 0 muovi, 1/2 sinistro giu'/su, 3 trascina, 4/5 destro, 6 trascina destro, 11 doppio
_TIPI = {0: (Quartz.kCGEventMouseMoved, Quartz.kCGMouseButtonLeft),
         1: (Quartz.kCGEventLeftMouseDown, Quartz.kCGMouseButtonLeft),
         2: (Quartz.kCGEventLeftMouseUp, Quartz.kCGMouseButtonLeft),
         3: (Quartz.kCGEventLeftMouseDragged, Quartz.kCGMouseButtonLeft),
         4: (Quartz.kCGEventRightMouseDown, Quartz.kCGMouseButtonRight),
         5: (Quartz.kCGEventRightMouseUp, Quartz.kCGMouseButtonRight),
         6: (Quartz.kCGEventRightMouseDragged, Quartz.kCGMouseButtonRight)}


# --- Accessibilita' (ctypes: i moduli pyobjc ApplicationServices/HIServices mancano) ---
_ax=ctypes.cdll.LoadLibrary("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices")
_cf=ctypes.cdll.LoadLibrary(ctypes.util.find_library("CoreFoundation"))
_V=ctypes.c_void_p
_cf.CFStringCreateWithCString.restype=_V; _cf.CFStringCreateWithCString.argtypes=[_V,ctypes.c_char_p,ctypes.c_uint32]
_cf.CFArrayGetCount.restype=ctypes.c_long; _cf.CFArrayGetCount.argtypes=[_V]
_cf.CFArrayGetValueAtIndex.restype=_V; _cf.CFArrayGetValueAtIndex.argtypes=[_V,ctypes.c_long]
_cf.CFStringGetCString.argtypes=[_V,ctypes.c_char_p,ctypes.c_long,ctypes.c_uint32]
_ax.AXUIElementCreateApplication.restype=_V; _ax.AXUIElementCreateApplication.argtypes=[ctypes.c_int]
_ax.AXUIElementSetAttributeValue.argtypes=[_V,_V,_V]
_ax.AXUIElementCopyAttributeValue.argtypes=[_V,_V,ctypes.POINTER(_V)]
_ax.AXUIElementPerformAction.argtypes=[_V,_V]
_NOMI = {}
def _S(t):                                      # stringhe CF fatte una volta sola (niente perdite di memoria)
    if t not in _NOMI:
        _NOMI[t] = _cf.CFStringCreateWithCString(None, t.encode(), 0x08000100)
    return _NOMI[t]
_VERO=_V.in_dll(_cf,"kCFBooleanTrue")
def alza_finestra(pid, titolo):
    """Porta davanti il programma e la sua finestra con questo titolo, via Accessibilita'.
    PROVATO 06/12/2026: NSRunningApplication.activate dal Bridge viene RIFIUTATO da macOS quando un'altra app e' davanti;
    AXFrontmost + AXRaise invece funziona (circa 50 ms)."""
    app=_ax.AXUIElementCreateApplication(pid)
    r1=_ax.AXUIElementSetAttributeValue(app,_S("AXFrontmost"),_VERO)
    arr=_V(); r2=_ax.AXUIElementCopyAttributeValue(app,_S("AXWindows"),ctypes.byref(arr))
    trovata=None
    if r2==0 and arr.value:
        for i in range(_cf.CFArrayGetCount(arr)):
            w=_cf.CFArrayGetValueAtIndex(arr,i); t=_V()
            if _ax.AXUIElementCopyAttributeValue(w,_S("AXTitle"),ctypes.byref(t))==0 and t.value:
                buf=ctypes.create_string_buffer(512); _cf.CFStringGetCString(t,buf,512,0x08000100)
                if buf.value.decode()==titolo: trovata=w
    r3=_ax.AXUIElementPerformAction(trovata,_S("AXRaise")) if trovata else None
    if trovata: _ax.AXUIElementSetAttributeValue(trovata,_S("AXMain"),_VERO)
    return r1,r2,trovata is not None,r3


class ClicDiretto:
    """Clic dell'Amiga sul plugin, anche se la sua finestra sul Mac e' coperta.
    PROVATO 06/12/2026: i plugin (JUCE dentro la sandbox di AudioGridder) IGNORANO i clic mandati al loro processo
    (CGEventPostToPid: volume 0%); accettano solo clic veri sullo schermo (volume 31%). Quindi:
      - alla pressione: si porta davanti il programma del plugin (se non lo e' gia') e si fa il clic VERO nel punto giusto;
      - al rilascio: il puntatore del Mac torna dov'era;
      - il solo passaggio del mouse (senza tasti) NON si manda: il Mac resta libero.
    x, y in punti dentro il CONTENUTO della finestra; 'barra' = altezza del titolo. Serve il permesso Accessibilita'."""

    def __init__(self, pid, id_finestra, barra=0, titolo=""):
        self.pid, self.wid, self.barra, self.titolo = pid, id_finestra, barra, titolo
        self._origine = None
        self._t_origine = 0.0
        self._puntatore = None                           # dov'era il puntatore del Mac prima della pressione
        self._premuto = False
        self._ultimo = (0.0, -99, -99)                   # (ora, x, y) dell'ultima pressione: per il doppio clic
        self._conta = 1                                  # 1 = clic, 2 = doppio clic, 3 = triplo... (come il Mac vero)
        try:
            from AppKit import NSEvent
            self._intervallo = float(NSEvent.doubleClickInterval())
        except Exception:
            self._intervallo = 0.5

    def _dove(self):
        ora = time.monotonic()
        if self._origine is None or ora - self._t_origine > 0.25:
            info = Quartz.CGWindowListCopyWindowInfo(Quartz.kCGWindowListOptionIncludingWindow, self.wid)
            if info:
                b = info[0].get("kCGWindowBounds")
                self._origine = (float(b["X"]), float(b["Y"]) + self.barra)
            self._t_origine = ora
        return self._origine

    def _in_cima(self, p):
        """La prima finestra sotto il punto e' del plugin? Vale QUALSIASI finestra del suo programma, di qualsiasi
        livello: PROVATO 06/12/2026 con Mini V3, la lista dei preset e' una finestrella a parte; se la si prendeva per
        "un'altra finestra sopra" il plugin veniva riportato davanti mentre si sceglieva, e il preset cambiava solo
        di nome (parametri non caricati). Si guardano anche le finestre sopra il livello 0 (menu, tendine)."""
        for w in Quartz.CGWindowListCopyWindowInfo(Quartz.kCGWindowListOptionOnScreenOnly, Quartz.kCGNullWindowID) or []:
            liv = w.get("kCGWindowLayer", 0)
            if liv < 0 or liv >= 1000:                   # sfondo, barra dei menu del Mac, Dock, puntatore...
                continue
            b = w.get("kCGWindowBounds")
            if b["X"] <= p.x < b["X"] + b["Width"] and b["Y"] <= p.y < b["Y"] + b["Height"]:
                if w.get("kCGWindowOwnerPID") == self.pid:
                    return True
                if liv == 0:
                    return False
        return False

    def _davanti(self, p):
        """Se il plugin e' coperto si porta davanti il suo programma e si ASPETTA che ci arrivi davvero.
        PROVATO 06/12/2026: macOS ci mette piu' di 80 ms; con un'attesa fissa il clic finiva sulla finestra sopra."""
        if self._in_cima(p):
            return
        try:
            alza_finestra(self.pid, self.titolo)
        except Exception as e:
            print("clic: non riesco a portare davanti il plugin:", e)
            return
        fine = time.monotonic() + 0.6
        while time.monotonic() < fine:
            time.sleep(0.01)
            if self._in_cima(p):
                time.sleep(0.03)                         # un attimo perche' la finestra sia pronta a ricevere
                return

    def manda(self, tipo, x, y, shift=False, ctrl=False, alt=False, rotella=0):
        if tipo != 0 and os.environ.get("RACK_LOG_CLIC"):   # diario dei clic per le prove
            with open(os.environ["RACK_LOG_CLIC"], "a") as fl:
                fl.write("%.3f tipo %d x %d y %d premuto %d\n" % (time.time(), tipo, x, y, self._premuto))
        o = self._dove()
        if o is None:
            return
        p = Quartz.CGPointMake(o[0] + x, o[1] + y)
        flag = ((Quartz.kCGEventFlagMaskShift if shift else 0) | (Quartz.kCGEventFlagMaskControl if ctrl else 0)
                | (Quartz.kCGEventFlagMaskAlternate if alt else 0))
        if tipo == 0:                                    # solo passaggio: non si tocca il Mac
            return
        if tipo in (1, 4, 10) and not self._premuto:
            if tipo in (1, 4):
                rit = getattr(self, "_ritorno", None)
                if rit is not None and rit.is_alive():   # c'e' ancora un ritorno in attesa: il punto vero e' quello
                    rit.cancel()
                    self._puntatore = self._da_ridare
                else:
                    self._puntatore = Quartz.CGEventGetLocation(Quartz.CGEventCreate(None))
            self._davanti(p)
            # PROVATO 06/12/2026 (scoperta dell'utente): il plugin vuole "sentire" il mouse arrivare sul punto prima
            # del clic (la lista dei preset di Mini V3 si apriva solo se il puntatore del Mac era gia' li').
            # Quindi prima della pressione: un movimento vero fin sul punto e un attimo di attesa.
            if tipo != 10:
                self._posta(Quartz.CGEventCreateMouseEvent(None, Quartz.kCGEventMouseMoved, p, Quartz.kCGMouseButtonLeft), 0)
                time.sleep(0.03)
        if tipo == 10:                                   # rotella
            if rotella:
                ev = Quartz.CGEventCreateScrollWheelEvent(None, Quartz.kCGScrollEventUnitLine, 1, int(rotella))
                Quartz.CGEventSetLocation(ev, p)
                self._posta(ev, flag)
            return
        if tipo == 11:
            # PROVATO 06/12/2026 (utente, Battery 4): il "doppio clic" che RackFinestra manda dopo il secondo clic
            # diventava un TERZO clic (Battery usciva da menu e funzioni). Il doppio clic si fa come il Mac vero:
            # il secondo clic veloce nello stesso punto porta gia' clickState 2 (vedi sotto). Il messaggio 11 si ignora.
            return
        if tipo not in _TIPI:
            return
        t, bottone = _TIPI[tipo]
        ev = Quartz.CGEventCreateMouseEvent(None, t, p, bottone)
        if tipo in (1, 4):                               # pressione: e' il secondo (terzo...) clic veloce nello stesso punto?
            ora = time.monotonic()
            t0, x0, y0 = self._ultimo
            vicino = abs(x - x0) <= 4 and abs(y - y0) <= 4
            self._conta = self._conta + 1 if (ora - t0 <= self._intervallo and vicino) else 1
            self._ultimo = (ora, x, y)
        if tipo in (1, 2, 3, 4, 5, 6):
            Quartz.CGEventSetIntegerValueField(ev, Quartz.kCGMouseEventClickState, self._conta)
        self._posta(ev, flag)
        if tipo in (1, 4):
            self._premuto = True
        elif tipo in (2, 5):
            self._premuto = False
            if self._puntatore is not None:              # il puntatore del Mac torna dov'era, MA dopo un attimo:
                # PROVATO 06/12/2026 (Arturia Mini V3): la lista dei preset si apre DOPO il rilascio e solo se in quel
                # momento il puntatore del Mac e' ancora sul nome; riportandolo via subito la lista non si apriva.
                self._da_ridare = self._puntatore
                self._puntatore = None
                def ridai(punto=self._da_ridare):
                    Quartz.CGWarpMouseCursorPosition(punto)
                    Quartz.CGAssociateMouseAndMouseCursorPosition(True)
                self._ritorno = threading.Timer(0.4, ridai)
                self._ritorno.daemon = True
                self._ritorno.start()

    def _plugin_davanti(self):
        """Il programma del plugin e' quello davanti sul Mac? (la prima finestra normale sullo schermo e' sua)"""
        for w in Quartz.CGWindowListCopyWindowInfo(Quartz.kCGWindowListOptionOnScreenOnly, Quartz.kCGNullWindowID) or []:
            if w.get("kCGWindowLayer", 0) == 0:
                return w.get("kCGWindowOwnerPID") == self.pid
        return False

    def tasto(self, tipo, valore, mod):
        """Un tasto premuto nella finestra del plugin sull'Amiga (07/12/2026). Va al programma che sul Mac e' davanti:
        se non e' il plugin lo si porta davanti prima (come per i clic), cosi' i tasti non finiscono in un'altra app."""
        from tasti import traduci
        r = traduci(tipo, valore, mod)
        if not r:
            return
        kc, flag, testo = r
        if not self._plugin_davanti():
            try:
                alza_finestra(self.pid, self.titolo)
            except Exception as e:
                print("tasti: non riesco a portare davanti il plugin:", e)
                return
            fine = time.monotonic() + 0.6
            while time.monotonic() < fine and not self._plugin_davanti():
                time.sleep(0.01)
            if not self._plugin_davanti():
                print("tasti: il plugin non viene davanti, tasto non mandato", flush=True)
                return
        for giu in (True, False):
            ev = Quartz.CGEventCreateKeyboardEvent(None, kc if kc is not None else 0, giu)
            if testo:
                Quartz.CGEventKeyboardSetUnicodeString(ev, len(testo), testo)
            Quartz.CGEventSetFlags(ev, flag)
            Quartz.CGEventPost(Quartz.kCGHIDEventTap, ev)

    def _posta(self, ev, flag):
        if flag:
            Quartz.CGEventSetFlags(ev, flag)
        Quartz.CGEventPost(Quartz.kCGHIDEventTap, ev)


if __name__ == "__main__":                                  # prova: 3 secondi della finestra piu' grande di AudioGridder
    import sys
    from PIL import Image
    fin = sorted(finestre_di(), key=lambda w: -w.frame().size.width * w.frame().size.height)
    for w in fin:
        f = w.frame()
        print(f"finestra {w.windowID()} pid {w.owningApplication().processID()} '{w.title()}' "
              f"{int(f.size.width)}x{int(f.size.height)} a {int(f.origin.x)},{int(f.origin.y)}")
    if not fin:
        sys.exit("nessuna finestra di AudioGridder (plugin aperto con --gui?)")
    foto = []
    c = CatturaFinestra(fin[0], lambda rgb, t: foto.append((t, rgb)))
    t0 = time.monotonic(); c.avvia(); time.sleep(3); c.ferma()
    print(f"{len(foto)} fotogrammi in 3 s; misura {foto[-1][1].shape if foto else '-'}")
    if foto:
        Image.fromarray(foto[-1][1]).save(sys.argv[1] if len(sys.argv) > 1 else "sola_finestra.png")
