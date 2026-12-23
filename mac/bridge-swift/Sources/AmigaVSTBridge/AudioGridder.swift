// AudioGridder.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
//
// Cliente NOSTRO del protocollo di AudioGridder 1.2.0 (protocollo 13), senza JUCE: rifatto da ag.py, che era stato
// scritto leggendo i sorgenti di AudioGridder (MIT, Andreas Pohl). Nessun codice copiato.
// Sul filo viaggiano strutture C++ del Mac (little endian, allineamento naturale):
//   HandshakeRequest 64 byte -> HandshakeResponse 36 byte (porta del "worker")
//   poi 4 collegamenti al worker, in quest'ordine: comandi, comandi dal server, audio, schermo
//   messaggio = {int tipo; int lunghezza} + contenuto (JSON, msgpack, numeri...)
//   audio: RequestHeader 40 byte + canali float + eventi MIDI {int campione; int lunghezza}+byte + PositionInfo di JUCE
//          ResponseHeader 16 byte + canali float + eventi MIDI
import Foundation

enum TipoAG {
    static let quit: Int32 = 1, pluginList: Int32 = 10, addPlugin: Int32 = 20, addPluginResult: Int32 = 21
    static let editPlugin: Int32 = 60, hidePlugin: Int32 = 61, screenCapture: Int32 = 64, mouse: Int32 = 66, key: Int32 = 67
    static let getSettings: Int32 = 70, setSettings: Int32 = 71, settings: Int32 = 72
}

struct ErroreAG: Error, CustomStringConvertible {
    let description: String
    init(_ t: String) { description = t }
}

final class AudioGridder: @unchecked Sendable {
    static let protocollo = 13
    let host: String, porta: UInt16
    let frequenza: Double, blocco: Int, canaliIn: Int, canaliOut: Int
    private(set) var cmd: TCP?, cmdSrv: TCP?, audio: TCP?, schermo: TCP?
    private let lockCmd = NSLock()                   // sul collegamento dei comandi scrivono piu' fili
    /// latenza del plugin (campioni) come la dice AudioGridder in OGNI risposta audio: cambia col preset (Ozone...)
    private(set) var latenzaOra = 0
    private(set) var posInfo = 0                          // grandezza della PositionInfo di JUCE (si misura)
    private var richiesta: [UInt8] = []              // intestazione + audio + MIDI + PositionInfo: si riusa
    /// Immagini del plugin (larghezza, altezza, larghezza e altezza col margine, scala, byte compressi): passo 3.
    var suImmagine: ((Int, Int, Int, Int, Double, [UInt8]) -> Void)?

    init(host: String = "127.0.0.1", porta: UInt16 = 55056, frequenza: Double, blocco: Int, canaliIn: Int = 0, canaliOut: Int = 2) {
        self.host = host; self.porta = porta; self.frequenza = frequenza; self.blocco = blocco
        self.canaliIn = canaliIn; self.canaliOut = canaliOut
    }

    // ---------- collegamento ----------
    func collega() throws {
        let s = try TCP.connetti(host, porta, attesa: 5)
        var cid: UInt64 = 0
        arc4random_buf(&cid, 8)
        let attivi: UInt64 = canaliIn == 0 ? (1 << UInt64(canaliOut)) - 1 : UInt64.max
        var r = Byte(capienza: 64)
        r.i32le(Self.protocollo); r.i32le(canaliIn); r.i32le(canaliOut); r.i32le(0)   // versione, ingressi, uscite, sidechain
        r.f64le(frequenza); r.i32le(blocco); r.u8(0); r.zeri(3)                         // frequenza, campioni, double=no
        r.u64le(cid); r.u8(0); r.u8(0); r.zeri(6); r.u64le(attivi); r.u16le(0); r.zeri(6)
        precondition(r.b.count == 64)
        try s.manda(r.b)
        let h = try s.leggi(36, attesa: 10)
        s.chiudi()
        let portaWorker = i32le(h, 8)
        guard portaWorker > 0 && portaWorker < 65536 else { throw ErroreAG("handshake: porta del worker strana (\(portaWorker))") }
        var c: [TCP] = []
        for _ in 0..<4 {                              // il worker li accetta uno alla volta, in quest'ordine
            c.append(try TCP.connetti(host, UInt16(portaWorker), attesa: 10))
            usleep(50_000)
        }
        cmd = c[0]; cmdSrv = c[1]; audio = c[2]; schermo = c[3]
        // il server manda messaggi suoi e immagini: vanno letti SEMPRE, se no i suoi buffer si riempiono e si ferma
        let srv = c[1], sch = c[3]
        Thread.detachNewThread { [weak self] in self?.svuota(srv) }
        Thread.detachNewThread { [weak self] in self?.leggiSchermo(sch) }
    }

    private func svuota(_ c: TCP) {
        var b = [UInt8](repeating: 0, count: 65536)
        while true {
            let n = b.withUnsafeMutableBytes { recv(c.fd, $0.baseAddress, $0.count, 0) }
            if n <= 0 { if n < 0 && errno == EINTR { continue }; return }
        }
    }

    /// ScreenCapture (64): {int w, h, wPadded, hPadded; double scala; size_t n} 32 byte + immagine compressa.
    private func leggiSchermo(_ c: TCP) {
        do {
            while true {
                let h = try c.leggi(8, attesa: nil)
                let tipo = i32le(h, 0), n = i32le(h, 4)
                let d = n > 0 ? try c.leggi(n, attesa: 30) : []
                guard tipo == TipoAG.screenCapture, d.count >= 32, let f = suImmagine else { continue }
                var nb = 0
                for k in 0..<8 { nb |= Int(d[24 + k]) << (8 * k) }
                let scala = Double(bitPattern: (0..<8).reduce(UInt64(0)) { $0 | UInt64(d[16 + $1]) << (8 * UInt64($1)) })
                f(i32le(d, 0), i32le(d, 4), i32le(d, 8), i32le(d, 12), scala, Array(d[32..<min(d.count, 32 + nb)]))
            }
        } catch {}
    }

    func chiudi() {
        try? nascondi()
        try? manda(TipoAG.quit)                          // saluto: il worker si chiude in ordine
        for c in [cmd, cmdSrv, audio, schermo] { c?.chiudi() }
    }

    // ---------- messaggi ----------
    func manda(_ tipo: Int32, _ dati: [UInt8] = []) throws {
        var m = Byte(capienza: 8 + dati.count)
        m.i32le(Int(tipo)); m.i32le(dati.count); m.byte(dati)
        lockCmd.lock(); defer { lockCmd.unlock() }
        guard let c = cmd else { throw ErroreAG("non collegato") }
        try c.manda(m.b)
    }

    func ricevi(attesa: Double) throws -> (Int32, [UInt8]) {
        guard let c = cmd else { throw ErroreAG("non collegato") }
        let h = try c.leggi(8, attesa: attesa)
        let n = i32le(h, 4)
        return (Int32(i32le(h, 0)), n > 0 ? try c.leggi(n, attesa: attesa) : [])
    }

    static func binario(_ d: [UInt8]) -> [UInt8] {      // BinaryPayload: int lunghezza + byte
        guard d.count >= 4 else { return [] }
        let n = max(0, min(i32le(d, 0), d.count - 4))
        return Array(d[4..<(4 + n)])
    }

    func listaPlugin() throws -> MP {
        let (tipo, d) = try ricevi(attesa: 30)
        guard tipo == TipoAG.pluginList else { throw ErroreAG("aspettavo l'elenco dei plugin, arrivato il tipo \(tipo)") }
        var l = LettoreMP(Self.binario(d))
        return try l.valore()
    }

    /// -> risultato (JSON di AudioGridder: success, err, latency...)
    func caricaPlugin(_ pid: String, attesa: Double) throws -> [String: Any] {
        let j = try JSONSerialization.data(withJSONObject: ["id": pid, "settings": "", "layout": "", "monoChannels": 0])
        var p = Byte(); p.i32le(j.count); p.byte(j)
        try manda(TipoAG.addPlugin, p.b)
        let (tipo, d) = try ricevi(attesa: attesa)
        guard tipo == TipoAG.addPluginResult else { throw ErroreAG("aspettavo il risultato del caricamento, arrivato il tipo \(tipo)") }
        let ris = (try? JSONSerialization.jsonObject(with: Data(Self.binario(d)))) as? [String: Any] ?? [:]
        guard (ris["success"] as? Bool) == true else { throw ErroreAG("il server non ha caricato il plugin: \(ris["err"] ?? "?")") }
        for _ in 0..<2 { _ = try ricevi(attesa: attesa) }  // poi arrivano preset e parametri: si leggono
        return ris
    }

    func mostra() throws { var p = Byte(); for _ in 0..<4 { p.i32le(0) }; try manda(TipoAG.editPlugin, p.b) }
    func nascondi() throws { var p = Byte(); p.i32le(0); try manda(TipoAG.hidePlugin, p.b) }

    /// Mouse (66), mouseevent_t 28 byte.
    func mouse(tipo: Int, x: Float, y: Float, shift: Bool, ctrl: Bool, alt: Bool, rotella: Int) throws {
        var p = Byte(capienza: 28)
        p.u8(tipo); p.zeri(3); p.f32le(x); p.f32le(y); p.u8(shift ? 1 : 0); p.u8(ctrl ? 1 : 0); p.u8(alt ? 1 : 0); p.zeri(1)
        p.f32le(0); p.f32le(rotella != 0 ? Float(rotella) / 120 : 0); p.u8(0); p.zeri(3)
        try manda(TipoAG.mouse, p.b)
    }

    /// Key (67): BinaryPayload di u16 (codici del Mac).
    func tasti(_ codici: [Int]) throws {
        var p = Byte(); p.i32le(codici.count * 2); for c in codici { p.u16le(c) }
        try manda(TipoAG.key, p.b)
    }

    // ---------- stato del plugin ("Salva" del rack) ----------
    func leggiStato(attesa: Double = 60) throws -> [UInt8] {
        var p = Byte(); p.i32le(0)
        try manda(TipoAG.getSettings, p.b)
        let fine = adesso() + attesa
        while true {
            let (tipo, d) = try ricevi(attesa: max(1, fine - adesso()))
            if tipo == TipoAG.settings { return Self.binario(d) }
            if adesso() > fine { throw ErroreAG("il server non ha mandato lo stato del plugin") }
        }
    }

    /// SetPluginSettings SUBITO seguito da PluginSettings: partono insieme, in mezzo non entra niente.
    func scriviStato(_ d: [UInt8]) throws {
        var m = Byte(capienza: 24 + d.count)
        m.i32le(Int(TipoAG.setSettings)); m.i32le(4); m.i32le(0)
        m.i32le(Int(TipoAG.settings)); m.i32le(4 + d.count); m.i32le(d.count); m.byte(d)
        lockCmd.lock(); defer { lockCmd.unlock() }
        guard let c = cmd else { throw ErroreAG("non collegato") }
        try c.manda(m.b)
    }

    // ---------- audio ----------
    /// Solo la richiesta: il motore manda a tutti i plugin e POI legge le risposte (lavorano in parallelo).
    /// ingresso: canaliIn canali di 'blocco' float, uno dopo l'altro (planare), o nil (strumento).
    func mandaRichiesta(midi: [(Int, [UInt8])], ingresso: UnsafeBufferPointer<Float>?, posizione: [UInt8] = []) throws {
        guard let a = audio else { throw ErroreAG("non collegato") }
        let nIn = ingresso == nil ? 0 : canaliIn
        richiesta.removeAll(keepingCapacity: true)
        var h = Byte(capienza: 40)
        h.i32le(nIn); h.i32le(nIn > 0 ? blocco : 0); h.i32le(canaliOut); h.i32le(blocco); h.i32le(midi.count); h.u8(0)
        var id = [UInt8](repeating: 0, count: 16); arc4random_buf(&id, 16); h.byte(id); h.zeri(3)
        richiesta.append(contentsOf: h.b)
        if let x = ingresso, nIn > 0 {
            x.withMemoryRebound(to: UInt8.self) { richiesta.append(contentsOf: UnsafeRawBufferPointer($0)) }
        }
        for (campione, byte) in midi {
            var e = Byte(); e.i32le(campione); e.i32le(byte.count); e.byte(byte)
            richiesta.append(contentsOf: e.b)
        }
        if posizione.count == posInfo { richiesta.append(contentsOf: posizione) }   // 1.0w: tempo e battuta (Tempo.swift)
        else { richiesta.append(contentsOf: repeatElement(0, count: posInfo)) }
        try richiesta.withUnsafeBytes { try a.manda($0) }
    }

    /// La risposta: 'uscita' riceve canali*campioni float (planare). -> (canali, campioni)
    func leggiRisposta(in uscita: inout [Float], attesa: Double = 1.5) throws -> (Int, Int) {
        guard let a = audio else { throw ErroreAG("non collegato") }
        let h = try a.leggi(16, attesa: attesa)
        let canali = i32le(h, 0), campioni = i32le(h, 4), nMidi = i32le(h, 8)
        latenzaOra = max(0, i32le(h, 12))
        guard canali >= 0, canali <= 64, campioni >= 0, campioni <= 65536 else { throw ErroreAG("risposta audio strana") }
        let n = canali * campioni
        if uscita.count < n { uscita = [Float](repeating: 0, count: n) }
        try uscita.withUnsafeMutableBytes { try a.leggi($0.baseAddress!, n * 4, attesa: attesa) }
        for _ in 0..<max(0, nMidi) {
            let e = try a.leggi(8, attesa: attesa)
            try a.salta(i32le(e, 4), attesa: attesa)
        }
        return (canali, campioni)
    }

    /// La grandezza della PositionInfo di JUCE non e' scritta da nessuna parte: si misura. Si manda l'intestazione
    /// (solo MIDI) e poi zeri a gruppi di 8 byte finche' il server risponde.
    var grandezzaPos: Int { posInfo }

    func misuraPosInfo(massimo: Int = 512) throws {
        guard let a = audio else { throw ErroreAG("non collegato") }
        var h = Byte(capienza: 40)
        h.i32le(0); h.i32le(0); h.i32le(canaliOut); h.i32le(blocco); h.i32le(0); h.u8(0)
        var id = [UInt8](repeating: 0, count: 16); arc4random_buf(&id, 16); h.byte(id); h.zeri(3)
        try a.manda(h.b)
        var mandati = 0
        let otto = [UInt8](repeating: 0, count: 8)
        while mandati < massimo {
            try a.manda(otto)
            mandati += 8
            if try aspettaLeggibile(a.fd, 0.15) {
                posInfo = mandati
                var scarto: [Float] = []
                _ = try leggiRisposta(in: &scarto, attesa: 5)
                return
            }
        }
        throw ErroreAG("il server non risponde: PositionInfo piu' grande di \(massimo) byte?")
    }
}
