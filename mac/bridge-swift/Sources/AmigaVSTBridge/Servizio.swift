// Servizio.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
//
// La REGIA: il collegamento con VSTRack sull'Amiga. Stesso protocollo del Bridge Python 0.11 (vedi servizio.py):
// TCP 9003, etichetta 4 byte + lunghezza u32 big endian + dati; le etichette sconosciute si saltano.
// Le note arrivano anche in UDP sulla stessa porta ("MIDI" + byte, dal lavoratore delle note di VSTRack 0.17).
import Foundation
import Darwin

let VERSIONE = "1.0z"                              // "s" = Swift (si vede nel rack accanto al LED del Bridge)
let FORMATI = ["vst3": 0, "vst": 1, "audiounit": 2]

struct Impostazioni {
    var server = "127.0.0.1"
    var portaRegia: UInt16 = 9003
    var portaFinestra: UInt16 = 9002
    var baseSuono = 9100
    var bandaFinestra = 700                         // KB/s massimi verso RackFinestra (0 = senza limite)
    var reteV4 = 550                                // KB/s che la rete della V4 regge con margine: audio + finestra insieme
    var limitatore = true                           // --senza-limitatore: il suono esce com'e' (taglio a fondo scala)
    var compensa = true                             // --senza-compensazione: ogni parte col suo ritardo (vedi Motore)
    var amiga = ""                                  // per le prove: indirizzo fisso dell'Amiga
    static func daArgomenti() -> Impostazioni {
        var i = Impostazioni()
        var a = CommandLine.arguments.dropFirst().makeIterator()
        while let x = a.next() {
            switch x {
            case "--server": i.server = a.next() ?? i.server
            case "--porta-regia": i.portaRegia = UInt16(a.next() ?? "") ?? i.portaRegia
            case "--porta-finestra": i.portaFinestra = UInt16(a.next() ?? "") ?? i.portaFinestra
            case "--base-suono": i.baseSuono = Int(a.next() ?? "") ?? i.baseSuono
            case "--amiga": i.amiga = a.next() ?? ""
            case "--banda-finestra": i.bandaFinestra = Int(a.next() ?? "") ?? i.bandaFinestra
            case "--rete-v4": i.reteV4 = Int(a.next() ?? "") ?? i.reteV4
            case "--senza-limitatore": i.limitatore = false
            case "--senza-compensazione": i.compensa = false
            default: break
            }
        }
        return i
    }
}

/// RackA1 0.8: dove e' rimasto fermo (massimo degli ultimi secondi). Numeri piccoli e richieste in ritardo = fila nella rete dell'Amiga.
private func fermiA1(_ d: Diagnosi) -> String {
    guard let v = d.a1, v.count == 3 else { return "" }
    let m = v.map { String(format: "%.1f", Double($0) / 1000) }
    return " | RackA1 fermo al massimo: sveglia " + m[0] + ", ricezione " + m[1] + ", invio " + m[2] + " ms"
}

struct FotoMotore {
    var strumenti: [(slot: Slot, ag: AudioGridder, arne: Int, volume: Int, muto: Int)] = []
    var effetti: [Int: (Slot, AudioGridder)] = [:]
    var righe: [Riga] = []
    var freq = FREQ
    var ahi = false
}

final class Servizio: @unchecked Sendable {
    let imp: Impostazioni
    var limitatore: Bool { imp.limitatore }
    var compensa: Bool { imp.compensa }
    let lock = NSRecursiveLock()
    let slot = (0..<TOT).map { Slot($0) }
    var righe = [Riga](repeating: Riga(), count: RIGHE)
    private(set) var ip: String?                    // l'Amiga: si sa quando si collega alla regia
    private var c: TCP?                             // regia
    private let lockInvio = NSLock()
    lazy var motore = Motore(self)
    let reg = Registratore()
    let tempo = Tempo()                             // 1.0w: tempo, battuta e play ai plugin (Tempo.swift)
    var obiettivo = 8                               // riserva audio (blocchi), dal rack ("RISE")
    // RISERVA AUTOMATICA (08/12/2026, l'utente: il ritardo e' il cuore). "RISE" con il bit 0x80 = automatica, partendo
    // dalla base. A un buco cresce di 2 blocchi (~11 ms) fino a 16, al massimo una volta al secondo; torna alla base
    // solo a brano fermo (10 s senza note e senza buchi): mentre si suona lo spostamento resta fisso.
    var riservaAuto = false, riservaBase = 8
    private var tCresciuta = 0.0
    var tUltimaNota = 0.0
    func buchiVisti() {                             // dal filo dell'audio
        guard riservaAuto, obiettivo < 16 else { return }
        let ora = adesso()
        guard ora - tCresciuta > 1 else { return }
        tCresciuta = ora
        obiettivo = min(16, obiettivo + 2)
        let o = obiettivo
        DispatchQueue.global().async { log("riserva automatica: buco -> \(o) blocchi (~\(o * 256 * 1000 / 47931) ms), torna giu' dopo 15 s senza buchi") }
    }
    // 24/12/2026 (utente: "perde il tempo"): la riserva cresciuta per un buco restava alta fino a brano fermo, anche
    // 85 ms invece di 42: ogni nota in ritardo di 40 ms per tutto il brano. Ora scende anche suonando: dopo 15 s senza
    // buchi, 2 blocchi ogni 5 s. Le note seguono senza scatti (anticipo che scende di 50 ms al secondo).
    private var tScesa = 0.0
    private func riservaTornaBase() {               // ogni 5 s dal filo del log
        guard riservaAuto, obiettivo > riservaBase else { return }
        let ora = adesso()
        if ora - tUltimaNota > 10, ora - tCresciuta > 10 {
            obiettivo = riservaBase
            log("riserva automatica: brano fermo -> di nuovo \(obiettivo) blocchi (~\(obiettivo * 256 * 1000 / 47931) ms)")
        } else if ora - tCresciuta > 15, ora - tScesa >= 5 {
            obiettivo = max(riservaBase, obiettivo - 2); tScesa = ora
            log("riserva automatica: 15 s senza buchi -> \(obiettivo) blocchi (~\(obiettivo * 256 * 1000 / 47931) ms)")
        }
    }
    var baseSuono: Int { imp.baseSuono }
    private(set) var uscitaAHI = false
    private var freqAHI = 48000
    private var cana = -1
    // CANALI PARCHEGGIATI (08/12/2026, "FX ON/OFF da' un bel LAG", e prima il REC): un canale Arne che smette di servire
    // (riga del MIXER spenta, uscita cambiata, plugin tolto) resta acceso 20 s mandando silenzio: se torna subito,
    // il RackA1 sull'Amiga e' ancora li' e non c'e' niente da rilanciare. Al massimo 2 (ogni canale ~188 KB/s di rete).
    private var parcheggiati: [Int: Double] = [:], ultimiVeri: Set<Int> = []
    private let lockCanali = NSLock()
    private var elenco: [MP] = [], elencoEff: [MP] = []
    private let lockElenco = NSLock()
    private var led: UInt32 = 0
    // la finestra del plugin sull'Amiga (una alla volta, come RackFinestra)
    private var fin: FinestraAmiga?
    private weak var finSlot: Slot?
    private let lockLed = NSLock()
    private var lockStato = NSLock()                // lettura dello stato dei plugin: uno alla volta
    // diario delle note (per misurare il ritmo vero, come il Bridge 0.11)
    private var diario: FileHandle?
    private var diarioTesto = ""
    private let lockDiario = NSLock()
    // per la finestrella
    private(set) var collegatoDa = ""
    private(set) var noteRicevute = 0
    private(set) var agsVersione = ""
    private(set) var agsAcceso = false

    init(_ imp: Impostazioni) {
        self.imp = imp
        reg.stato = { [weak self] codice, sec, t in
            self?.invia("REGS", { var b = Byte(); b.u8(codice); b.u32be(sec); b.byte(latin1(t, max: 200)); return b.b }())
            if codice != 1 { log("registrazione: \(["ferma", "", "ERRORE", "copio sull'Amiga"][codice]) \(t)") }
        }
        reg.avvisa = { [weak self] t in self?.avviso(t) }
        // MAI dentro l'app: scrivere nel pacchetto .app ne rompe la firma e macOS non riconosce piu' i permessi (08/12/2026)
        let d = (cartellaDati as NSString).appendingPathComponent("diario_note.txt")
        if FileManager.default.createFile(atPath: d, contents: nil) { diario = FileHandle(forWritingAtPath: d) }
    }

    // ---------------------------------------------------------------- invio all'Amiga
    func invia(_ tag: String, _ dati: [UInt8] = []) {
        lockInvio.lock(); defer { lockInvio.unlock() }
        guard let c = c else { return }
        var m = Byte(capienza: 8 + dati.count)
        m.byte(Array(tag.utf8)); m.u32be(dati.count); m.byte(dati)
        try? c.manda(m.b)
    }

    func avviso(_ t: String) { log(t); invia("AVVI", latin1(t, max: 110)) }
    /// 1.0z: note e clock di OctaMED dal cavo FTDI (Cavo.swift)
    private(set) lazy var cavo = Cavo(smista: { [weak self] m in self?.smista(m, via: "cavo") }, avviso: { [weak self] t in self?.avviso(t) })

    func mandaSlot(_ s: Slot) {
        lock.lock()
        var b = Byte(capienza: 96)
        b.u8(s.n); b.u8(s.stato); b.u8(s.midi); b.u8(s.arne); b.u8(min(255, s.volume)); b.u8(s.muto); b.u16be(min(65535, s.latenza))
        b.byte(testo(s.nome, s.marca, s.formato, s.msg, s.pid))
        lock.unlock()
        invia("SLOT", b.b)
    }

    // ---------------------------------------------------------------- slot e canali
    func frequenza() -> Double { lock.lock(); defer { lock.unlock() }; return uscitaAHI ? Double(freqAHI) : FREQ }

    func fotoPerMotore() -> FotoMotore {
        lock.lock(); defer { lock.unlock() }
        var f = FotoMotore()
        for s in slot[0..<SLOT_MAX] where s.stato == 2 { if let ag = s.ag { f.strumenti.append((s, ag, s.arne, s.volume, s.muto)) } }
        for s in slot[EFF_BASE...] where s.stato == 2 { if let ag = s.ag { f.effetti[s.n] = (s, ag) } }
        f.righe = righe
        f.freq = uscitaAHI ? Double(freqAHI) : FREQ
        f.ahi = uscitaAHI
        return f
    }

    /// Canali Arne che suonano: quelli degli strumenti pronti (tolti quelli zittiti da una riga) + uscite delle righe.
    private func canaliUsati() -> Set<Int> {
        lock.lock(); defer { lock.unlock() }
        let strum = Set(slot[0..<SLOT_MAX].filter { $0.stato == 2 }.map { $0.arne })
        if strum.isEmpty { return [] }
        var zitti = Set<Int>(), uscite = Set<Int>()
        for r in righe where r.ingresso != 0 {
            uscite.insert(r.uscita)
            if r.zitto != 0 { if r.ingresso == 255 { zitti.formUnion(strum) } else { zitti.insert(r.ingresso) } }
        }
        return strum.subtracting(zitti).union(uscite)
    }

    func rifaiCanali() {
        let veri = canaliUsati()
        lockCanali.lock()
        let ora = adesso()
        for c in ultimiVeri.subtracting(veri) { parcheggiati[c] = ora }
        for c in veri { parcheggiati[c] = nil }
        parcheggiati = parcheggiati.filter { ora - $0.value < 20 }
        if parcheggiati.count > 2 {                         // si tengono i 2 lasciati per ultimi
            let tieni = parcheggiati.sorted { $0.value > $1.value }.prefix(2)
            parcheggiati = Dictionary(uniqueKeysWithValues: tieni.map { ($0.key, $0.value) })
        }
        ultimiVeri = veri
        let arne = veri.union(parcheggiati.keys)
        lockCanali.unlock()
        lock.lock()
        let usati: Set<Int> = uscitaAHI ? (arne.isEmpty ? [] : [0]) : arne
        let ip = self.ip
        lock.unlock()
        lockCanali.lock(); let parc = uscitaAHI ? Set<Int>() : Set(parcheggiati.keys).subtracting(veri); lockCanali.unlock()
        motore.imposta(canali: usati, ip: ip, parcheggiati: parc)
        let m = arne.reduce(0) { $0 | 1 << $1 }
        if m != cana && c != nil {
            cana = m
            invia("CANA", { var b = Byte(); b.u16be(m); return b.b }())
        }
    }

    func erroreSlot(_ s: Slot, _ ag: AudioGridder?, _ msg: String) {
        lock.lock()
        if let ag = ag, s.ag !== ag { lock.unlock(); return }        // tolto nel frattempo: l'errore non e' suo
        s.stato = 3; s.msg = String(msg.prefix(100))
        lock.unlock()
        log("slot \(s.n): \(msg)")
        rifaiCanali()
        mandaSlot(s)
    }

    // ---------------------------------------------------------------- elenco dei plugin
    /// AudioGridder da' l'elenco ADATTO al collegamento: senza ingressi solo gli strumenti, con 2 ingressi gli effetti.
    /// In un filo a parte: con ~3700 effetti la regia (e le note che passano da li') non si ferma.
    func cmdElenco(effetti: Bool) {
        Thread.detachNewThread { [self] in
            do {
                let ag = AudioGridder(host: imp.server, frequenza: FREQ, blocco: BLOCCO, canaliIn: effetti ? 2 : 0)
                try ag.collega()
                let pl = try ag.listaPlugin()
                ag.chiudi()
                let tutti = pl.campo("plugins", "list")?.elementi ?? pl.elementi
                func strumento(_ p: MP) -> Bool {
                    if let v = p.campo("isInstrument", "instrument")?.comeBool { return v }
                    let cat = (p.campo("category", "type")?.comeTesto ?? "").lowercased()
                    return cat.contains("instrument") || cat.contains("synth")
                }
                // ordine per il rack (utente 06/12/2026): AU, VST, VST3; dentro per marca, poi per nome
                let sezione = ["audiounit": 0, "vst": 1, "vst3": 2]
                func chiave(_ p: MP) -> (Int, String, String) {
                    (sezione[(p.campo("type", "format")?.comeTesto ?? "").lowercased()] ?? 3,
                     (p.campo("company", "manufacturer")?.comeTesto ?? "").lowercased(), (p.campo("name")?.comeTesto ?? "").lowercased())
                }
                let lista = tutti.filter { strumento($0) != effetti }.sorted { chiave($0) < chiave($1) }
                lockElenco.lock()
                if effetti { elencoEff = lista } else { elenco = lista }
                lockElenco.unlock()
                for (i, p) in lista.enumerated() {
                    var b = Byte(capienza: 96)
                    b.u16be(i); b.u8(FORMATI[(p.campo("type", "format")?.comeTesto ?? "").lowercased()] ?? 3); b.u8(0)
                    b.byte(testo(p.campo("id")?.comeTesto ?? "", p.campo("name")?.comeTesto ?? "", p.campo("company", "manufacturer")?.comeTesto ?? ""))
                    invia(effetti ? "EFFE" : "PLUG", b.b)
                }
                invia(effetti ? "EFIN" : "PFIN", { var b = Byte(); b.u16be(lista.count); return b.b }())
                log("elenco: \(lista.count) \(effetti ? "effetti" : "strumenti") mandati all'Amiga")
            } catch {
                avviso("Elenco dei plugin non letto: AudioGridderServer acceso? (\(error))")
                invia(effetti ? "EFIN" : "PFIN", [0, 0])
            }
        }
    }

    // ---------------------------------------------------------------- carica / togli
    func cmdCarica(_ n: Int, midi: Int, arne: Int, volume: Int, pid: String) {
        let s = slot[n]
        if s.stato == 1 || s.stato == 2 { cmdTogli(n) }
        lockElenco.lock()
        let p = (elenco + elencoEff).first { $0.campo("id")?.comeTesto == pid }
        lockElenco.unlock()
        lock.lock()
        s.stato = 1; s.midi = midi; s.arne = arne; s.volume = volume; s.muto = 0
        s.nome = p?.campo("name")?.comeTesto ?? pid; s.marca = p?.campo("company", "manufacturer")?.comeTesto ?? ""
        s.formato = p?.campo("type", "format")?.comeTesto ?? ""; s.msg = "si carica..."
        if p == nil {                                   // 09/12/2026: progetto aperto prima dell'elenco: nome dall'id
            let pz = pid.split(separator: "-").map(String.init)     // "AudioUnit-Mini V3-6d4e5733"
            if pz.count >= 3 { s.formato = pz[0]; s.nome = pz[1..<(pz.count - 1)].joined(separator: "-") }
        }
        s.giro += 1; let giro = s.giro
        s.pid = pid; s.arriva = []; s.daDare = nil
        lock.unlock()
        mandaSlot(s)
        Thread.detachNewThread { [self] in carica(s, pid, giro) }
    }

    private func carica(_ s: Slot, _ pid: String, _ giro: Int) {
        do {
            let ag = AudioGridder(host: imp.server, frequenza: frequenza(), blocco: BLOCCO, canaliIn: s.n >= EFF_BASE ? 2 : 0)
            try ag.collega()
            _ = try ag.listaPlugin()                    // AudioGridder manda sempre prima l'elenco: va letto
            let ris = try ag.caricaPlugin(pid, attesa: 240)       // Native Instruments ci mette anche minuti
            try ag.misuraPosInfo()
            if ag.grandezzaPos != POSINFO_JUCE7 { log("AudioGridder: posizione di \(ag.grandezzaPos) byte, non la conosco: niente tempo ai plugin") }
            lock.lock()
            if s.stato != 1 || s.giro != giro { lock.unlock(); ag.chiudi(); return }   // tolto o ricaricato intanto
            s.ag = ag
            s.latenza = (ris["latency"] as? Int) ?? 0
            s.stato = 2; s.msg = ""
            lock.unlock()
            let lat = s.latenza > 0 ? ", latenza \(s.latenza) campioni = \(Int(Double(s.latenza) / frequenza() * 1000)) ms" : ""
            if s.n >= EFF_BASE { log("MIXER riga \((s.n - EFF_BASE) / POSTI + 1) effetto \((s.n - EFF_BASE) % POSTI + 1): \(s.nome) (\(s.formato)) pronto\(lat)") }
            else { log("slot \(s.n): \(s.nome) (\(s.formato)) pronto, MIDI \(s.midi == 0 ? "tutti" : String(s.midi)), Arne \(s.arne)\(lat)") }
            rifaiCanali()
            mandaSlot(s)
            applicaStato(s)                             // progetto aperto: lo stato salvato era gia' arrivato
        } catch {
            lock.lock(); let mio = s.giro == giro; lock.unlock()
            if mio { erroreSlot(s, nil, "non si carica: \(error)") }
        }
    }

    func cmdTogli(_ n: Int) {
        let s = slot[n]
        if finSlot === s { chiudiFinestra() }               // prima la finestra (serve ancora s.ag)
        lock.lock()
        let ag = s.ag
        s.ag = nil; s.stato = 0; s.nome = ""; s.marca = ""; s.formato = ""; s.msg = ""; s.latenza = 0
        s.pid = ""; s.arriva = []; s.daDare = nil; s.giro += 1
        lock.unlock()
        s.svuotaNote()
        rifaiCanali()
        if let ag = ag {
            Thread.detachNewThread {                    // il motore puo' essere a meta' di un blocco con lui
                usleep(100_000)
                try? ag.mandaRichiesta(midi: [(0, [0xB0, 123, 0])], ingresso: nil)       // All Notes Off
                ag.chiudi()
            }
        }
        mandaSlot(s)
    }

    // ---------------------------------------------------------------- finestra del plugin sull'Amiga
    func cmdGui(_ n: Int) {
        let s = slot[n]
        lock.lock(); let ag = s.ag, pronto = s.stato == 2, amiga = ip, nome = s.nome; lock.unlock()
        guard pronto, let ag, let amiga else { return }
        chiudiFinestra()                                   // una finestra alla volta
        let f = FinestraAmiga(ip: amiga, porta: imp.portaFinestra, titolo: nome, banda: Double(imp.bandaFinestra) * 1024)
        f.agMouse = { [weak ag] t, x, y, sh, ct, al, r in try? ag?.mouse(tipo: t, x: x, y: y, shift: sh, ctrl: ct, alt: al, rotella: r) }
        f.agTasti = { [weak ag] c in try? ag?.tasti(c) }
        f.audioSoffre = { [weak self] in self?.audioSoffre() ?? false }
        f.tettoOra = { [weak self] in self?.tettoFinestra() ?? 0 }
        f.tettoPieno = { [weak self] in self?.tettoFinestra(senzaFreno: true) ?? 0 }
        f.chiusaDaAmiga = { [weak self, weak f] in
            Thread.detachNewThread { if let self, let f, self.fin === f { self.chiudiFinestra() } }
        }
        ag.suImmagine = { [weak f] w, h, _, _, _, dati in f?.daAudioGridder(w: w, h: h, dati: dati) }
        lock.lock(); fin = f; finSlot = s; lock.unlock()
        Thread.detachNewThread { [self] in
            do {
                try f.collega()
                try ag.mostra()                            // la finestra vera sul Mac: AudioGridder ne manda la misura
                log("slot \(n): finestra di \(nome) verso RackFinestra")
            } catch {
                avviso("Finestra del plugin: \(error)")
                lock.lock(); let mia = fin === f; lock.unlock()
                if mia { chiudiFinestra() }
            }
        }
    }

    func chiudiFinestra() {
        lock.lock(); let f = fin, s = finSlot; fin = nil; finSlot = nil; lock.unlock()
        guard let f else { return }
        f.chiudi()
        s?.ag?.suImmagine = nil
        try? s?.ag?.nascondi()
    }

    /// Banda lasciata alla finestra: rete della V4 meno l'audio che sta andando (~190 KB/s per canale vivo; i
    /// parcheggiati non costano). Minimo 40 KB/s: i cambi piccoli passano, le immagini grandi arrivano piu' lente.
    private var ultimoTetto = -1
    /// VSTRack 0.27 (24/12/2026): la CPU vera dell'Amiga ogni 2 s, "cpu|fermo_ms|chi|fila_ms|chi|nome:perc,...".
    /// I FERMI (multitasking fermo oltre 25 ms) subito nel registro, col probabile colpevole: e' il nome dei BUCHI.
    /// Il riepilogo ogni 30 s.
    private var tCpuLog = 0.0
    private func cpuAmiga(_ t: String) {
        let c = t.split(separator: "|", omittingEmptySubsequences: false).map(String.init)
        guard c.count >= 6, let perc = Int(c[0]), let fermo = Int(c[1]), let fila = Int(c[3]) else { return }
        let top = c[5].split(separator: ",").map { p -> String in
            let q = p.split(separator: ":"); return q.count == 2 ? "\(q[0]) \(q[1])%" : String(p) }.joined(separator: ", ")
        if fermo >= 25 { log("AMIGA FERMA \(fermo) ms (multitasking bloccato; probabile: \(c[2])) | CPU \(perc)%, \(top)") }
        regolaFinestra(carica: perc >= 85 || fermo >= 40, calma: perc < 70 && fermo < 25)
        let ora = adesso()
        if ora - tCpuLog >= 30 {
            tCpuLog = ora
            log("AMIGA: CPU \(perc)% | \(top)" + (fila >= 100 ? " | in testa di fila per \(fila) ms: \(c[4])" : ""))
        }
    }

    /// IMMAGINI CHE RALLENTANO DA SOLE (24/12/2026, misura col misuratore di VSTRack 0.27): ogni pacchetto che passa
    /// costa al driver di rete della V4 (v4net.device), che intanto ferma TUTTA l'Amiga: con la finestra di un plugin
    /// aperta arrivava al 67% della CPU e faceva fermi di 32-87 ms (buchi nel suono). Ora, con la finestra aperta:
    /// Amiga sopra l'85% o un fermo da 40 ms -> immagini a meta' (MAI sotto meta'); 8 s sotto il 70% -> +25% ogni 4 s.
    /// Prima scendevano fino al 15% e risalivano solo sotto il 55%: restavano a 25 KB/s e un cambio di preset arrivava
    /// sull'Amiga secondi dopo (utente 24/12: "chi non guarda anche il Mac non vede che ha cambiato il preset").
    private let lockFa = NSLock()
    private var fattoreFin = 1.0, calmiFin = 0
    private func regolaFinestra(carica: Bool, calma: Bool) {
        lock.lock(); let aperta = fin != nil; lock.unlock()
        lockFa.lock()
        let f0 = fattoreFin
        if !aperta { fattoreFin = 1; calmiFin = 0 }
        else if carica { fattoreFin = max(0.5, f0 * 0.5); calmiFin = 0 }
        else if calma { calmiFin += 1; if calmiFin >= 4 && calmiFin % 2 == 0 { fattoreFin = min(1, f0 * 1.25) } }
        else { calmiFin = 0 }
        let f1 = fattoreFin
        lockFa.unlock()
        guard aperta, f1 != f0 else { return }
        let kb = Int(tettoFinestra() / 1024)
        if f1 < f0 { log("finestra: Amiga carica, immagini rallentate a \(kb) KB/s (\(Int(f1 * 100))%)") }
        else if f1 >= 1 { log("finestra: immagini di nuovo a velocita' piena (\(kb) KB/s)") }
    }

    private func tettoFinestra(senzaFreno: Bool = false) -> Double {
        guard imp.reteV4 > 0 else { return 0 }
        // canali IN USO (non parcheggiati), anche se in questo momento l'Amiga tace: proprio quando la rete e' piena
        // i FILL non arrivano, e contare solo i "vivi" alzerebbe il tetto nel momento peggiore
        let vivi = motore.fotografia().filter { !$0.parcheggiato }.count
        let kb = max(40, imp.reteV4 - 190 * vivi)
        if kb != ultimoTetto {
            ultimoTetto = kb
            log("finestra: tetto \(min(kb, imp.bandaFinestra > 0 ? imp.bandaFinestra : kb)) KB/s (rete V4 \(imp.reteV4) meno \(vivi) canali audio)")
        }
        lockFa.lock(); let fa = senzaFreno ? 1 : fattoreFin; lockFa.unlock()
        return max(20, Double(kb) * fa) * 1024
    }

    /// Qualche canale ha la coda sull'Amiga sotto meta' della riserva: la finestra del plugin salta immagini.
    private func audioSoffre() -> Bool {
        motore.fotografia().contains { $0.vivo && $0.coda < max(2, obiettivo / 2) }
    }

    /// Per la finestrella e il log: (slot, nome, immagini mandate, KB, saltate, sorgente) se la finestra e' aperta.
    func fotoFinestra() -> (Int, String, Int, Int, Int, String)? {
        lock.lock(); let f = fin, s = finSlot; lock.unlock()
        guard let f, let s, f.attiva else { return nil }
        return (s.n, s.nome, f.mandate, f.byte / 1024, f.saltate, f.sorgente)
    }

    func cmdImposta(_ n: Int, midi: Int, arne: Int, volume: Int, muto: Int) {
        let s = slot[n]
        lock.lock(); s.midi = midi; s.arne = arne; s.volume = volume; s.muto = muto; lock.unlock()
        rifaiCanali()
        mandaSlot(s)
    }

    // ---------------------------------------------------------------- stato dei plugin (salva / apri progetto)
    static let PEZZO = 32000                        // l'Amiga riceve messaggi fino a 70000 byte

    func cmdLeggiStato(_ n: Int) {
        let s = slot[n]
        Thread.detachNewThread { [self] in
            lockStato.lock(); defer { lockStato.unlock() }       // uno alla volta
            lock.lock(); let ag = s.stato == 2 ? s.ag : nil; lock.unlock()
            do {
                guard let ag = ag else { throw ErroreAG("slot non pronto") }
                let d = try ag.leggiStato()
                guard !d.isEmpty else { throw ErroreAG("stato vuoto") }
                var i = 0
                while i < d.count {
                    let f = min(d.count, i + Self.PEZZO)
                    invia("SPEZ", [UInt8(n), f >= d.count ? 1 : 0] + d[i..<f])
                    i = f
                }
                log("slot \(n): stato di \(s.nome) mandato all'Amiga (\(d.count) byte)")
            } catch {
                log("slot \(n): stato non letto (\(error))")
                invia("SPEZ", [UInt8(n), 2])
            }
        }
    }

    func cmdScriviStato(_ n: Int, ultimo: Bool, _ d: ArraySlice<UInt8>) {
        let s = slot[n]
        lock.lock()
        s.arriva.append(contentsOf: d)
        if !ultimo { lock.unlock(); return }
        s.daDare = s.arriva; s.arriva = []
        lock.unlock()
        Thread.detachNewThread { [self] in applicaStato(s) }
    }

    private func applicaStato(_ s: Slot) {
        lock.lock()
        guard s.stato == 2, let ag = s.ag, let d = s.daDare else { lock.unlock(); return }
        s.daDare = nil
        lock.unlock()
        do { try ag.scriviStato(d); log("slot \(s.n): stato salvato rimesso in \(s.nome) (\(d.count) byte)") }
        catch { log("slot \(s.n): stato non rimesso (\(error))") }
    }

    /// USCI: se cambia la frequenza i plugin pronti si ricaricano col loro stato (AudioGridder lavora alla frequenza
    /// data al caricamento).
    func cmdUscita(_ modo: Int, _ freq: Int) {
        let f = max(8000, min(96000, freq == 0 ? 48000 : freq))
        let vecchia = frequenza()
        lock.lock(); uscitaAHI = modo != 0; freqAHI = f; lock.unlock()
        log("uscita: \(uscitaAHI ? "AHI a \(f) Hz" : "canali Arne")")
        rifaiCanali()
        if frequenza() != vecchia {
            Thread.detachNewThread { [self] in
                for s in slot {
                    lock.lock()
                    guard s.stato == 2, let ag = s.ag else { lock.unlock(); continue }
                    let (pid, midi, arne, vol) = (s.pid, s.midi, s.arne, s.volume)
                    lock.unlock()
                    let st = try? ag.leggiStato()
                    log("slot \(s.n): ricarico \(s.nome) a \(Int(frequenza())) Hz")
                    cmdCarica(s.n, midi: midi, arne: arne, volume: vol, pid: pid)
                    lock.lock(); s.daDare = st; lock.unlock()
                }
            }
        }
    }

    func cmdMixer(_ i: Int, ingresso: Int, uscita: Int, volume: Int, muto: Int, zitto: Int, fx: Int = 1) {
        lock.lock()
        let prima = righe[i]
        righe[i].ingresso = (ingresso == 0 || ingresso == 255 || (4...15).contains(ingresso)) ? ingresso : 0
        if (4...15).contains(uscita) { righe[i].uscita = uscita }
        righe[i].volume = min(200, volume); righe[i].muto = muto != 0 ? 1 : 0; righe[i].zitto = zitto != 0 ? 1 : 0
        righe[i].fx = fx != 0 ? 1 : 0
        let r = righe[i]
        lock.unlock()
        // nel log solo le righe accese, o quella appena spenta (08/12/2026: 4 righe "ingresso spento" a ogni avvio erano rumore)
        if r.ingresso != 0 || prima.ingresso != 0 { log("MIXER riga \(i + 1): ingresso \(r.ingresso == 0 ? "spento" : r.ingresso == 255 ? "TUTTI" : String(r.ingresso)) -> uscita \(r.uscita), volume \(r.volume)%\(r.muto != 0 ? " MUTE" : "")\(r.fx == 0 ? ", FX OFF (bypass)" : "")\(r.zitto != 0 ? ", originale zitto" : "")") }
        rifaiCanali()
    }

    private func scegliCartellaMac() {
        Thread.detachNewThread { [self] in
            let p = Process(); p.executableURL = URL(fileURLWithPath: "/usr/bin/osascript")
            p.arguments = ["-e", "POSIX path of (choose folder with prompt \"Amiga VST Rack: cartella per le registrazioni\")"]
            let o = Pipe(); p.standardOutput = o; p.standardError = Pipe()
            var r = ""
            if (try? p.run()) != nil {
                p.waitUntilExit()
                if p.terminationStatus == 0 {
                    r = String(decoding: o.fileHandleForReading.readDataToEndOfFile(), as: UTF8.self).trimmingCharacters(in: .whitespacesAndNewlines)
                }
            }
            invia("CMAC", Array(r.utf8.prefix(250)))
        }
    }

    // ---------------------------------------------------------------- note
    /// Messaggi MIDI completi -> agli strumenti pronti con quel canale (0 = tutti i canali).
    func smista(_ msgs: [[UInt8]], via: String) {
        if msgs.isEmpty { return }
        let t = adesso()
        lock.lock()
        let pronti = slot[0..<SLOT_MAX].filter { $0.stato == 2 }
        lock.unlock()
        var bit: UInt32 = 0, testo = ""
        for m in msgs {
            if m.count == 1 && m[0] >= 0xF8 { tempo.tempoReale(m[0], t); continue }   // 1.0w: clock e Start/Stop vanno al tempo, non ai plugin
            if m[0] == 0xF2 { if m.count == 3 { tempo.tempoReale(0xF2, t, m[1], m[2]) }; continue }   // 1.0x: posizione nel brano
            if m.count == 3 && (0x90...0x9F).contains(m[0]) && m[2] != 0 {
                testo += String(format: "%.4f\t%d\t%d\t%d\t%@\n", t, Int(m[0] & 15) + 1, Int(m[1]), Int(m[2]), via)
                noteRicevute += 1
                tUltimaNota = adesso()
            }
            let canale = m[0] >= 0x80 && m[0] < 0xF0 ? Int(m[0] & 0x0F) + 1 : 0
            for s in pronti where s.midi == 0 || canale == 0 || s.midi == canale {
                s.aggiungiNota(t, m)
                if canale != 0 { bit |= 1 << UInt32(s.n) }
            }
        }
        if !testo.isEmpty { lockDiario.lock(); diarioTesto += testo; lockDiario.unlock() }
        if bit != 0 { lockLed.lock(); led |= bit; lockLed.unlock() }
    }

    private func ascoltaNoteUDP() {
        guard let u = try? UDP(porta: imp.portaRegia) else { log("note UDP: porta \(imp.portaRegia) occupata"); return }
        var b = [UInt8](repeating: 0, count: 2048)
        while true {
            guard let (n, da) = b.withUnsafeMutableBytes({ u.ricevi($0, attesa: nil) }) else { continue }
            lock.lock(); let ip = self.ip; lock.unlock()
            if n > 4 && b[0] == 0x4D && b[1] == 0x49 && b[2] == 0x44 && b[3] == 0x49 && (ip == nil || da == ip) {
                smista(dividiMIDI(b[4..<n]), via: "udp")
            }
        }
    }

    // ---------------------------------------------------------------- regia
    private func comando(_ tag: String, _ d: [UInt8]) {
        switch tag {
        case "ELEN": cmdElenco(effetti: false)
        case "ELEF": cmdElenco(effetti: true)
        case "CARI" where d.count >= 4 && Int(d[0]) < TOT:
            cmdCarica(Int(d[0]), midi: Int(d[1]), arne: Int(d[2]), volume: Int(d[3]), pid: primoTesto(d[4...]))
        case "TOGL" where d.count >= 1 && Int(d[0]) < TOT: cmdTogli(Int(d[0]))
        case "IMPO" where d.count >= 5 && Int(d[0]) < SLOT_MAX:
            cmdImposta(Int(d[0]), midi: Int(d[1]), arne: Int(d[2]), volume: Int(d[3]), muto: Int(d[4]))
        case "GUI " where d.count >= 1 && Int(d[0]) < TOT: cmdGui(Int(d[0]))
        case "LEGG" where d.count >= 1 && Int(d[0]) < TOT: cmdLeggiStato(Int(d[0]))
        case "SCRI" where d.count >= 2 && Int(d[0]) < TOT: cmdScriviStato(Int(d[0]), ultimo: d[1] != 0, d[2...])
        case "MIDI" where !d.isEmpty: smista(dividiMIDI(d[...]), via: "tcp")
        case "USCI" where d.count >= 5: cmdUscita(Int(d[0]), u32be(d, 1))
        case "RISE" where d.count >= 1:
            riservaAuto = d[0] & 0x80 != 0
            riservaBase = max(4, min(20, Int(d[0] & 0x7F)))
            obiettivo = riservaBase
            log("riserva audio: \(obiettivo) blocchi (~\(obiettivo * 256 * 1000 / 47931) ms)\(riservaAuto ? ", AUTOMATICA (cresce solo se arrivano buchi)" : "")")
        case "MIXR" where d.count >= 6 && Int(d[0]) < RIGHE:
            // VSTRack 0.18 aggiunge: [6] ingresso vero, [7] FX (1 ON / 0 OFF = bypass: suono pulito sulla stessa uscita)
            let ing = d.count >= 8 ? Int(d[6]) : Int(d[1]), fx = d.count >= 8 ? Int(d[7]) : 1
            cmdMixer(Int(d[0]), ingresso: ing, uscita: Int(d[2]), volume: Int(d[3]), muto: Int(d[4]), zitto: Int(d[5]), fx: fx)
        case "REGI" where d.count >= 3:
            if d[0] != 0 { reg.avvia(formato: Int(d[1]), dove: Int(d[2]), cartella: primoTesto(d[3...], latin: d[2] != 0), frequenza: frequenza()) }
            else { reg.ferma() }
        case "TEMP" where d.count >= 3:             // VSTRack 0.22: BPM in decimi (2 byte) e 1 = sempre dal rack
            tempo.dalRack(decimi: Int(d[0]) << 8 | Int(d[1]), soloRack: d[2] != 0, aMano: d.count >= 4 && d[3] != 0)
        case "CMAC": scegliCartellaMac()
        case "SERI" where d.count >= 1:             // 1.0z: "Attiva MED: dal cavo FTDI" = note e clock di OctaMED dal cavo
            if d[0] != 0 { cavo.accendi() } else { cavo.spegni() }
        case "STAT": for s in slot { mandaSlot(s) }
        case "CPUA": cpuAmiga(String(decoding: d, as: UTF8.self))
        default: break                              // le etichette sconosciute si saltano
        }
    }

    func ascolta() {
        let ls: Ascoltatore
        do { ls = try Ascoltatore(porta: imp.portaRegia) }
        catch { log("PORTA \(imp.portaRegia) OCCUPATA: c'e' gia' un Bridge acceso? (\(error))"); return }
        log("Bridge Swift \(VERSIONE) pronto: aspetto VSTRack dall'Amiga sulla porta \(imp.portaRegia)")
        while true {
            guard let (c, da) = try? ls.accetta() else { continue }
            let nuova = imp.amiga.isEmpty ? da : imp.amiga
            lock.lock()
            if let vecchia = ip, vecchia != nuova { log("Amiga nuova (\(da)): i canali ripartono verso di lei") }
            ip = nuova; collegatoDa = da
            lock.unlock()
            lockInvio.lock(); self.c = c; lockInvio.unlock()
            log("VSTRack collegato da \(da)")
            cana = -1
            lockLed.lock(); tempoDetto = []; lockLed.unlock()                    // 1.0x: il tempo si ridice al rack nuovo
            rifaiCanali()
            do {
                while true {
                    let h = try c.leggi(8, attesa: nil)
                    let n = u32be(h, 4)
                    if n > 65536 { throw ErroreRete.sistema("messaggio troppo lungo (\(n))") }
                    let tag = String(decoding: h[0..<4], as: UTF8.self)
                    comando(tag, try c.leggi(n, attesa: 30))
                }
            } catch {
                log("Regia chiusa (\(error)). I plugin restano caricati e suonano; aspetto che VSTRack torni.")
            }
            cavo.spegni(motivo: ", VSTRack scollegato")    // 1.0z: il cavo torna libero; il rack lo richiede quando torna
            lockInvio.lock(); self.c = nil; lockInvio.unlock()
            lock.lock(); collegatoDa = ""; lock.unlock()
            c.chiudi()
        }
    }

    var collegato: Bool { lockInvio.lock(); defer { lockInvio.unlock() }; return c != nil }

    // ---------------------------------------------------------------- per la finestrella
    struct Foto {
        struct S { var n = 0, stato = 0, midi = 0, arne = 0, volume = 0, muto = 0, latenza = 0; var nome = "", marca = "", msg = "" }
        var collegatoDa = "", amiga = "", agsAcceso = false, agsVersione = ""
        var slot: [S] = [], righe: [Riga] = [], canali: [StatoCanale] = []
        var ahi = false, freq = FREQ, obiettivo = 8, renderMedio = 0.0, renderMax = 0.0, auto = false
        var registra = false, secondiReg = 0, note = 0
    }
    private var tempoDetto: [UInt8] = []             // ultimo "TEMR" mandato (lockLed)
    private var renderMaxGUI = 0.0
    func fotoGUI() -> Foto {
        var f = Foto()
        lock.lock()
        f.collegatoDa = collegatoDa; f.amiga = ip ?? ""
        f.slot = slot.filter { $0.stato != 0 }.map { Foto.S(n: $0.n, stato: $0.stato, midi: $0.midi, arne: $0.arne, volume: $0.volume,
                                                          muto: $0.muto, latenza: $0.latenza, nome: $0.nome, marca: $0.marca, msg: $0.msg) }
        f.righe = righe; f.ahi = uscitaAHI; f.freq = uscitaAHI ? Double(freqAHI) : FREQ
        lock.unlock()
        f.agsAcceso = agsAcceso; f.agsVersione = agsVersione
        f.canali = motore.fotografia(); f.obiettivo = obiettivo; f.auto = riservaAuto
        f.renderMedio = motore.renderMedioGUI; f.renderMax = motore.renderMaxGUI
        f.registra = reg.registra; f.secondiReg = reg.secondi; f.note = noteRicevute
        return f
    }

    // ---------------------------------------------------------------- fili di servizio
    func avvia() {
        motore.avvia()
        Thread.detachNewThread { [self] in ascoltaNoteUDP() }
        Thread.detachNewThread { [self] in                    // LED MIDI: al massimo ~12 volte al secondo
            while true {
                usleep(80_000)
                lockLed.lock(); let m = led; led = 0; lockLed.unlock()
                if m != 0 { invia("LEDM", [UInt8(m >> 8 & 255), UInt8(m & 255)]) }
                let tr = tempo.perRack(adesso())                  // 1.0x: BPM e sorgente per il pannello ("TEMR"), solo se cambia
                if collegato {
                    lockLed.lock(); let nuovo = tr != tempoDetto; tempoDetto = tr; lockLed.unlock()
                    if nuovo { invia("TEMR", tr) }
                }
            }
        }
        Thread.detachNewThread { [self] in                    // LED del Bridge e di AudioGridderServer, ogni 2 s
            while true {
                let (acceso, v) = statoAGS()
                agsAcceso = acceso; agsVersione = v
                if collegato { invia("SERV", [acceso ? 1 : 0] + testo(VERSIONE, acceso ? v : "")) }
                sleep(2)
            }
        }
        Thread.detachNewThread { [self] in                    // ogni 5 s: diario delle note sul disco e riga nel log
            var buchiPrima: [Int: Int] = [:], persiPrima: [Int: Int] = [:], pieniPrima: [Int: Int] = [:]
            var recupPrima: [Int: Int] = [:]
            var pausaPrima: [Int: Double] = [:], fermoPrima = 0.0      // finestra di 5 s precedente: il buco puo' cadere a cavallo
            while true {
                sleep(5)
                let (dg, lavoro) = motore.leggiDiagnosi()
                riservaTornaBase()
                rifaiCanali()                                     // i canali parcheggiati scaduti si spengono
                // LATENZA dei plugin (08/12/2026: Ozone 11 faceva uscire la sua riga del MIXER quasi 1 s dopo i sample di
                // OctaMED): ogni cambio va nel log, nella finestrella e all'Amiga.
                for s in slot {
                    lock.lock()
                    let ag = s.stato == 2 ? s.ag : nil, prima = s.latenza
                    let l = ag?.latenzaOra ?? prima
                    if ag != nil && l != prima { s.latenza = l }
                    lock.unlock()
                    if ag != nil && l != prima {
                        let dove = s.n >= EFF_BASE ? "MIXER riga \((s.n - EFF_BASE) / POSTI + 1) effetto \((s.n - EFF_BASE) % POSTI + 1)" : "slot \(s.n)"
                        log("latenza: \(dove) \(s.nome) ora \(l) campioni = \(Int(Double(l) / frequenza() * 1000)) ms\(l > 2400 ? " (TANTA: quella parte suona in ritardo rispetto ai sample di OctaMED)" : "")")
                        mandaSlot(s)
                    }
                }
                lockDiario.lock(); let t = diarioTesto; diarioTesto = ""; lockDiario.unlock()
                if !t.isEmpty { diario?.write(Data(t.utf8)) }
                let pronti = slot.filter { $0.stato == 2 }.count
                if pronti == 0 { continue }
                let c = motore.fotografia()
                let (medio, mx) = motore.leggiRender()
                let righe = c.map { "\($0.numero == 0 ? "AHI" : "Arne \($0.numero)"): coda \($0.coda) buchi \($0.buchi) volume \(100 * $0.picco / 32767)%\($0.limitati > 0 ? " limitati \($0.limitati)" : "")" }
                log("\(pronti) slot, rete audio ~\(c.filter { $0.vivo }.count * (uscitaAHI ? freqAHI * 4 / 1024 : 188)) KB/s, blocco medio \(String(format: "%.2f", medio)) ms max \(String(format: "%.1f", mx)) ms | " + righe.joined(separator: " | ")
                    + (fotoFinestra().map { " | finestra: \($0.2) immagini, \($0.3) KB, saltate \($0.4)" } ?? ""))
                // DI CHI E' IL BUCO: solo quando i buchi crescono, una riga con il verdetto e i numeri che lo dicono
                let riservaMs = Double(obiettivo) * Double(BLOCCO) / FREQ * 1000
                let fermo = max(mx, lavoro), fermo2 = max(fermo, fermoPrima)
                defer { fermoPrima = fermo }
                for st in c {
                    let n = st.numero, d = dg[n] ?? Diagnosi()
                    let pausa2 = max(d.pausaMax, pausaPrima[n] ?? 0)
                    pausaPrima[n] = d.pausaMax
                    let nuovi = st.buchi - (buchiPrima[n] ?? st.buchi)
                    let persiTot = d.persi.map { $0 - (d.recuperati ?? 0) }      // persi e NON recuperati (RackA1 0.7)
                    let persi = persiTot.map { $0 - (persiPrima[n] ?? $0) } ?? 0
                    let recup = d.recuperati.map { $0 - (recupPrima[n] ?? $0) } ?? 0
                    if let x = d.recuperati { recupPrima[n] = x }
                    let pieni = d.pieni.map { $0 - (pieniPrima[n] ?? $0) } ?? 0
                    buchiPrima[n] = st.buchi
                    if let x = persiTot { persiPrima[n] = x }
                    if let x = d.pieni { pieniPrima[n] = x }
                    if recup > 0 && nuovi <= 0 && persi <= 0 && pieni <= 0 {
                        log("RECUPERATI \(n == 0 ? "AHI" : "Arne \(n)"): \(recup) pacchetti persi in rete e rimandati in tempo (nessun tic)")
                        continue
                    }
                    if nuovi <= 0 && persi <= 0 && pieni <= 0 {
                        if d.previsti >= 4 {
                            log("RICHIESTE IN RITARDO \(n == 0 ? "AHI" : "Arne \(n)"): pausa max \(Int(d.pausaMax)) ms, mandati \(d.previsti) blocchi senza aspettare (nessun buco)"
                                + fermiA1(d))
                        }
                        continue
                    }
                    let chi: String
                    if persi > 0 { chi = "pacchetti di suono PERSI nella rete verso l'Amiga (\(persi))" }
                    // 08/12/2026 (download da Google Drive sul Mac): pausa 148 ms ma giro del filo 147 ms = era il MAC
                    // fermo, e le richieste dell'Amiga erano solo rimaste in attesa di essere lette. Prima il Mac.
                    else if fermo2 >= riservaMs * 0.6 && fermo2 >= pausa2 * 0.7 { chi = "il MAC si e' fermato \(Int(fermo2)) ms (AudioGridder lento o Mac molto occupato)" }
                    else if pausa2 >= riservaMs * 0.6 { chi = "l'AMIGA non ha chiesto suono per \(Int(pausa2)) ms (Amiga occupata, o rete verso il Mac ferma)" }
                    else if fermo2 >= riservaMs * 0.6 { chi = "il MAC si e' fermato \(Int(fermo2)) ms (blocco o Bridge)" }
                    else if pieni > 0 { chi = "coda dell'Amiga PIENA: \(pieni) pezzi buttati (il Mac ha mandato troppo)" }
                    else { chi = "nessuna pausa vista dal Mac: suono arrivato tardi all'Amiga (rete) o Amiga che non ha suonato in tempo" }
                    log("\(nuovi > 0 ? "BUCHI" : "PERSI") \(n == 0 ? "AHI" : "Arne \(n)") +\(nuovi > 0 ? nuovi : persi): \(chi) | pausa max \(Int(d.pausaMax)) ms (oltre 25 ms: \(d.pauseLunghe)), "
                        + "coda minima \(d.codaMin == Int.max ? -1 : d.codaMin) su \(obiettivo), blocco max \(String(format: "%.1f", mx)) ms, "
                        + "giro max \(String(format: "%.1f", lavoro)) ms, persi \(d.persi == nil ? "? (RackA1 vecchio)" : String(persi)), pieni \(d.pieni == nil ? "?" : String(pieni)), recuperati \(d.recuperati == nil ? "?" : String(recup)), rimandati \(d.rimandati), "
                        + "mandati senza richiesta \(d.previsti)" + fermiA1(d))
                }
            }
        }
        Thread.detachNewThread { [self] in ascolta() }
    }

    /// AudioGridderServer gira? (si guarda fra i processi: collegarsi per prova disturberebbe il server) + versione.
    private func statoAGS() -> (Bool, String) {
        let n = proc_listallpids(nil, 0)
        var pids = [pid_t](repeating: 0, count: Int(n) + 64)
        let k = pids.withUnsafeMutableBytes { proc_listallpids($0.baseAddress, Int32($0.count)) }
        var path = [CChar](repeating: 0, count: 4096)
        for p in pids.prefix(Int(max(0, k))) where p > 0 {
            var nome = [CChar](repeating: 0, count: 256)
            proc_name(p, &nome, 256)
            if String(cString: nome) == "AudioGridderServer" {
                var v = ""
                if proc_pidpath(p, &path, 4096) > 0 {
                    let s = String(cString: path)
                    if let r = s.range(of: ".app/") {
                        let plist = String(s[..<r.lowerBound]) + ".app/Contents/Info.plist"
                        v = (NSDictionary(contentsOfFile: plist)?["CFBundleShortVersionString"] as? String) ?? ""
                    }
                }
                return (true, v)
            }
        }
        return (false, "")
    }

    func chiudi() {
        chiudiFinestra()
        reg.ferma()
        for s in slot where s.stato == 1 || s.stato == 2 { cmdTogli(s.n) }
        usleep(300_000)
    }
}
