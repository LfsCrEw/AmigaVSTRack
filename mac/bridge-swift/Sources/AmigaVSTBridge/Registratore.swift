// Registratore.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
// Log del Bridge (per il Terminale e la finestrella) e registrazione WAV/AIFF di tutto quello che esce dal rack.
import Foundation

/// Diario delle note e log su disco: ~/Library/Logs/AmigaVSTBridge (fuori dall'app, vedi Servizio).
let cartellaDati: String = {
    let p = (NSHomeDirectory() as NSString).appendingPathComponent("Library/Logs/AmigaVSTBridge")
    try? FileManager.default.createDirectory(atPath: p, withIntermediateDirectories: true)
    return p
}()

// ---------------------------------------------------------------- log
final class Log: @unchecked Sendable {
    static let tutti = Log()
    private let lock = NSLock()
    /// bridge.log (quello della volta prima resta come bridge_prima.log)
    private let file: FileHandle? = {
        let p = (cartellaDati as NSString).appendingPathComponent("bridge.log")
        let prima = (cartellaDati as NSString).appendingPathComponent("bridge_prima.log")
        try? FileManager.default.removeItem(atPath: prima)
        try? FileManager.default.moveItem(atPath: p, toPath: prima)
        FileManager.default.createFile(atPath: p, contents: nil)
        return FileHandle(forWritingAtPath: p)
    }()
    private(set) var righe: [String] = []
    private var nuove = 0
    private let ora: DateFormatter = { let f = DateFormatter(); f.dateFormat = "HH:mm:ss"; return f }()

    func scrivi(_ t: String) {
        let r = "\(ora.string(from: Date()))  \(t)"
        print(r)
        fflush(stdout)
        lock.lock()
        righe.append(r)
        file?.write(Data((r + "\n").utf8))
        if righe.count > 3000 { righe.removeFirst(righe.count - 3000) }
        nuove += 1
        lock.unlock()
    }
    func copia() -> [String] { lock.lock(); defer { lock.unlock() }; return righe }
    func svuota() { lock.lock(); righe.removeAll(); nuove = 0; lock.unlock() }
    /// Per la finestrella: le righe se ne sono arrivate di nuove (se no nil).
    func seCambiato() -> [String]? {
        lock.lock(); defer { lock.unlock() }
        if nuove == 0 { return nil }
        nuove = 0
        return righe
    }
}
@inline(__always) func log(_ t: String) { Log.tutti.scrivi(t) }

// ---------------------------------------------------------------- registrazione
let cartellaMac = (NSHomeDirectory() as NSString).appendingPathComponent("Music/AmigaVSTRack")
let condivisa = "/Volumes/AmigaCondivisa"

/// "Dati:Musica/Prove" -> /Volumes/AmigaCondivisa/Dati/Musica/Prove
func percorsoAmiga(_ p: String) -> String? {
    guard let d = p.firstIndex(of: ":"), d != p.startIndex else { return nil }
    return (condivisa as NSString).appendingPathComponent(String(p[..<d])) + "/" + p[p.index(after: d)...]
}

/// Numero a 80 bit (IEEE esteso, big endian): la frequenza nel COMM di AIFF.
func esteso80(_ f: Double) -> [UInt8] {
    if f <= 0 { return [UInt8](repeating: 0, count: 10) }
    let e = Int(floor(log2(f)))
    let m = UInt64(f / pow(2, Double(e - 63)))
    var b = Byte(); b.u16be(e + 16383)
    for s in stride(from: 56, through: 0, by: -8) { b.u8(Int(truncatingIfNeeded: m >> UInt64(s))) }
    return b.b
}

/// MENTRE si registra: i blocchi vanno cosi' come sono (float) in un file grezzo, a gruppi di ~1/4 s (il filo
/// dell'audio non fa nessun calcolo e non aspetta mai). DOPO lo stop: file vero a 24 bit, abbassato SOLO se la somma
/// dei canali supera il massimo (mai suono saturato).
final class Registratore: @unchecked Sendable {
    /// (codice 0 fermo / 1 registra / 2 errore / 3 copia sull'Amiga, secondi, testo) -> "REGS" all'Amiga
    var stato: (Int, Int, String) -> Void = { _, _, _ in }
    var avvisa: (String) -> Void = { _ in }

    private let lock = NSLock()
    private let sveglia = DispatchSemaphore(value: 0)
    private var attivo = false
    private var coda: [Float] = []                   // campioni stereo intrecciati in attesa del filo che scrive
    private var persi = 0
    private(set) var secondi = 0
    var registra: Bool { lock.lock(); defer { lock.unlock() }; return attivo }

    func avvia(formato: Int, dove: Int, cartella: String, frequenza: Double) {
        lock.lock(); defer { lock.unlock() }
        if attivo { return }
        let dest: String
        if dove == 1 {
            guard let d = percorsoAmiga(cartella), FileManager.default.fileExists(atPath: d) else {
                stato(2, 0, "Cartella Amiga non raggiungibile dal Mac: \(cartella.isEmpty ? "(nessuna)" : cartella)"); return
            }
            dest = d
        } else {
            dest = cartella.isEmpty ? cartellaMac : cartella
            do { try FileManager.default.createDirectory(atPath: dest, withIntermediateDirectories: true) }
            catch { stato(2, 0, "Cartella del Mac non valida: \(error.localizedDescription)"); return }
        }
        let f = DateFormatter(); f.dateFormat = "yyyyMMdd_HHmmss"
        let nome = "AmigaVSTRack_\(f.string(from: Date()))" + (formato == 1 ? ".aiff" : ".wav")
        try? FileManager.default.createDirectory(atPath: cartellaMac, withIntermediateDirectories: true)
        let lavoro = ((dove == 1 ? cartellaMac : dest) as NSString).appendingPathComponent(nome)
        coda.removeAll(keepingCapacity: true); persi = 0; secondi = 0
        attivo = true
        let t = Thread { [self] in scrivi(lavoro: lavoro, nome: nome, formato: formato, dove: dove, dest: dest, freq: frequenza) }
        t.name = "registra"; t.qualityOfService = .utility
        t.start()
    }

    func ferma() {
        lock.lock()
        let era = attivo
        attivo = false
        lock.unlock()
        if era { sveglia.signal() }
    }

    /// Dal filo dell'audio: un blocco stereo intrecciato. Copia e basta (niente calcoli, niente attese).
    func metti(_ x: UnsafeBufferPointer<Float>) {
        lock.lock()
        if attivo {
            if coda.count < 48000 * 2 * 20 { coda.append(contentsOf: x) } else { persi += 1 }   // ~20 s di margine
        }
        lock.unlock()
    }

    private func scrivi(lavoro: String, nome: String, formato: Int, dove: Int, dest: String, freq: Double) {
        let grezzo = lavoro + ".grezzo"
        stato(1, 0, nome)
        guard FileManager.default.createFile(atPath: grezzo, contents: nil), let g = FileHandle(forWritingAtPath: grezzo) else {
            lock.lock(); attivo = false; lock.unlock()
            stato(2, 0, "Non riesco a creare il file in \((lavoro as NSString).deletingLastPathComponent)"); return
        }
        var frame = 0, picco: Float = 0, detto = -1
        var pezzo: [Float] = []
        while true {
            _ = sveglia.wait(timeout: .now() + 0.25)
            lock.lock()
            swap(&pezzo, &coda)
            let finito = !attivo
            lock.unlock()
            if !pezzo.isEmpty {
                for v in pezzo { let a = abs(v); if a > picco || a.isNaN { picco = a.isNaN ? picco : a } }
                pezzo.withUnsafeBytes { g.write(Data($0)) }
                frame += pezzo.count / 2
                pezzo.removeAll(keepingCapacity: true)
            }
            let sec = Int(Double(frame) / freq)
            if sec != detto { detto = sec; secondi = sec; stato(1, sec, nome) }
            if finito { break }
        }
        try? g.close()
        // ---- il file vero, a 24 bit ----
        let guadagno: Float = picco <= 0.999 ? 1 : 0.999 / picco
        do {
            guard FileManager.default.createFile(atPath: lavoro, contents: nil), let f = FileHandle(forWritingAtPath: lavoro),
                  let r = FileHandle(forReadingAtPath: grezzo) else { throw ErroreAG("non riesco a scrivere \(nome)") }
            f.write(Data(testa(formato: formato, freq: freq, frame: frame)))
            let k = guadagno * 8388607
            while true {
                let d = r.readData(ofLength: 1 << 20)
                if d.isEmpty { break }
                var o = [UInt8](repeating: 0, count: d.count / 4 * 3)
                d.withUnsafeBytes { (p: UnsafeRawBufferPointer) in
                    let x = p.bindMemory(to: Float.self)
                    var j = 0
                    for v in x {
                        let s = v.isNaN ? 0 : Int32(max(-8388608, min(8388607, (v * k).rounded())))
                        let u = UInt32(bitPattern: s)
                        if formato == 1 { o[j] = UInt8(truncatingIfNeeded: u >> 16); o[j + 1] = UInt8(truncatingIfNeeded: u >> 8); o[j + 2] = UInt8(truncatingIfNeeded: u) }
                        else            { o[j] = UInt8(truncatingIfNeeded: u); o[j + 1] = UInt8(truncatingIfNeeded: u >> 8); o[j + 2] = UInt8(truncatingIfNeeded: u >> 16) }
                        j += 3
                    }
                }
                f.write(Data(o))
            }
            try? r.close(); try? f.close()
            try? FileManager.default.removeItem(atPath: grezzo)
        } catch {
            stato(2, 0, "Registrazione interrotta: \(error)"); return
        }
        let sec = Int(Double(frame) / freq)
        var nota = ""
        if guadagno < 1 { nota += String(format: ", abbassato %.1f dB", -20 * log10(Double(guadagno))) }
        if persi > 0 { nota += ", \(persi) blocchi persi" }
        log("registrazione: \(nome) \(sec) s, picco \(String(format: "%.3f", picco))\(nota)")
        if dove != 1 {
            stato(0, sec, lavoro); avvisa("Registrato \(nome) (\(sec) s)\(nota)"); return
        }
        stato(3, sec, nome)                               // copia verso l'Amiga, DOPO lo stop
        do {
            let fin = (dest as NSString).appendingPathComponent(nome)
            try? FileManager.default.removeItem(atPath: fin)
            try FileManager.default.copyItem(atPath: lavoro, toPath: fin)
            try FileManager.default.removeItem(atPath: lavoro)
        } catch {
            stato(2, sec, "Copia sull'Amiga non riuscita: il file resta sul Mac in \(lavoro)"); return
        }
        stato(0, sec, nome); avvisa("Registrato sull'Amiga \(nome) (\(sec) s)\(nota)")
    }

    private func testa(formato: Int, freq: Double, frame: Int) -> [UInt8] {
        let dati = frame * 6
        var b = Byte(capienza: 64)
        if formato == 1 {                                 // AIFF, big endian
            var comm = Byte(); comm.u16be(2); comm.u32be(frame); comm.u16be(24); comm.byte(esteso80(freq))
            b.byte(Array("FORM".utf8)); b.u32be(4 + 8 + comm.b.count + 8 + 8 + dati); b.byte(Array("AIFF".utf8))
            b.byte(Array("COMM".utf8)); b.u32be(comm.b.count); b.byte(comm.b)
            b.byte(Array("SSND".utf8)); b.u32be(8 + dati); b.u32be(0); b.u32be(0)
        } else {                                          // WAV, little endian
            let r = Int(freq.rounded())
            b.byte(Array("RIFF".utf8)); b.i32le(36 + dati); b.byte(Array("WAVE".utf8))
            b.byte(Array("fmt ".utf8)); b.i32le(16); b.u16le(1); b.u16le(2); b.i32le(r); b.i32le(r * 6); b.u16le(6); b.u16le(24)
            b.byte(Array("data".utf8)); b.i32le(dati)
        }
        return b.b
    }
}
