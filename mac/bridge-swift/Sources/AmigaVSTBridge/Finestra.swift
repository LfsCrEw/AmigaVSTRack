// Finestra.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
// Porta la finestra ORIGINALE del plugin sull'Amiga (programma RackFinestra, che ascolta in TCP sulla 9002).
//   1) si fotografa SOLO la finestra del plugin (ScreenCaptureKit: niente puntatore, niente altre finestre sopra);
//      senza permesso "Registrazione schermo" si usano le immagini di AudioGridder (WebP) come ripiego;
//   2) se l'Amiga ha meno spazio, l'immagine si rimpicciolisce (vImage, proporzioni tenute, mai ingrandita);
//   3) si confronta con l'ultima mandata a quadretti 32x32; i quadretti cambiati, uniti per righe, partono come
//      rettangoli RGB24 compressi LZ4 (blocco puro), dosati a ~700 KB/s perche' la V4 non perda pacchetti audio;
//   4) clic e tasti dell'Amiga tornano qui: con il permesso "Accessibilita'" clic veri sul plugin (ClicDiretto),
//      senza permesso passano da AudioGridder.
// PROTOCOLLO (TCP, big endian): etichetta 4 byte + lunghezza u32 + contenuto; le etichette sconosciute si saltano.
//   Mac -> Amiga  "WIND" u16 w, u16 h, titolo | "RECT" u16 x,y,w,h, u8 tipo (0 crudo, 1 LZ4), u8 0, u16 0, dati | "FINE"
//   Amiga -> Mac  "MOUS" u8 tipo, u8 tasti, u16 x, u16 y, s16 rotella | "TAST" u8 tipo, valore, mod | "SIZE" u16 w,h | "CHIU"
// 08/12/2026 (1.0t, RackFinestra 0.9; l'utente: "apre a blocchi", "poco frizzante"):
//   Amiga -> Mac  "CAPA" u8 bit (1 = sa il delta XOR): mandato appena collegato
//   Mac -> Amiga  "QFIN" = fine di un'immagine: l'Amiga compone i RECT nella sua copia e disegna TUTTO insieme qui
//                 (uno vuoto appena collegati: cosi' anche la prima immagine compare intera, non a blocchi)
//   RECT tipo 2 = LZ4 di (nuovo XOR vecchio): i pixel uguali sono zeri, LZ4 li schiaccia (manopola girata = pochi byte)
// 24/12/2026 (RackFinestra 0.11; l'utente: cambio preset "quasi 4 secondi di ritardo, e troppo"): IMMAGINI PIU' LEGGERE
//   Amiga -> Mac  "CAPA" u8 bit, u8 voluto: bit1 = sa RGB565, bit2 = sa 8 bit con tavolozza;
//                 voluto 0 = scegli tu (8 bit), 1 = 24 bit, 2 = 16 bit, 3 = 8 bit (dalle Preferenze del rack)
//   Mac -> Amiga  RECT: il byte 9 (prima sempre 0) dice il formato dei dati: 0 RGB24, 1 RGB565 big endian, 2 indici
//                 "PALE" u16 n + n x (R,G,B): la tavolozza degli indici, mandata prima di ogni immagine intera in 8 bit
//                 Il delta XOR (tipo 2) e' fatto sui dati nel loro formato: l'Amiga tiene la sua copia in quel formato.
import Foundation
import AppKit
import ScreenCaptureKit
import CoreMedia
import Accelerate
import Compression
import ApplicationServices

private let QUADRO = 32
private let SCORTA_INVIO = 32768.0       // byte che possono partire di colpo (cambi piccoli subito), il resto dosato

/// Un'immagine BGRA (4 byte per pixel, righe di `riga` byte).
struct Quadro { var w: Int, h: Int, riga: Int, px: [UInt8] }

/// Dove sta la finestra `wid` sullo schermo del Mac (punti, origine in alto a sinistra), nil se non c'e' piu'.
func limitiFinestra(_ wid: CGWindowID) -> CGRect? {
    guard let l = CGWindowListCopyWindowInfo([.optionIncludingWindow], wid) as? [[String: Any]],
          let b = l.first?[kCGWindowBounds as String] as? NSDictionary else { return nil }
    return CGRect(dictionaryRepresentation: b as CFDictionary)
}

final class FinestraAmiga: NSObject, SCStreamOutput, @unchecked Sendable {
    let ip: String, porta: UInt16, titolo: String
    let banda: Double                                  // byte/s (0 = senza limite)
    let pausa = 1.0 / 20                               // al massimo 20 immagini al secondo verso l'Amiga
    var agMouse: ((Int, Float, Float, Bool, Bool, Bool, Int) -> Void)?
    var agTasti: (([Int]) -> Void)?
    var audioSoffre: () -> Bool = { false }
    /// 12/12/2026: tetto che tiene conto dell'audio (byte/s, 0 = nessun tetto in piu'). Il tetto fisso da solo (700 KB/s)
    /// con un plugin animato (Volcano 3: ~480 KB/s) + 188 KB/s di audio superava la rete della V4: tutto fermo.
    var tettoOra: () -> Double = { 0 }
    /// 24/12/2026: lo stesso tetto ma senza il freno "Amiga carica": vale per 1,5 s dopo un clic, un tasto o la rotella
    /// sulla finestra dell'Amiga (l'utente: un cambio di preset deve vedersi subito sull'Amiga).
    var tettoPieno: () -> Double = { 0 }
    private var tTocco = 0.0
    private var perche = "collegato"                   // per il log: perche' parte un'immagine intera
    var chiusaDaAmiga: () -> Void = {}

    private var s: TCP?
    private let lock = NSLock(), lockInvio = NSLock()
    private let sveglia = DispatchSemaphore(value: 0)
    private var finito = false
    private(set) var attiva = false
    private var ultima: (Quadro, Double)?              // l'ultima immagine arrivata (e quando)
    private var ultimaFatta: Quadro?                   // l'ultima lavorata: si rifa' dopo un "SIZE"
    private var spazio: (Int, Int)?                    // spazio massimo chiesto dall'Amiga
    private var rifai = false
    private var inviata: (Int, Int)?
    private var fattore: (Float, Float) = (1, 1)      // pixel mandati -> punti del plugin (per il mouse)
    private var credito = SCORTA_INVIO, tCredito = adesso()
    // misura del plugin (punti) dalle immagini di AudioGridder; cattura nostra
    private var agMisura: (Int, Int)?
    private var flusso: SCStream?
    private var catturaMisura: (Int, Int)?
    private var catturaInCorso = false
    private(set) var sorgente = "mac"                  // "mac" = foto nostra, "ag" = immagini di AudioGridder
    private var wid: CGWindowID = 0, doveFin: CGRect?
    private var cfgAttuale: SCStreamConfiguration?, schermoFin: CGRect?   // per spostare il ritaglio senza rifare la foto
    private var tMossa = 0.0, ultimaPos: CGRect?    // l'ultima volta che la finestra si e' mossa sul Mac
    private var barra = 0
    private var capa = 0                               // dall'Amiga ("CAPA"): 1 = RackFinestra sa il delta XOR
    private var voluto = 0                             // dall'Amiga ("CAPA" byte 2): formato scelto nelle Preferenze
    private var tavolozza: Tavolozza?, errTav = 0, tTav = 0.0
    private var clic: ClicDiretto?
    private let coda = DispatchQueue(label: "cattura", qos: .userInteractive)
    // conti per il log e la finestrella
    private(set) var mandate = 0, byte = 0, saltate = 0

    init(ip: String, porta: UInt16, titolo: String, banda: Double) {
        self.ip = ip; self.porta = porta; self.titolo = titolo; self.banda = banda
    }

    // ---------------------------------------------------------------- collegamento
    func collega() throws {
        var ultimoErrore: Error?
        for _ in 0..<10 {
            do { s = try TCP.connetti(ip, porta, attesa: 3); break } catch { ultimoErrore = error; sleep(1) }
            if finito { return }
        }
        guard let s else { throw ErroreAG("RackFinestra non risponde su \(ip):\(porta) (\(ultimoErrore.map { "\($0)" } ?? "?"))") }
        var uno: Int32 = 1
        setsockopt(s.fd, IPPROTO_TCP, TCP_NODELAY, &uno, 4)
        if banda > 0 { var b: Int32 = 32768; setsockopt(s.fd, SOL_SOCKET, SO_SNDBUF, &b, 4) }
        attiva = true
        lockInvio.lock(); try? s.manda(messaggio("QFIN")); lockInvio.unlock()     // RackFinestra 0.9: aspetta le immagini intere
        if !CGPreflightScreenCaptureAccess() {
            sorgente = "ag"
            log("finestra: manca il permesso Registrazione schermo -> uso le immagini di AudioGridder (con il puntatore)")
        }
        for f in [manda, guardaFinestra, ascolta] as [() -> Void] {
            let t = Thread { f() }; t.qualityOfService = .userInitiated; t.start()
        }
    }

    func chiudi() {
        lock.lock(); finito = true; let fl = flusso; flusso = nil; lock.unlock()
        fl?.stopCapture { _ in }
        sveglia.signal()
        if let s {
            lockInvio.lock(); try? s.manda(messaggio("FINE")); lockInvio.unlock()
            s.chiudi()
        }
        attiva = false
    }

    private func messaggio(_ tag: String, _ d: [UInt8] = []) -> [UInt8] {
        var m = Byte(capienza: 8 + d.count); m.byte(Array(tag.utf8)); m.u32be(d.count); m.byte(d); return m.b
    }

    // ---------------------------------------------------------------- immagini da AudioGridder
    /// Dal filo dello schermo di AudioGridder: deve essere velocissima.
    func daAudioGridder(w: Int, h: Int, dati: [UInt8]) {
        guard w > 0, !dati.isEmpty else { return }
        lock.lock(); agMisura = (w, h); let fermo = finito; lock.unlock()
        if fermo || !attiva { return }
        if sorgente == "mac" {
            // serve solo la misura: la cattura nostra parte (o riparte se il plugin ha cambiato misura)
            lock.lock()
            let parti = !catturaInCorso && (catturaMisura.map { $0 != (w, h) } ?? true)
            if parti { catturaInCorso = true }
            lock.unlock()
            if parti { Thread.detachNewThread { [self] in avviaCattura(w, h) } }
            return
        }
        // ripiego: si decodifica l'immagine di AudioGridder (WebP/PNG/JPEG) con ImageIO
        guard let src = CGImageSourceCreateWithData(Data(dati) as CFData, nil),
              let img = CGImageSourceCreateImageAtIndex(src, 0, nil), let q = bgra(img) else { return }
        metti(q)
    }

    private func bgra(_ img: CGImage) -> Quadro? {
        let w = img.width, h = img.height
        guard w > 0, h > 0, w <= 4000, h <= 4000 else { return nil }
        var px = [UInt8](repeating: 0, count: w * h * 4)
        let ok = px.withUnsafeMutableBytes { p -> Bool in
            guard let c = CGContext(data: p.baseAddress, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                                    space: CGColorSpaceCreateDeviceRGB(),
                                    bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)
            else { return false }
            c.draw(img, in: CGRect(x: 0, y: 0, width: w, height: h)); return true
        }
        return ok ? Quadro(w: w, h: h, riga: w * 4, px: px) : nil
    }

    private func metti(_ q: Quadro) {
        if audioSoffre() { lock.lock(); saltate += 1; lock.unlock(); return }   // l'audio ha la precedenza
        lock.lock()
        if ultima != nil { saltate += 1 }
        ultima = (q, adesso())
        lock.unlock()
        sveglia.signal()
    }

    // ---------------------------------------------------------------- foto nostra della sola finestra
    private func avviaCattura(_ mw: Int, _ mh: Int) {
        defer { lock.lock(); catturaInCorso = false; lock.unlock() }
        // 24/12/2026 (Minimonsta2 "la prima volta si apre solo una porzione"): la finestra del plugin appena chiesto
        // puo' comparire dopo un attimo; intanto c'era ancora quella del plugin di prima (Pigments) e si fotografava
        // quella. Ora si aspetta fino a 3 s la finestra col NOME del plugin; solo dopo si prende la piu' simile.
        var c: SCShareableContent! = nil
        var cand: [SCWindow] = [], uguali: [SCWindow] = []
        for prova in 0..<15 {
            let fatto = DispatchSemaphore(value: 0)
            var contenuto: SCShareableContent?, errore: Error?
            SCShareableContent.getExcludingDesktopWindows(true, onScreenWindowsOnly: false) { c, e in contenuto = c; errore = e; fatto.signal() }
            guard fatto.wait(timeout: .now() + 5) == .success, let cc = contenuto else {
                log("cattura: ScreenCaptureKit non risponde (\(errore.map { "\($0)" } ?? "tempo scaduto")) -> immagini di AudioGridder")
                sorgente = "ag"; return
            }
            c = cc
            cand = cc.windows.filter {
                ($0.owningApplication?.applicationName ?? "").contains("AudioGridderServer") && $0.title != "AudioGridderServer"
                    && $0.frame.width >= 50 && $0.frame.height >= 50
            }
            uguali = cand.filter { $0.title == titolo }
            if !uguali.isEmpty || titolo.isEmpty || finito { break }
            if prova == 14 { log("cattura: nessuna finestra chiamata '\(titolo)' dopo 3 s, prendo la piu' simile") }
            else { usleep(200_000) }
        }
        if !uguali.isEmpty { cand = uguali }
        // PROVATO 06/12/2026 (SubBoomBass2): DUE finestre con lo stesso nome e misura, una nascosta (livello 3, fuori
        // schermo): prima le finestre visibili del livello normale.
        let vis = cand.filter { $0.isOnScreen && $0.windowLayer == 0 }
        if !vis.isEmpty { cand = vis }
        guard let fin = cand.min(by: { abs($0.frame.width - CGFloat(mw)) + abs($0.frame.height - CGFloat(mh))
                                       < abs($1.frame.width - CGFloat(mw)) + abs($1.frame.height - CGFloat(mh)) }),
              let app = fin.owningApplication else {
            log("cattura: finestra del plugin non trovata"); return
        }
        let f = fin.frame
        let cfg = SCStreamConfiguration()
        cfg.width = max(1, Int(f.width)); cfg.height = max(1, Int(f.height))
        cfg.showsCursor = false
        cfg.pixelFormat = kCVPixelFormatType_32BGRA
        cfg.minimumFrameInterval = CMTime(value: 1, timescale: 30)
        cfg.queueDepth = 3
        // Si fotografa lo SCHERMO con dentro solo le finestre del programma del plugin, ritagliato sul plugin.
        // PROVATO 06/12/2026: con la sola finestra le tendine (preset di Mini V3, finestrelle a parte) non si vedevano.
        let filtro: SCContentFilter
        var schermo: CGRect? = nil
        if let d = c.displays.first(where: { $0.frame.contains(CGPoint(x: f.midX, y: f.midY)) }) {
            cfg.sourceRect = CGRect(x: f.minX - d.frame.minX, y: f.minY - d.frame.minY, width: f.width, height: f.height)
            filtro = SCContentFilter(display: d, including: [app], exceptingWindows: [])
            schermo = d.frame
        } else {
            filtro = SCContentFilter(desktopIndependentWindow: fin)      // segue la finestra da sola
        }
        let st = SCStream(filter: filtro, configuration: cfg, delegate: nil)
        do { try st.addStreamOutput(self, type: .screen, sampleHandlerQueue: coda) }
        catch { log("cattura: non parte (\(error))"); return }
        lock.lock(); let vecchio = flusso; let fermo = finito; lock.unlock()
        if fermo { return }
        vecchio?.stopCapture { _ in }
        var errAvvio: Error?
        let partito = DispatchSemaphore(value: 0)
        st.startCapture { e in errAvvio = e; partito.signal() }
        _ = partito.wait(timeout: .now() + 5)
        if let e = errAvvio { log("cattura: non parte (\(e)) -> immagini di AudioGridder"); sorgente = "ag"; return }
        lock.lock()
        flusso = st; catturaMisura = (mw, mh); wid = fin.windowID; doveFin = limitiFinestra(fin.windowID)
        cfgAttuale = cfg; schermoFin = schermo
        barra = max(0, Int(f.height) - mh)
        lock.unlock()
        if AXIsProcessTrusted() {
            clic = ClicDiretto(pid: app.processID, wid: fin.windowID, barra: barra, titolo: fin.title ?? "")
            log("clic: nostri (plugin portato davanti alla pressione, puntatore del Mac rimesso a posto)")
        } else {
            clic = nil
            log("clic: manca il permesso Accessibilita' -> passano da AudioGridder (mouse vero del Mac)")
        }
        log("cattura: finestra '\(fin.title ?? "")' \(Int(f.width))x\(Int(f.height)) fotografata da sola (senza puntatore)")
    }

    /// Da ScreenCaptureKit (filo "cattura").
    func stream(_ stream: SCStream, didOutputSampleBuffer sb: CMSampleBuffer, of type: SCStreamOutputType) {
        guard type == .screen, let pb = CMSampleBufferGetImageBuffer(sb) else { return }
        // 08/12/2026 (l'utente: spostando la finestra sul Mac l'immagine sull'Amiga si spostava e poi si rimetteva a
        // posto): mentre la finestra si muove, la foto puo' essere presa dal ritaglio di prima = pezzi fuori posto.
        // Il contenuto del plugin non cambia spostandolo: quelle foto non si mandano (fino a 0,2 s dopo l'ultimo
        // movimento). Sull'Amiga resta ferma l'ultima immagine giusta.
        lock.lock(); let fw = wid; lock.unlock()
        if fw != 0, let pos = limitiFinestra(fw) {
            let ora = adesso()
            lock.lock()
            if let u = ultimaPos, abs(u.minX - pos.minX) > 0.5 || abs(u.minY - pos.minY) > 0.5 { tMossa = ora }
            ultimaPos = pos
            let ferma = ora - tMossa < 0.2
            lock.unlock()
            if ferma { return }
        }
        if let a = CMSampleBufferGetSampleAttachmentsArray(sb, createIfNecessary: false) as? [[SCStreamFrameInfo: Any]],
           let r = a.first?[.status] as? Int, let st = SCFrameStatus(rawValue: r), st != .complete { return }
        CVPixelBufferLockBaseAddress(pb, .readOnly)
        defer { CVPixelBufferUnlockBaseAddress(pb, .readOnly) }
        guard let base = CVPixelBufferGetBaseAddress(pb) else { return }
        let w = CVPixelBufferGetWidth(pb), h = CVPixelBufferGetHeight(pb), riga = CVPixelBufferGetBytesPerRow(pb)
        lock.lock(); let m = agMisura; let b = barra; lock.unlock()
        // la barra del titolo della finestra (AudioGridder la toglie): via
        let togli = (m != nil && b > 0 && b < 80 && h > b) ? b : 0
        let hh = h - togli
        var px = [UInt8](repeating: 0, count: w * 4 * hh)
        px.withUnsafeMutableBytes { d in
            for y in 0..<hh { memcpy(d.baseAddress! + y * w * 4, base + (y + togli) * riga, w * 4) }
        }
        metti(Quadro(w: w, h: hh, riga: w * 4, px: px))
    }

    /// Se la finestra del plugin sul Mac si sposta o cambia misura, la foto (ritagliata su dove stava) si rifa'.
    /// 08/12/2026 (problema 2 dell'utente: spostando la finestra sul Mac la grafica scivolava dentro quella dell'Amiga):
    /// prima si guardava ogni secondo e si rifaceva tutta la cattura. Ora si guarda 10 volte al secondo; se la finestra
    /// si e' solo SPOSTATA sullo stesso schermo si sposta il ritaglio (updateConfiguration, istantaneo), se ha cambiato
    /// misura o schermo si rifa' la cattura come prima.
    private func guardaFinestra() {
        var avvisato = false
        while !finito {
            usleep(100_000)
            lock.lock()
            let salta = !attiva || sorgente != "mac" || catturaInCorso || wid == 0
            let w = wid, prima = doveFin, misura = catturaMisura ?? agMisura
            let st = flusso, cfg = cfgAttuale, sch = schermoFin
            lock.unlock()
            if salta { continue }
            guard let ora = limitiFinestra(w), let p = prima,
                  abs(ora.minX - p.minX) > 1 || abs(ora.minY - p.minY) > 1 || abs(ora.width - p.width) > 1 || abs(ora.height - p.height) > 1
            else { avvisato = false; continue }
            lock.lock(); tMossa = adesso(); lock.unlock()                 // anche da qui: le foto di questi istanti non partono
            let stessaMisura = abs(ora.width - p.width) <= 1 && abs(ora.height - p.height) <= 1
            if stessaMisura, let st = st, let cfg = cfg, let d = sch, d.contains(CGPoint(x: ora.midX, y: ora.midY)) {
                lock.lock(); doveFin = ora; lock.unlock()
                cfg.sourceRect = CGRect(x: ora.minX - d.minX, y: ora.minY - d.minY, width: ora.width, height: ora.height)
                st.updateConfiguration(cfg) { e in if let e = e { log("cattura: ritaglio non spostato (\(e))") } }
                if !avvisato { log("cattura: la finestra del plugin si sposta sul Mac, il ritaglio la segue"); avvisato = true }
                continue
            }
            if st != nil && cfg != nil && sch == nil && stessaMisura {          // cattura della sola finestra: segue da sola
                lock.lock(); doveFin = ora; lock.unlock(); continue
            }
            guard let (mw, mh) = misura else { continue }
            log("cattura: la finestra del plugin ha cambiato misura o schermo, rifaccio la foto")
            lock.lock(); doveFin = ora; catturaInCorso = true; lock.unlock()
            avviaCattura(mw, mh)
        }
    }

    // ---------------------------------------------------------------- invio: quadretti e rettangoli LZ4
    private func manda() {
        var vecchia: [UInt8]?, vw = 0, vh = 0
        do {
            while !finito {
                if sveglia.wait(timeout: .now() + 0.5) == .timedOut { continue }
                lock.lock()
                let u = ultima; ultima = nil
                if rifai { rifai = false; vecchia = nil }
                var motivo = perche
                let sp = spazio, m = agMisura, xor = capa & 1 != 0
                let formato = scegliFormato()
                lock.unlock()
                guard let (q0, tFoto) = u else { continue }
                let t0 = adesso()
                lock.lock(); ultimaFatta = q0; lock.unlock()
                // rimpicciolire per stare nello spazio dell'Amiga
                var q = q0
                if let (sw, sh) = sp {
                    let k = min(1.0, Double(sw) / Double(q.w), Double(sh) / Double(q.h))
                    if k < 1 { q = scala(q, max(1, Int(Double(q.w) * k)), max(1, Int(Double(q.h) * k))) }
                }
                guard q.w <= 2000, q.h <= 2000 else { continue }
                let rgb = inRGB(q)
                if let (mw, mh) = m { lock.lock(); fattore = (Float(mw) / Float(q.w), Float(mh) / Float(q.h)); lock.unlock() }
                if let v = vecchia, v.count != q.w * q.h * formato.byte { vecchia = nil }   // formato cambiato: tutto da capo
                if vecchia == nil || vw != q.w || vh != q.h {
                    var b = Byte(); b.u16be(q.w); b.u16be(q.h); b.byte(latin1(titolo, max: 79))
                    lockInvio.lock(); defer { lockInvio.unlock() }
                    try s?.manda(messaggio("WIND", b.b))
                    inviata = (q.w, q.h)
                    vecchia = nil
                }
                // 24/12/2026: i dati nel formato scelto (8 bit: la tavolozza si rifa' solo se i colori non ci stanno piu')
                var dati = rgb, prima: [UInt8] = []
                switch formato {
                case .rgb24: break
                case .rgb16: dati = inRGB16(rgb)
                case .lut8:
                    let ora = adesso()
                    var nuova = tavolozza == nil
                    if let tv = tavolozza, ora - tTav > 1 {
                        let e = tv.errore(rgb)
                        if e > max(100, errTav * 2) { nuova = true }
                    }
                    if nuova {
                        let tv = Tavolozza(da: rgb, q.w, q.h)
                        tavolozza = tv; errTav = tv.errore(rgb); tTav = ora
                        if vecchia != nil { motivo = "colori nuovi, tavolozza rifatta" }
                        vecchia = nil                                   // indici nuovi: si rimanda tutto
                    }
                    dati = tavolozza!.indici(rgb)
                    if vecchia == nil {
                        var b = Byte(); b.u16be(256); b.byte(tavolozza!.rgb)
                        prima = Array("PALE".utf8); var l = Byte(); l.u32be(b.b.count); prima += l.b + b.b
                    }
                }
                let intera = vecchia == nil
                let mandati = try mandaCambi(vecchia, dati, q.w, q.h, xor: xor, bpp: formato.byte, formato: formato.rawValue, prima: prima)
                // misura dei cambi grandi (preset, apertura): quanti KB e quanto e' passato dalla foto alla fine dell'invio
                if mandati >= 65536 {
                    log("finestra: \(intera ? "immagine intera (\(motivo))" : "cambio grande") \(mandati / 1024) KB a \(formato.nome), "
                        + "partita tutta \(Int((adesso() - tFoto) * 1000)) ms dopo la foto")
                }
                vecchia = dati; vw = q.w; vh = q.h
                lock.lock(); mandate += 1; lock.unlock()
                let resto = pausa - (adesso() - t0)
                if resto > 0 { usleep(UInt32(resto * 1_000_000)) }
            }
        } catch {}
        attiva = false
    }

    private func scala(_ q: Quadro, _ w: Int, _ h: Int) -> Quadro {
        var out = [UInt8](repeating: 0, count: w * h * 4)
        var sorg = q.px
        sorg.withUnsafeMutableBytes { s in
            out.withUnsafeMutableBytes { d in
                var a = vImage_Buffer(data: s.baseAddress, height: vImagePixelCount(q.h), width: vImagePixelCount(q.w), rowBytes: q.riga)
                var b = vImage_Buffer(data: d.baseAddress, height: vImagePixelCount(h), width: vImagePixelCount(w), rowBytes: w * 4)
                _ = vImageScale_ARGB8888(&a, &b, nil, vImage_Flags(kvImageHighQualityResampling))
            }
        }
        return Quadro(w: w, h: h, riga: w * 4, px: out)
    }

    private func inRGB(_ q: Quadro) -> [UInt8] {
        var out = [UInt8](repeating: 0, count: q.w * q.h * 3)
        var sorg = q.px
        sorg.withUnsafeMutableBytes { s in
            out.withUnsafeMutableBytes { d in
                var a = vImage_Buffer(data: s.baseAddress, height: vImagePixelCount(q.h), width: vImagePixelCount(q.w), rowBytes: q.riga)
                var b = vImage_Buffer(data: d.baseAddress, height: vImagePixelCount(q.h), width: vImagePixelCount(q.w), rowBytes: q.w * 3)
                _ = vImageConvert_BGRA8888toRGB888(&a, &b, vImage_Flags(kvImageNoFlags))
            }
        }
        return out
    }

    /// Formato delle immagini: quello voluto dall'Amiga, se RackFinestra lo sa fare (chiamare sotto `lock`).
    private func scegliFormato() -> FormatoFinestra {
        let sa16 = capa & 2 != 0, sa8 = capa & 4 != 0
        switch voluto {
        case 1: return .rgb24
        case 2: return sa16 ? .rgb16 : .rgb24
        default: return sa8 ? .lut8 : sa16 ? .rgb16 : .rgb24
        }
    }

    /// Manda i quadretti cambiati; torna i byte messi in rete (0 = niente da mandare).
    @discardableResult
    private func mandaCambi(_ vecchia: [UInt8]?, _ img: [UInt8], _ iw: Int, _ ih: Int, xor: Bool = false,
                            bpp: Int = 3, formato: Int = 0, prima: [UInt8] = []) throws -> Int {
        let qy = (ih + QUADRO - 1) / QUADRO, qx = (iw + QUADRO - 1) / QUADRO
        var tutto = Byte(capienza: 65536)
        tutto.byte(prima)
        var crudo = [UInt8](), z = [UInt8](), dx = [UInt8]()
        let vv = vecchia ?? []
        img.withUnsafeBytes { n in vv.withUnsafeBytes { o in
            for ry in 0..<qy {
                let py = ry * QUADRO, ph = min(QUADRO, ih - py)
                // quadretti cambiati di questa riga
                var cambiati = [Bool](repeating: vecchia == nil, count: qx)
                if let v = vecchia {
                    v.withUnsafeBytes { o in
                        for tx in 0..<qx {
                            let px = tx * QUADRO, pw = min(QUADRO, iw - px)
                            for y in py..<(py + ph) {
                                let k = (y * iw + px) * bpp
                                if memcmp(n.baseAddress! + k, o.baseAddress! + k, pw * bpp) != 0 { cambiati[tx] = true; break }
                            }
                        }
                    }
                }
                var x = 0
                while x < qx {
                    if !cambiati[x] { x += 1; continue }
                    let x0 = x
                    while x < qx && cambiati[x] { x += 1 }
                    let px = x0 * QUADRO, pw = min(x * QUADRO, iw) - px
                    crudo.removeAll(keepingCapacity: true)
                    for y in py..<(py + ph) {
                        let k = (y * iw + px) * bpp
                        crudo.append(contentsOf: UnsafeRawBufferPointer(rebasing: n[k..<(k + pw * bpp)]))
                    }
                    // delta XOR (RackFinestra 0.9): nuovo ^ vecchio, riga per riga dello stesso rettangolo
                    let usaXor = xor && vecchia != nil
                    if usaXor {
                        dx.removeAll(keepingCapacity: true); dx.reserveCapacity(crudo.count)
                        var i = 0
                        for y in py..<(py + ph) {
                            let k = (y * iw + px) * bpp
                            for j in 0..<(pw * bpp) { dx.append(crudo[i + j] ^ o[k + j]) }
                            i += pw * bpp
                        }
                    }
                    let fonte = usaXor ? dx : crudo
                    if z.count < fonte.count { z = [UInt8](repeating: 0, count: fonte.count) }
                    let nz = fonte.withUnsafeBytes { c in z.withUnsafeMutableBytes { d in
                        compression_encode_buffer(d.baseAddress!.assumingMemoryBound(to: UInt8.self), fonte.count,
                                                  c.baseAddress!.assumingMemoryBound(to: UInt8.self), fonte.count,
                                                  nil, COMPRESSION_LZ4_RAW) } }
                    let lz = nz > 0 && nz < fonte.count
                    // XOR non compresso non serve a niente: allora il nuovo crudo (tipo 0)
                    let tipo = lz ? (usaXor ? 2 : 1) : 0
                    var h = Byte(); h.u16be(px); h.u16be(py); h.u16be(pw); h.u16be(ph); h.u8(tipo); h.u8(formato); h.u16be(0)
                    let corpo = lz ? Array(z[0..<nz]) : crudo
                    tutto.byte(Array("RECT".utf8)); tutto.u32be(h.b.count + corpo.count); tutto.byte(h.b); tutto.byte(corpo)
                    byte += corpo.count
                }
            }
        } }
        if tutto.b.count <= prima.count { return 0 }
        tutto.byte(Array("QFIN".utf8)); tutto.u32be(0)                 // fine dell'immagine: l'Amiga la mostra ora
        guard let s else { return 0 }
        lock.lock(); let toccata = adesso() - tTocco < 1.5; lock.unlock()
        let t = toccata ? tettoPieno() : tettoOra()
        let banda = self.banda <= 0 ? t : (t > 0 ? min(self.banda, t) : self.banda)
        if banda <= 0 { lockInvio.lock(); defer { lockInvio.unlock() }; try s.manda(tutto.b); return tutto.b.count }
        // "secchiello": credito al ritmo scelto (massimo SCORTA_INVIO). I cambi piccoli (un tasto, una manopola)
        // partono SUBITO; solo le immagini grandi vengono dosate, cosi' la V4 non perde pacchetti audio.
        var i = 0
        while i < tutto.b.count {
            let p = Array(tutto.b[i..<min(i + 8192, tutto.b.count)])
            var ora = adesso()
            credito = min(SCORTA_INVIO, credito + (ora - tCredito) * banda); tCredito = ora
            if credito < Double(p.count) {
                usleep(UInt32((Double(p.count) - credito) / banda * 1_000_000))
                ora = adesso(); credito = min(SCORTA_INVIO, credito + (ora - tCredito) * banda); tCredito = ora
            }
            lockInvio.lock(); defer { lockInvio.unlock() }
            try s.manda(p)
            credito -= Double(p.count)
            i += p.count
        }
        return tutto.b.count
    }

    // ---------------------------------------------------------------- dall'Amiga: mouse, tasti, misura, chiusura
    private func ascolta() {
        guard let s else { return }
        do {
            while !finito {
                let h = try s.leggi(8, attesa: nil)
                let tag = String(decoding: h[0..<4], as: UTF8.self), n = u32be(h, 4)
                let d = n > 0 ? try s.leggi(n, attesa: 10) : []
                switch tag {
                case "MOUS" where d.count >= 8:
                    let tipo = Int(d[0]), tasti = Int(d[1])
                    lock.lock(); let (fx, fy) = fattore
                    if tasti != 0 || tipo != 0 || u16be(d, 6) != 0 { tTocco = adesso() }    // clic o rotella, non il solo passaggio
                    lock.unlock()
                    let x = Float(u16be(d, 2)) * fx, y = Float(u16be(d, 4)) * fy
                    let rot = Int(Int16(bitPattern: UInt16(u16be(d, 6))))
                    if let c = clic { c.manda(tipo, x, y, tasti & 1 != 0, tasti & 2 != 0, tasti & 4 != 0, rot) }
                    else { agMouse?(tipo, x, y, tasti & 1 != 0, tasti & 2 != 0, tasti & 4 != 0, rot) }
                case "TAST" where d.count >= 3:
                    lock.lock(); tTocco = adesso(); lock.unlock()
                    if let c = clic { c.tasto(Int(d[0]), Int(d[1]), Int(d[2])) }
                    else if let cod = Tasti.codiciAudioGridder(tipo: Int(d[0]), valore: Int(d[1]), mod: Int(d[2])) { agTasti?(cod) }
                case "SIZE" where d.count >= 4:
                    let mw = u16be(d, 0), mh = u16be(d, 2)
                    if mw >= 32 && mh >= 32 {
                        lock.lock()
                        // la finestra si e' solo adattata alla misura gia' mandata (pochi pixel): la misura non cambia,
                        // altrimenti finestra e immagine si inseguirebbero rimpicciolendo di 1 pixel alla volta
                        // 24/12/2026: si rimanda tutto SOLO se lo spazio cambia davvero. Aprendo la finestra l'Amiga manda
                        // 2-3 SIZE uguali (schermo, finestra aperta, NEWSIZE): erano 3 immagini intere da 330 KB di fila.
                        // A misura uguale RackFinestra ridisegna da solo dalla sua copia (0.9).
                        let vicina = inviata.map { abs(mw - $0.0) <= 3 && abs(mh - $0.1) <= 3 } ?? false
                        let nuovo = (mw, mh)
                        if !vicina, spazio.map({ $0 != nuovo }) ?? true {
                            spazio = nuovo
                            rifai = true; perche = "misura nuova \(mw)x\(mh) dall'Amiga"
                            if ultima == nil, let f = ultimaFatta { ultima = (f, adesso()) }   // plugin fermo: si rifa' l'ultima
                        }
                        lock.unlock()
                        sveglia.signal()
                    }
                case "CAPA" where d.count >= 1:
                    lock.lock(); capa = Int(d[0]); voluto = d.count >= 2 ? Int(d[1]) : 0; rifai = true; perche = "collegato"
                    let f = scegliFormato(); lock.unlock()       // da qui in poi delta XOR
                    log("finestra: RackFinestra sa il delta XOR e le immagini intere; immagini a \(f.nome)"
                        + (capa & 6 == 0 ? " (RackFinestra vecchio: per 8 e 16 bit serve la 0.11)" : ""))
                case "CHIU":
                    attiva = false
                    chiusaDaAmiga()
                    return
                default: break
                }
            }
        } catch {}
        attiva = false
    }
}

// ---------------------------------------------------------------- clic diretti al processo del plugin
/// Clic dell'Amiga sul plugin, anche se la sua finestra sul Mac e' coperta.
/// PROVATO 06/12/2026: i plugin (JUCE nella sandbox di AudioGridder) IGNORANO i clic mandati al loro processo; accettano
/// solo clic veri sullo schermo. Quindi: alla pressione si porta davanti il plugin e si fa il clic VERO nel punto giusto;
/// al rilascio il puntatore del Mac torna dov'era; il solo passaggio del mouse NON si manda. Serve "Accessibilita'".
final class ClicDiretto: @unchecked Sendable {
    let pid: pid_t, wid: CGWindowID, barra: Int, titolo: String
    private var origine: CGPoint?, tOrigine = 0.0
    private var puntatore: CGPoint?, daRidare: CGPoint?
    private var ritorno: DispatchWorkItem?
    private var premuto = false
    private var ultimo = (0.0, -99.0, -99.0)
    private var conta = 1
    private let intervallo = NSEvent.doubleClickInterval

    init(pid: pid_t, wid: CGWindowID, barra: Int, titolo: String) { self.pid = pid; self.wid = wid; self.barra = barra; self.titolo = titolo }

    private func dove() -> CGPoint? {
        let ora = adesso()
        if origine == nil || ora - tOrigine > 0.25 {
            if let b = limitiFinestra(wid) { origine = CGPoint(x: b.minX, y: b.minY + CGFloat(barra)) }
            tOrigine = ora
        }
        return origine
    }

    private func finestreSopra() -> [[String: Any]] {
        (CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]]) ?? []
    }

    /// La prima finestra sotto il punto e' del plugin? Vale QUALSIASI finestra del suo programma (tendine, menu).
    private func inCima(_ p: CGPoint) -> Bool {
        for w in finestreSopra() {
            let liv = w[kCGWindowLayer as String] as? Int ?? 0
            if liv < 0 || liv >= 1000 { continue }
            guard let bd = w[kCGWindowBounds as String] as? NSDictionary,
                  let b = CGRect(dictionaryRepresentation: bd as CFDictionary), b.contains(p) else { continue }
            if (w[kCGWindowOwnerPID as String] as? Int).map({ pid_t($0) }) == pid { return true }
            if liv == 0 { return false }
        }
        return false
    }

    private func pluginDavanti() -> Bool {
        for w in finestreSopra() where (w[kCGWindowLayer as String] as? Int ?? 0) == 0 {
            return (w[kCGWindowOwnerPID as String] as? Int).map({ pid_t($0) }) == pid
        }
        return false
    }

    /// Porta davanti il programma e la sua finestra (AXFrontmost + AXRaise: NSRunningApplication.activate dal Bridge
    /// viene rifiutato da macOS quando un'altra app e' davanti - PROVATO 06/12/2026).
    private func alza() {
        let app = AXUIElementCreateApplication(pid)
        AXUIElementSetAttributeValue(app, kAXFrontmostAttribute as CFString, kCFBooleanTrue)
        var v: CFTypeRef?
        guard AXUIElementCopyAttributeValue(app, kAXWindowsAttribute as CFString, &v) == .success,
              let finestre = v as? [AXUIElement] else { return }
        for f in finestre {
            var t: CFTypeRef?
            if AXUIElementCopyAttributeValue(f, kAXTitleAttribute as CFString, &t) == .success, (t as? String) == titolo {
                AXUIElementPerformAction(f, kAXRaiseAction as CFString)
                AXUIElementSetAttributeValue(f, kAXMainAttribute as CFString, kCFBooleanTrue)
            }
        }
    }

    /// Se il plugin e' coperto lo si porta davanti e si ASPETTA che ci arrivi (macOS ci mette piu' di 80 ms).
    private func davanti(_ p: CGPoint) {
        if inCima(p) { return }
        alza()
        let fine = adesso() + 0.6
        while adesso() < fine {
            usleep(10_000)
            if inCima(p) { usleep(30_000); return }
        }
    }

    private func posta(_ ev: CGEvent?, _ flag: CGEventFlags) {
        guard let ev else { return }
        if !flag.isEmpty { ev.flags = flag }
        ev.post(tap: .cghidEventTap)
    }

    func manda(_ tipo: Int, _ x: Float, _ y: Float, _ shift: Bool, _ ctrl: Bool, _ alt: Bool, _ rotella: Int) {
        guard tipo != 0, let o = dove() else { return }                  // solo passaggio: il Mac resta libero
        let p = CGPoint(x: o.x + CGFloat(x), y: o.y + CGFloat(y))
        var flag: CGEventFlags = []
        if shift { flag.insert(.maskShift) }; if ctrl { flag.insert(.maskControl) }; if alt { flag.insert(.maskAlternate) }
        if [1, 4, 10].contains(tipo) && !premuto {
            if tipo == 1 || tipo == 4 {
                if let r = ritorno, !r.isCancelled { r.cancel(); puntatore = daRidare }   // ritorno ancora in attesa
                else { puntatore = CGEvent(source: nil)?.location }
                ritorno = nil
            }
            davanti(p)
            // PROVATO 06/12/2026: il plugin vuole "sentire" il mouse arrivare sul punto prima del clic (Mini V3)
            if tipo != 10 {
                posta(CGEvent(mouseEventSource: nil, mouseType: .mouseMoved, mouseCursorPosition: p, mouseButton: .left), [])
                usleep(30_000)
            }
        }
        if tipo == 10 {
            if rotella != 0, let ev = CGEvent(scrollWheelEvent2Source: nil, units: .line, wheelCount: 1,
                                              wheel1: Int32(max(-30, min(30, rotella / 40))), wheel2: 0, wheel3: 0) {   // 120 per scatto = 3 righe
                ev.location = p; posta(ev, flag)
            }
            return
        }
        // 11 "doppio clic" di RackFinestra: si ignora, il doppio clic lo fa il clickState (PROVATO 06/12/2026, Battery 4)
        let tipi: [Int: (CGEventType, CGMouseButton)] = [1: (.leftMouseDown, .left), 2: (.leftMouseUp, .left), 3: (.leftMouseDragged, .left),
                                                         4: (.rightMouseDown, .right), 5: (.rightMouseUp, .right), 6: (.rightMouseDragged, .right)]
        guard let (t, bottone) = tipi[tipo],
              let ev = CGEvent(mouseEventSource: nil, mouseType: t, mouseCursorPosition: p, mouseButton: bottone) else { return }
        if tipo == 1 || tipo == 4 {                       // secondo (terzo...) clic veloce nello stesso punto?
            let ora = adesso()
            let vicino = abs(Double(x) - ultimo.1) <= 4 && abs(Double(y) - ultimo.2) <= 4
            conta = (ora - ultimo.0 <= intervallo && vicino) ? conta + 1 : 1
            ultimo = (ora, Double(x), Double(y))
        }
        ev.setIntegerValueField(.mouseEventClickState, value: Int64(conta))
        posta(ev, flag)
        if tipo == 1 || tipo == 4 { premuto = true }
        else if tipo == 2 || tipo == 5 {
            premuto = false
            if let pt = puntatore {
                // il puntatore torna dov'era DOPO un attimo (PROVATO 06/12/2026, Mini V3: la lista dei preset si apre
                // dopo il rilascio e solo se il puntatore e' ancora li')
                daRidare = pt; puntatore = nil
                let r = DispatchWorkItem { CGWarpMouseCursorPosition(pt); CGAssociateMouseAndMouseCursorPosition(1) }
                ritorno = r
                DispatchQueue.global().asyncAfter(deadline: .now() + 0.4, execute: r)
            }
        }
    }

    /// Un tasto premuto nella finestra del plugin sull'Amiga: va al programma davanti sul Mac; se non e' il plugin lo si
    /// porta davanti prima, cosi' i tasti non finiscono in un'altra app.
    func tasto(_ tipo: Int, _ valore: Int, _ mod: Int) {
        guard let (kc, flag, testo) = Tasti.traduci(tipo: tipo, valore: valore, mod: mod) else { return }
        if !pluginDavanti() {
            alza()
            let fine = adesso() + 0.6
            while adesso() < fine && !pluginDavanti() { usleep(10_000) }
            if !pluginDavanti() { log("tasti: il plugin non viene davanti, tasto non mandato"); return }
        }
        for giu in [true, false] {
            guard let ev = CGEvent(keyboardEventSource: nil, virtualKey: kc ?? 0, keyDown: giu) else { continue }
            if let t = testo { let u = Array(t.utf16); ev.keyboardSetUnicodeString(stringLength: u.count, unicodeString: u) }
            ev.flags = flag
            ev.post(tap: .cghidEventTap)
        }
    }
}
