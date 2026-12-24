// Motore.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
//
// IL MOTORE DELL'AUDIO. Differenza principale dal Bridge Python: UN SOLO filo dell'audio, ad alta priorita', serve
// tutti i canali Arne insieme (poll su tutte le porte dei RackA1). L'Amiga fa da orologio: ogni "FILL" di un RackA1
// dice quanti blocchi gli mancano; quando la coda di quel canale e' vuota il motore fa UN blocco nuovo per TUTTI
// (strumenti -> righe del MIXER con i loro effetti -> uscite), e i plugin lavorano in parallelo (prima si mandano
// tutte le richieste ad AudioGridder, poi si leggono le risposte).
import Foundation
import Darwin

let FREQ = 3546895.0 / 74.0                         // Arne: 47931 Hz
let BLOCCO = 256
let SLOT_MAX = 16                                   // strumenti: slot 0..15
let EFF_BASE = 16, RIGHE = 4, POSTI = 3             // MIXER: effetti negli slot 16..27 (16 + riga*3 + posto)
let TOT = EFF_BASE + RIGHE * POSTI
let CODA_MAX = 16                                   // blocchi al massimo in attesa per un canale

final class Slot: @unchecked Sendable {
    let n: Int
    var stato = 0                                   // 0 vuoto, 1 si carica, 2 pronto, 3 errore
    var midi = 0, arne = 14, volume = 100, muto = 0
    var nome = "", marca = "", formato = "", msg = "", pid = ""
    var latenza = 0
    var ag: AudioGridder?
    var giro = 0                                    // cresce a ogni carica/togli: un caricamento vecchio non vince
    var arriva: [UInt8] = []                        // stato del plugin che arriva dall'Amiga a pezzi ("SCRI")
    var daDare: [UInt8]?                            // stato completo da dare al plugin appena e' pronto
    // note in attesa: (ora d'arrivo sul Mac, messaggio)
    private var note: [(Double, [UInt8])] = []
    private let lockNote = NSLock()
    var uscita: [Float] = []                        // risposta di AudioGridder (planare), riusata
    init(_ n: Int) { self.n = n }

    func aggiungiNota(_ t: Double, _ m: [UInt8]) { lockNote.lock(); note.append((t, m)); lockNote.unlock() }
    func svuotaNote() { lockNote.lock(); note.removeAll(); lockNote.unlock() }

    /// Note per il blocco che comincia all'istante di flusso 'inizio'. Ogni nota suona a t + anticipo (ritardo FISSO):
    /// va nel campione giusto di questo blocco o aspetta il suo.
    func prendiNote(inizio: Double, anticipo: Double, freq: Double) -> [(Int, [UInt8])] {
        lockNote.lock(); defer { lockNote.unlock() }
        if note.isEmpty { return [] }
        var out: [(Int, [UInt8])] = [], resta: [(Double, [UInt8])] = []
        for (t, m) in note {
            let off = Int(((t + anticipo - inizio) * freq).rounded())
            if off >= BLOCCO && Double(off) < freq { resta.append((t, m)) }      // (piu' di 1 s avanti = subito)
            else { out.append((max(0, min(BLOCCO - 1, off)), m)) }
        }
        note = resta
        return out
    }
}

struct Riga {                                       // una riga del MIXER
    var ingresso = 0, uscita = 13, volume = 100, muto = 0, zitto = 1
    var fx = 0                                      // 0 = FX OFF (di serie dal 13/12/2026): bypass, l'ingresso esce pulito sulla stessa uscita (08/12/2026)
}

/// Un canale Arne (o l'uscita AHI, canale 0): la porta verso il suo RackA1/RackAHI e la sua coda di blocchi.
final class Canale {
    let numero: Int
    let u: UDP
    var dest: sockaddr_in
    var seq = 0xFFFF
    var coda: [[Float]] = []                        // blocchi stereo intrecciati pronti
    var ultimoFill = 0.0
    var fillVero = 0.0                              // ultimo FILL arrivato davvero dal RackA1
    var buchiBase: Int?
    var ultimoSeq = 0                               // ultimo numero ricevuto da RackA1 (dal FILL)
    var prev = Previsione(passo: Double(BLOCCO) / FREQ)     // 1.0y: quanto ha suonato Arne se il FILL tarda
    // 09/12/2026: PARCHEGGIATO = canale appena lasciato, tenuto in vita (il RackA1 sull'Amiga resta acceso) ma SENZA
    // suono: mandargli silenzio costava ~188 KB/s; con 3 canali la V4 passava i ~600 KB/s e Miami fermava tutto
    // (00:39:53, tutto zitto girando gli ingressi del FX). Torna a suonare appena serve di nuovo.
    var parcheggiato = false
    // per la finestrella e il log
    var stCoda = 0, stBuchi = 0, stBlocchi = 0, stPicco = 0
    // LIMITATORE (08/12/2026): 4 plugin sommati sullo stesso canale passavano il fondo scala e il taglio netto a
    // 32767 faceva gli scoppiettii (barra del volume ferma al 100% per ~50 s nella misura delle 16:12).
    var guad: Float = 1                             // guadagno del limitatore (1 = non tocca niente)
    var limitati = 0                                // blocchi abbassati dal limitatore (da quando il canale e' aperto)
    var pacchetto = [UInt8](repeating: 0, count: 8 + BLOCCO * 4)
    // 0.7: gli ultimi 64 pacchetti mandati, per rimandare quelli che la rete perde ("RIMA" da RackA1 0.7)
    var mandati = [[UInt8]](repeating: [UInt8](repeating: 0, count: 8 + BLOCCO * 4), count: 64)
    var mandatiSeq = [Int](repeating: -1, count: 64)
    var mandatiLen = [Int](repeating: 8 + BLOCCO * 4, count: 64)
    // 1.0z (24/12/2026): RackA1 0.9 dice nel FILL che capisce il SILENZIO CORTO: un blocco di zeri parte in 8 byte invece
    // di 1032. Tre canali zitti erano ~564 KB/s di zeri e l'Amiga stava al 98% senza suonare niente.
    var silenzioCorto = false
    // 1.0z: RackA1 0.10 (capacita' bit 1) capisce "N blocchi di silenzio" in un pacchetto da 10 byte e manda FILL RADI
    // (ogni 2-4 blocchi): conta il numero dei pacchetti, non i byte (v4net al 51% con soli pacchetti da 8 byte)
    var multi = false
    var ultimoZitto = true                          // l'ultimo blocco mandato era silenzio
    // FILL radi: in silenzio arrivano ogni 4 blocchi e la coda scende di 4 prima di riempirsi (prima di 1). Un fermo
    // dell'Amiga di 39 ms ogni minuto (24/12/2026, sempre al secondo :34) faceva un buco: in silenzio 2 blocchi in piu'.
    // Suonando no: li' i FILL vengono ogni 2 blocchi e il ritardo delle note non deve crescere.
    var extra: Int { multi && ultimoZitto ? 2 : 0 }
    var attesaPrimo = 0, attesaN = 0                // silenzi tenuti da parte per il prossimo pacchetto multiplo
    var corto = [UInt8](repeating: 0, count: 10)
    init(_ numero: Int, dest: sockaddr_in) throws {
        self.numero = numero; self.dest = dest
        u = try UDP()
        pacchetto[0] = 0x41; pacchetto[1] = 0x52; pacchetto[2] = 0x4E; pacchetto[3] = 0x45     // "ARNE"
        pacchetto[6] = UInt8(BLOCCO >> 8); pacchetto[7] = UInt8(BLOCCO & 255)
    }
}

/// DI CHI E' IL BUCO (08/12/2026, l'utente: il ritardo e' FONDAMENTALE, la riserva deve stare corta). Ogni 5 s il log
/// riceve, per canale: la pausa piu' lunga fra due FILL (l'Amiga ne manda uno a ogni blocco suonato, ~5 ms), quante
/// pause oltre 25 ms, la coda piu' bassa vista, i pacchetti persi in rete e buttati a coda piena (RackA1 0.7).
struct Diagnosi { var pausaMax = 0.0, pauseLunghe = 0, codaMin = Int.max, persi: Int?, pieni: Int?, recuperati: Int?, rimandati = 0
    var previsti = 0                                // 1.0y: blocchi mandati senza aspettare il FILL in ritardo
    var a1: [Int]? }                                // RackA1 0.8: suoi fermi piu' lunghi, in us (sveglia, ricezione, invio)

/// Fotografia per la finestrella e il log (presa senza fermare l'audio).
/// Linea di ritardo stereo intrecciata (compensazione del ritardo degli effetti). Scrive sempre: cambiando il ritardo
/// la storia c'e' gia'.
final class Ritardo {
    static let CAP = 65536                          // fotogrammi (~1,36 s a 48 kHz)
    private var b = [Float](repeating: 0, count: 2 * Ritardo.CAP)
    private var w = 0
    func passa(_ x: [Float], _ d0: Int) -> [Float] {
        let n = x.count / 2, d = max(0, min(Ritardo.CAP - n - 1, d0))
        var y = [Float](repeating: 0, count: x.count)
        for i in 0..<n {
            let wi = (w + i) & (Ritardo.CAP - 1)
            b[2 * wi] = x[2 * i]; b[2 * wi + 1] = x[2 * i + 1]
            let ri = (w + i - d + Ritardo.CAP) & (Ritardo.CAP - 1)
            y[2 * i] = b[2 * ri]; y[2 * i + 1] = b[2 * ri + 1]
        }
        w = (w + n) & (Ritardo.CAP - 1)
        return y
    }
}

struct StatoCanale { var numero = 0, coda = 0, buchi = 0, picco = 0, limitati = 0; var vivo = false; var parcheggiato = false }   // vivo = FILL nell'ultimo secondo

final class Motore: @unchecked Sendable {
    unowned let sv: Servizio
    private var canali: [Int: Canale] = [:]         // SOLO il filo dell'audio li tocca
    private let lockVoluti = NSLock()
    private var voluti: Set<Int> = [], ipVoluto: String?, cambiati = true
    private var pos = 0                             // campioni preparati finora (orologio del flusso)
    private var anticipo: Double?
    private let zero = [Float](repeating: 0, count: BLOCCO * 2)
    private var planare = [Float](repeating: 0, count: BLOCCO * 2)
    // misure
    private let lockStato = NSLock()
    private var stato: [StatoCanale] = []
    private(set) var renderMax = 0.0               // ms, il blocco piu' lento dall'ultima lettura
    private(set) var renderMedio = 0.0
    private var renderMaxFinestra = 0.0, tRenderMax = 0.0
    private var diag: [Int: Diagnosi] = [:]         // sotto lockStato
    private var lavoroMax = 0.0                     // ms: il giro del filo audio piu' lungo (fra un poll e l'altro)
    /// Per il log ogni 5 s: diagnosi per canale e giro piu' lungo del filo; poi si ricomincia.
    func leggiDiagnosi() -> ([Int: Diagnosi], Double) {
        lockStato.lock(); defer { lockStato.unlock() }
        let r = (diag, lavoroMax)
        for k in diag.keys { diag[k]!.pausaMax = 0; diag[k]!.pauseLunghe = 0; diag[k]!.codaMin = Int.max; diag[k]!.previsti = 0; diag[k]!.a1 = nil }
        lavoroMax = 0
        return r
    }
    /// Per la finestrella: medio e massimo degli ultimi ~5 s (senza toccare quelli del log).
    var renderMedioGUI: Double { lockStato.lock(); defer { lockStato.unlock() }; return renderMedio }
    var renderMaxGUI: Double { lockStato.lock(); defer { lockStato.unlock() }; return renderMaxFinestra }

    init(_ sv: Servizio) { self.sv = sv }

    /// Dalla regia: quali canali devono suonare e verso quale Amiga.
    func imposta(canali c: Set<Int>, ip: String?, parcheggiati p: Set<Int> = []) {
        lockVoluti.lock()
        if voluti != c || ipVoluto != ip || parcVoluti != p { voluti = c; ipVoluto = ip; parcVoluti = p; cambiati = true }
        lockVoluti.unlock()
    }
    private var parcVoluti: Set<Int> = []

    func fotografia() -> [StatoCanale] { lockStato.lock(); defer { lockStato.unlock() }; return stato }
    func leggiRender() -> (Double, Double) {
        lockStato.lock(); defer { lockStato.unlock() }
        let r = (renderMedio, renderMax); renderMax = 0
        return r
    }

    func avvia() {
        let t = Thread { [self] in filo() }
        t.name = "audio"
        t.qualityOfService = .userInteractive
        t.stackSize = 1 << 20
        t.start()
    }

    // ---------------------------------------------------------------- il filo dell'audio
    private func filo() {
        alzaPriorita()
        var buf = [UInt8](repeating: 0, count: 256)
        var pf: [pollfd] = []
        var ordine: [Canale] = []
        var ultimaFoto = 0.0
        while true {
            sincronizza()
            ordine = Array(canali.values)
            pf = ordine.map { pollfd(fd: $0.u.fd, events: Int16(POLLIN), revents: 0) }
            let r = pf.isEmpty ? (usleep(100_000), Int32(0)).1 : poll(&pf, nfds_t(pf.count), tagliato ? 0 : ordine.contains { $0.buchiBase != nil && !$0.parcheggiato } ? 5 : 200)   // suono lasciato a meta': subito
            let ora = adesso()
            tGiro = ora; tagliato = false
            if r > 0 {
                for (k, c) in ordine.enumerated() where pf[k].revents & Int16(POLLIN) != 0 {
                    while let (n, _) = buf.withUnsafeMutableBytes({ c.u.ricevi($0, attesa: 0) }) {
                        if n >= 16 && buf[0] == 0x46 && buf[1] == 0x49 && buf[2] == 0x4C && buf[3] == 0x4C { fill(c, buf, n, ora) }
                        else if n >= 8 && buf[0] == 0x52 && buf[1] == 0x49 && buf[2] == 0x4D && buf[3] == 0x41 { rimanda(c, u16be(buf, 4), u16be(buf, 6)) }
                    }
                }
            }
            defer {                                         // quanto e' durato questo giro (lavoro + eventuali fermi del Mac)
                let ms = (adesso() - ora) * 1000
                if !ordine.isEmpty { lockStato.lock(); if ms > lavoroMax { lavoroMax = ms }; lockStato.unlock() }
            }
            for c in ordine { prevedi(c, adesso()) }
            for c in ordine where ora - c.ultimoFill > 1.0 && !c.parcheggiato {       // RackA1 zitto (non ancora acceso?): si riparte piano
                manda(c, sv.obiettivo, zitto: true); c.ultimoFill = ora
            }
            if ora - ultimaFoto > 0.25 {
                ultimaFoto = ora
                let f = ordine.sorted { $0.numero < $1.numero }.map { StatoCanale(numero: $0.numero, coda: $0.stCoda, buchi: $0.stBuchi, picco: $0.stPicco, limitati: $0.limitati, vivo: ora - $0.fillVero < 1 && !$0.parcheggiato, parcheggiato: $0.parcheggiato) }
                for c in ordine { c.stPicco = 0 }           // il volume e' quello degli ultimi 0,25 s (prima restava al massimo di sempre)
                lockStato.lock(); stato = f; lockStato.unlock()
            }
        }
    }

    /// FILL: u16 ultimo seq suonato, u16 coda, u32 buchi totali, u32 suonati
    private func fill(_ c: Canale, _ p: [UInt8], _ n: Int, _ ora: Double) {
        let ultimo = u16be(p, 4), coda = u16be(p, 6), buchiTot = u32be(p, 8)
        let pausa = c.fillVero > 0 && ora - c.fillVero < 1 ? (ora - c.fillVero) * 1000 : 0
        lockStato.lock()
        var d = diag[c.numero] ?? Diagnosi()
        if pausa > d.pausaMax { d.pausaMax = pausa }
        if pausa > (c.multi ? 35 : 25) { d.pauseLunghe += 1 }         // FILL radi: 4 blocchi = 21 ms sono normali
        if coda < d.codaMin { d.codaMin = coda }
        if n >= 24 { d.persi = u32be(p, 16); d.pieni = u32be(p, 20) }      // RackA1 0.7
        if n >= 28 { d.recuperati = u32be(p, 24) }
        if n >= 40 { let v = [u32be(p, 28), u32be(p, 32), u32be(p, 36)]; d.a1 = d.a1.map { zip($0, v).map { max($0, $1) } } ?? v }
        if n >= 44 && !c.multi && u32be(p, 40) & 2 != 0 { c.multi = true; log("canale \(c.numero == 0 ? "AHI" : "Arne \(c.numero)"): RackA1 0.10, silenzio a pacchetti multipli e FILL radi") }
        if n >= 44 && !c.silenzioCorto && u32be(p, 40) & 1 != 0 { c.silenzioCorto = true; log("canale \(c.numero == 0 ? "AHI" : "Arne \(c.numero)"): RackA1 0.9, il silenzio parte corto (8 byte)") }
        diag[c.numero] = d
        lockStato.unlock()
        c.prev.fill(suonati: u32be(p, 12), buchi: buchiTot, ora)
        c.ultimoSeq = ultimo
        if c.parcheggiato { c.stCoda = coda; c.ultimoFill = ora; c.fillVero = ora; return }   // niente suono, niente conti
        if let b = c.buchiBase, buchiTot < b { c.buchiBase = nil }         // RackA1 ripartito: si ricomincia a contare
        if c.buchiBase == nil && coda >= sv.obiettivo - 2 { c.buchiBase = buchiTot }
        if let b = c.buchiBase {
            if buchiTot - b > c.stBuchi { sv.buchiVisti() }                // riserva automatica: puo' crescere
            c.stBuchi = buchiTot - b
        }
        c.stCoda = coda
        c.ultimoFill = ora; c.fillVero = ora
        var inVolo = (c.seq - ultimo) & 0xFFFF
        if inVolo > 1000 { inVolo = 0 }
        let serve = sv.obiettivo + c.extra - coda - inVolo
        if serve > 0 { manda(c, serve, zitto: false) }
    }

    /// 1.0y: il FILL non arriva da piu' di 12 ms (di norma ogni 5,3): si continua al passo di Arne, al massimo per 0,4 s.
    /// Solo canali Arne (AHI prende il suono a pezzi suoi) gia' in corsa.
    private func prevedi(_ c: Canale, _ ora: Double) {
        let ritardo = ora - c.fillVero
        guard c.numero != 0, !c.parcheggiato, c.buchiBase != nil, ritardo > (c.multi ? 0.030 : 0.012), ritardo < 0.4 else { return }
        let inVolo = (c.seq - c.ultimoSeq) & 0xFFFF
        guard inVolo < 1000 else { return }
        let serve = sv.obiettivo + c.extra - max(0, c.stCoda + inVolo - c.prev.finiti(ora))
        guard serve > 0 else { return }
        let fatti = manda(c, serve, zitto: false)
        lockStato.lock(); diag[c.numero, default: Diagnosi()].previsti += fatti; lockStato.unlock()
    }

    /// RackA1 0.7 chiede di nuovo i pacchetti persi: si rimandano subito, se sono ancora fra gli ultimi 64.
    private func rimanda(_ c: Canale, _ primo: Int, _ quanti: Int) {
        var fatti = 0
        for i in 0..<min(quanti, 16) {
            let q = (primo + i) & 0xFFFF, k = q & 63
            guard c.mandatiSeq[k] == q else { continue }
            let l = c.mandatiLen[k]
            c.mandati[k].withUnsafeBytes { c.u.manda(UnsafeRawBufferPointer(rebasing: $0[0..<l]), a: c.dest) }
            fatti += 1
        }
        lockStato.lock(); diag[c.numero, default: Diagnosi()].rimandati += fatti; lockStato.unlock()
    }

    // 1.0z: un giro del filo non fa piu' di ~4 ms di suono nuovo, poi torna a leggere la rete. Con un plugin pesante
    // (3-6 ms a blocco, visto col Bridge Windows su ARM il 23/12/2026) 20 blocchi di fila erano 70-80 ms senza leggere
    // i FILL: pause finte, previsione che esagera, coda dell'Amiga piena. Con i plugin leggeri non cambia niente.
    private static let giroMax = 0.004
    private var tGiro = 0.0, tagliato = false

    /// blocchi davvero mandati (meno di n se il giro e' gia' durato abbastanza: il resto lo chiede il prossimo FILL)
    @discardableResult
    private func manda(_ c: Canale, _ n: Int, zitto: Bool) -> Int {
        defer { svuota(c) }                         // i silenzi tenuti da parte partono prima di tornare
        for giro in 0..<max(0, n) {
            var x: [Float]? = nil
            if !zitto {
                if c.coda.isEmpty && giro > 0 && adesso() - tGiro > Motore.giroMax { tagliato = true; return giro }
                if c.coda.isEmpty { rendi() }
                if !c.coda.isEmpty { x = c.coda.removeFirst() }
            }
            var piccoVero = 0                       // prima del limitatore: la barra mostra anche quanto si passa il 100%
            if x != nil, sv.limitatore { piccoVero = limita(c, &x!) }
            c.seq = (c.seq + 1) & 0xFFFF
            c.pacchetto[4] = UInt8(c.seq >> 8); c.pacchetto[5] = UInt8(c.seq & 255)
            var picco = 0
            c.pacchetto.withUnsafeMutableBufferPointer { p in
                var j = 8
                if let x = x {
                    for v in x {
                        let s = Int32(max(-32768, min(32767, (v * 32767).rounded())))
                        if abs(Int(s)) > picco { picco = abs(Int(s)) }
                        p[j] = UInt8(truncatingIfNeeded: s >> 8); p[j + 1] = UInt8(truncatingIfNeeded: s); j += 2
                    }
                } else {
                    for k in 8..<p.count { p[k] = 0 }
                }
            }
            picco = max(picco, piccoVero)
            if picco > c.stPicco { c.stPicco = picco }
            let lung = c.silenzioCorto && picco == 0 ? 8 : c.pacchetto.count      // 1.0z: silenzio = solo l'intestazione
            let k = c.seq & 63
            c.mandati[k].withUnsafeMutableBytes { d in c.pacchetto.withUnsafeBytes { s in d.copyMemory(from: UnsafeRawBufferPointer(rebasing: s[0..<lung])) } }
            c.mandatiSeq[k] = c.seq; c.mandatiLen[k] = lung
            c.ultimoZitto = lung == 8
            if lung == 8 && c.multi {               // 1.0z: silenzio tenuto da parte, parte insieme agli altri
                if c.attesaN == 0 { c.attesaPrimo = c.seq }
                c.attesaN += 1
                if c.attesaN >= 16 { svuota(c) }
            } else {
                svuota(c)                           // prima i silenzi gia' in fila: l'ordine dei numeri resta giusto
                c.pacchetto.withUnsafeBytes { c.u.manda(UnsafeRawBufferPointer(rebasing: $0[0..<lung]), a: c.dest) }
            }
            c.stBlocchi += 1
        }
        return max(0, n)
    }

    /// I silenzi tenuti da parte: uno solo = 8 byte come in 0.9, piu' d'uno = "ARNE" seq frame quanti (10 byte).
    /// Ognuno resta anche fra i "mandati" da 8 byte: se la rete perde il multiplo, RIMA li rimanda uno per uno.
    private func svuota(_ c: Canale) {
        guard c.attesaN > 0 else { return }
        c.corto[0] = 0x41; c.corto[1] = 0x52; c.corto[2] = 0x4E; c.corto[3] = 0x45
        c.corto[4] = UInt8(c.attesaPrimo >> 8); c.corto[5] = UInt8(c.attesaPrimo & 255)
        c.corto[6] = UInt8(BLOCCO >> 8); c.corto[7] = UInt8(BLOCCO & 255)
        c.corto[8] = 0; c.corto[9] = UInt8(c.attesaN)
        let l = c.attesaN == 1 ? 8 : 10
        c.corto.withUnsafeBytes { c.u.manda(UnsafeRawBufferPointer(rebasing: $0[0..<l]), a: c.dest) }
        c.attesaN = 0
    }

    /// Limitatore per canale: sotto -1 dB non tocca niente. Sopra, il guadagno scende (in 64 campioni, senza scatto)
    /// quanto basta, e risale piano (~0,5 s). Cio' che passa ancora la soglia viene arrotondato (curva morbida), mai
    /// tagliato netto. Torna il picco prima del limitatore (in unita' a 16 bit, massimo 2x).
    private func limita(_ c: Canale, _ x: inout [Float]) -> Int {
        let soglia: Float = 0.89
        var p: Float = 0, guasto = false
        for v in x { let a = abs(v); if !(a < 1e6) { guasto = true } else if a > p { p = a } }
        if guasto { for i in 0..<x.count where !(abs(x[i]) < 1e6) { x[i] = 0 } }     // NaN/infinito da un plugin: silenzio, non un crash
        let voluto: Float = p > soglia ? soglia / p : 1
        let g0 = c.guad
        var g1 = voluto < g0 ? voluto : g0 + (voluto - g0) * 0.01                // giu' subito, su piano
        if g1 > 0.999 { g1 = 1 }
        if voluto < 1 { c.limitati += 1 }
        c.guad = g1
        if g0 == 1 && g1 == 1 && p <= soglia { return Int(p * 32767) }        // il caso di tutti i giorni: niente da fare
        let rampa = 64, fotogrammi = x.count / 2
        for f in 0..<fotogrammi {
            let g = f < rampa ? g0 + (g1 - g0) * Float(f) / Float(rampa) : g1
            for k in 0..<2 {
                var v = x[2 * f + k] * g
                let a = abs(v)
                if a > soglia { v = (v < 0 ? -1 : 1) * (soglia + (1 - soglia) * tanhf((a - soglia) / (1 - soglia))) }
                x[2 * f + k] = v
            }
        }
        return Int(min(2, p) * 32767)
    }

    /// Prende i canali voluti dalla regia: i nuovi partono con la riserva di SILENZIO (se la chiedessero al motore,
    /// gli altri canali si troverebbero con piu' blocchi in coda e suonerebbero in ritardo).
    private func sincronizza() {
        lockVoluti.lock()
        guard cambiati else { lockVoluti.unlock(); return }
        let v = voluti, ip = ipVoluto, pv = parcVoluti
        cambiati = false
        lockVoluti.unlock()
        for (n, c) in canali {
            let p = pv.contains(n)
            if c.parcheggiato && !p { c.buchiBase = nil; c.coda.removeAll(); log("canale Arne \(n): di nuovo in uso") }
            if !c.parcheggiato && p { log("canale Arne \(n): parcheggiato (RackA1 tenuto acceso, niente suono in rete)") }
            c.parcheggiato = p
        }
        for (n, c) in canali where !v.contains(n) || ip == nil { c.u.chiudi(); canali[n] = nil; log("canale \(n == 0 ? "AHI" : "Arne \(n)"): fermo") }
        guard let ip = ip else { return }
        for n in v.sorted() {
            guard let d = indirizzo(ip, UInt16(sv.baseSuono + n)) else { continue }
            if let c = canali[n] {
                if c.dest.sin_addr.s_addr != d.sin_addr.s_addr { c.dest = d }   // Amiga nuova
                continue
            }
            guard let c = try? Canale(n, dest: d) else { continue }
            c.parcheggiato = pv.contains(n)
            canali[n] = c
            c.ultimoFill = adesso()
            manda(c, sv.obiettivo, zitto: true)
            log("canale \(n == 0 ? "AHI" : "Arne \(n)"): suono verso \(ip):\(sv.baseSuono + n)")
        }
    }

    // ---------------------------------------------------------------- un blocco per tutti
    // ANTICIPO DELLE NOTE (1.0z, 24/12/2026). Ogni nota suona a "arrivo + anticipo" nel tempo del flusso. L'anticipo deve
    // stare sopra a quanto il flusso e' avanti rispetto all'orologio del Mac ("avanti"), se no la nota trova il suo blocco
    // gia' fatto. Prima: saliva subito e scendeva di 2 ms al secondo. Ma ogni FERMO dell'Amiga (buco: finestra trascinata,
    // Miami pieno) ferma il flusso mentre l'orologio corre: "avanti" cala di quanto e' durato il fermo e TUTTE le note
    // da li' in poi suonavano in ritardo di quel tanto, per minuti (250 ms = 2 minuti per riprenderli). Fermo dopo fermo:
    // il "mezzo secondo" dell'utente, anche senza FX. Ora: si segue il MASSIMO degli ultimi 2 s (copre i blocchi fatti a
    // raffica), scendendo verso di lui di 50 ms al secondo: un fermo si riassorbe in pochi secondi, senza scatti.
    private var storiaAvanti: [Double] = []          // "avanti" degli ultimi ~2 s, un valore per blocco
    private var iStoria = 0
    private var tLogAnticipo = 0.0, eccessoDetto = 0.0
    private func orologio(_ freq: Double) -> (Double, Double) {
        let inizio = Double(pos) / freq
        let ora = adesso()
        let avanti = inizio - ora
        let nStoria = Int(2.0 * freq / Double(BLOCCO))
        if storiaAvanti.count < nStoria { storiaAvanti.append(avanti) } else { storiaAvanti[iStoria] = avanti; iStoria = (iStoria + 1) % nStoria }
        let massimo = storiaAvanti.max() ?? avanti
        if let a = anticipo, avanti <= a, avanti >= a - 0.25 {
            let giu = 0.050 * Double(BLOCCO) / freq              // 50 ms per secondo di flusso
            anticipo = a > massimo ? max(massimo, a - giu) : a
        } else {                                                // nota in pericolo, o fermo lunghissimo: subito
            anticipo = avanti
            // fermo lunghissimo (avanti crollato): la storia di prima non vale piu' (24/12: "note: -3412 ms" nel registro)
            if avanti < massimo - 0.25 { storiaAvanti = [avanti]; iStoria = 0 }
        }
        // nel registro: quanto le note aspettano piu' del necessario (il massimo recente), solo quando cambia davvero
        let eccesso = max(0, (anticipo! - (storiaAvanti.max() ?? avanti)) * 1000)
        if abs(eccesso - eccessoDetto) >= 20 && ora - tLogAnticipo >= 2 {
            log(String(format: "note: %.0f ms di ritardo in piu' dopo un fermo dell'Amiga, si riassorbe da solo", eccesso))
            eccessoDetto = eccesso; tLogAnticipo = ora
        } else if eccessoDetto >= 20 && eccesso < 5 {
            log("note: ritardo riassorbito, di nuovo a tempo"); eccessoDetto = 0; tLogAnticipo = ora
        }
        pos += BLOCCO
        return (inizio, anticipo!)
    }

    /// lavori: (slot, plugin, note, ingresso stereo intrecciato o nil) -> slot.n: uscita stereo intrecciata
    private var posBlocco: [UInt8] = []              // 1.0w: la PositionInfo di questo blocco, uguale per tutti i plugin
    private func giro(_ lavori: [(Slot, AudioGridder, [(Int, [UInt8])], [Float]?)]) -> [Int: [Float]] {
        var mandati: [(Slot, AudioGridder)] = []
        for (s, ag, midi, x) in lavori {
            do {
                if let x = x {
                    for i in 0..<BLOCCO { planare[i] = x[2 * i]; planare[BLOCCO + i] = x[2 * i + 1] }
                    try planare.withUnsafeBufferPointer { try ag.mandaRichiesta(midi: midi, ingresso: $0, posizione: posBlocco) }
                } else {
                    try ag.mandaRichiesta(midi: midi, ingresso: nil, posizione: posBlocco)
                }
                mandati.append((s, ag))
            } catch { sv.erroreSlot(s, ag, "AudioGridder: \(error)") }
        }
        var ris: [Int: [Float]] = [:]
        for (s, ag) in mandati {
            do {
                let (ch, ns) = try ag.leggiRisposta(in: &s.uscita)
                guard ch >= 1, ns == BLOCCO else { continue }
                var y = [Float](repeating: 0, count: BLOCCO * 2)
                let r = ch == 1 ? 0 : BLOCCO
                for i in 0..<BLOCCO { y[2 * i] = s.uscita[i]; y[2 * i + 1] = s.uscita[r + i] }
                ris[s.n] = y
            } catch { sv.erroreSlot(s, ag, "AudioGridder: \(error)") }
        }
        return ris
    }

    @inline(__always) private func somma(_ a: inout [Float], _ b: [Float], _ k: Float = 1) {
        for i in 0..<a.count { a[i] += b[i] * k }
    }

    // 09/12/2026 (l'utente: cambiando il volume in play 100 -> 90 si sente il salto): VOLUME e MUTE non saltano piu' di
    // colpo, scivolano lungo un blocco (~5 ms, stereo intrecciato). Solo il filo dell'audio usa questi guadagni.
    private var guadSlot: [Int: Float] = [:], guadRiga: [Int: Float] = [:]
    // COMPENSAZIONE DEL RITARDO (09/12/2026, l'utente: "una parte mandata nel FX suona in ritardo, con TUTTI no"):
    // ogni effetto (Ozone 9: 70..120 ms) ritarda la sua riga. Tutto il resto del VST si ritarda di quanto serve perche'
    // le parti restino insieme: strumenti fra loro (latenza dello strumento), secco = la riga piu' lenta, ogni riga =
    // la piu' lenta meno la sua. Il prezzo: tutto il VST e' indietro di quel tanto rispetto ai sample di OctaMED.
    private var ritS: [Int: Ritardo] = [:], ritD: [Int: Ritardo] = [:], ritR: [Int: Ritardo] = [:]
    private(set) var compensazione = 0               // campioni di ritardo aggiunti al secco (per il log)
    private let misura = MisuraFX()                  // 1.0z: ritardo VERO degli effetti (entra contro esce), nel registro
    @inline(__always) private func ritarda(_ tab: inout [Int: Ritardo], _ k: Int, _ x: [Float], _ d: Int) -> [Float] {
        if tab[k] == nil { if !sv.compensa { return x }; tab[k] = Ritardo() }   // subito: la storia serve quando il ritardo cresce
        return tab[k]!.passa(x, d)
    }
    @inline(__always) private func sommaRampa(_ a: inout [Float], _ b: [Float], _ da: Float, _ fino: Float) {
        if da == fino { somma(&a, b, fino); return }
        let n = a.count, passo = (fino - da) / Float(n)
        for i in 0..<n { a[i] += b[i] * (da + passo * Float(i & ~1)) }
    }

    private func rendi() {
        let t0 = adesso()
        let f = sv.fotoPerMotore()
        // 1) strumenti: suono secco per canale Arne (le note al loro campione: ritardo fisso)
        let (inizio, ant) = orologio(f.freq)
        // 1.0w: tempo/posizione all'istante in cui suona questo blocco, nella stessa ora delle note (arrivo + anticipo)
        posBlocco = sv.tempo.posizione(t: inizio - ant, freq: f.freq, grandezza: f.strumenti.first?.ag.grandezzaPos ?? POSINFO_JUCE7)
        let r = giro(f.strumenti.map { ($0.slot, $0.ag, $0.slot.prendiNote(inizio: inizio, anticipo: ant, freq: f.freq), nil) })
        var secco: [Int: [Float]] = [:]
        let comp = sv.compensa
        let latS = comp ? (f.strumenti.map { $0.ag.latenzaOra }.max() ?? 0) : 0
        for s in f.strumenti {
            let g = s.muto != 0 ? 0 : Float(s.volume) / 100, g0 = guadSlot[s.slot.n] ?? g
            guadSlot[s.slot.n] = g
            guard var x = r[s.slot.n], g > 0 || g0 > 0 else { continue }
            if comp { x = ritarda(&ritS, s.slot.n, x, latS - s.ag.latenzaOra) }      // strumenti allineati fra loro
            if secco[s.arne] == nil { secco[s.arne] = zero }
            sommaRampa(&secco[s.arne]!, x, g0, g)
        }
        // 2) righe del MIXER: ingresso secco -> effetti in fila (un posto alla volta, tutte le righe insieme)
        var buf: [Int: [Float]] = [:]
        var zitti = Set<Int>()
        for (i, rg) in f.righe.enumerated() where rg.ingresso != 0 {
            if rg.ingresso == 255 {
                var t = zero; for x in secco.values { somma(&t, x) }; buf[i] = t
                if rg.zitto != 0 { zitti.formUnion(secco.keys) }
            } else {
                buf[i] = secco[rg.ingresso] ?? zero
                if rg.zitto != 0 { zitti.insert(rg.ingresso) }
            }
        }
        let entrati = buf                            // 1.0z: per la misura del ritardo vero (copia solo alla scrittura)
        var lavorate = Set<Int>()
        for p in 0..<POSTI {
            var lavori: [(Slot, AudioGridder, [(Int, [UInt8])], [Float]?)] = []
            // 13/12/2026: una riga in MUTE (o volume 0), finita la discesa del volume, non fa piu' lavorare i suoi
            // effetti: prima AudioGridder li calcolava lo stesso per niente
            for (i, x) in buf where f.righe[i].fx != 0 && !((f.righe[i].muto != 0 || f.righe[i].volume == 0) && (guadRiga[i] ?? 1) == 0) { if let e = f.effetti[EFF_BASE + i * POSTI + p] { lavori.append((e.0, e.1, [], x)) } }
            if lavori.isEmpty { continue }
            let rr = giro(lavori)
            for (s, _, _, _) in lavori { if let y = rr[s.n] { buf[(s.n - EFF_BASE) / POSTI] = y; lavorate.insert((s.n - EFF_BASE) / POSTI) } }
        }
        // ritardo di ogni riga accesa = somma degli effetti che lavorano (FX OFF = 0); la piu' lenta comanda
        var latR: [Int: Int] = [:]
        for (i, rg) in f.righe.enumerated() where rg.ingresso != 0 {
            // FX OFF conta lo stesso (come le DAW: il bypass tiene il ritardo), cosi' FX ON/OFF non sposta tutto nel tempo
            var l = 0
            for p in 0..<POSTI { if let e = f.effetti[EFF_BASE + i * POSTI + p] { l += e.1.latenzaOra } }
            latR[i] = comp ? l : 0
        }
        let latMax = latR.values.max() ?? 0
        for i in 0..<RIGHE {                         // 1.0z: misura (solo le righe i cui effetti hanno lavorato)
            if lavorate.contains(i), let x = entrati[i], let y = buf[i] {
                misura.metti(i, entra: x, esce: y)
                let nomi = (0..<POSTI).compactMap { f.effetti[EFF_BASE + i * POSTI + $0]?.0.nome }.joined(separator: " + ")
                var dich = 0
                for p in 0..<POSTI { if let e = f.effetti[EFF_BASE + i * POSTI + p] { dich += e.1.latenzaOra } }
                misura.forse(i, adesso: t0, dichiarati: dich, freq: f.freq, nome: nomi) { log($0) }
            } else { misura.dimentica(i) }
        }
        if latMax != compensazione {
            log(latMax > 0 ? "compensazione: tutto il VST ritardato di \(latMax * 1000 / Int(f.freq)) ms per stare insieme all'effetto piu' lento"
                           : "compensazione: nessun effetto in ritardo, VST senza ritardo aggiunto")
            compensazione = latMax
        }
        // 3) uscite: il secco che non e' zitto + le righe sul loro canale (allineati con la riga piu' lenta)
        var out: [Int: [Float]] = [:]
        for (c, x) in secco where !zitti.contains(c) { out[c] = ritarda(&ritD, c, x, latMax) }
        for (i, rg) in f.righe.enumerated() {
            let g = rg.muto != 0 ? 0 : Float(rg.volume) / 100, g0 = guadRiga[i] ?? g
            guadRiga[i] = g
            guard var y = buf[i], g > 0 || g0 > 0 else { continue }
            y = ritarda(&ritR, i, y, latMax - (rg.fx != 0 ? (latR[i] ?? 0) : 0))      // FX OFF: il pulito aspetta tutto
            if out[rg.uscita] == nil { out[rg.uscita] = zero }
            sommaRampa(&out[rg.uscita]!, y, g0, g)
        }
        var tot = zero
        if f.ahi {
            for x in out.values { somma(&tot, x) }
            out = [0: tot]
        } else {
            for c in canali.keys { if let x = out[c] { somma(&tot, x) } }
        }
        for (n, c) in canali where !c.parcheggiato {
            c.coda.append(out[n] ?? zero)
            if c.coda.count > CODA_MAX { c.coda.removeFirst(c.coda.count - CODA_MAX) }
        }
        tot.withUnsafeBufferPointer { sv.reg.metti($0) }       // registrazione: tutto quello che esce (se accesa)
        let ms = (adesso() - t0) * 1000
        lockStato.lock()
        renderMax = max(renderMax, ms)
        if t0 - tRenderMax > 5 { renderMaxFinestra = 0; tRenderMax = t0 }
        renderMaxFinestra = max(renderMaxFinestra, ms)
        renderMedio = renderMedio * 0.98 + ms * 0.02
        lockStato.unlock()
    }

    /// Il filo dell'audio passa avanti a quasi tutto il resto del Mac (politica "time constraint" di macOS:
    /// periodo = un blocco, ~5,3 ms; ne usa al massimo una parte, poi lascia correre gli altri).
    private func alzaPriorita() {
        var tb = mach_timebase_info_data_t(); mach_timebase_info(&tb)
        let ns2abs = Double(tb.denom) / Double(tb.numer)
        let periodo = Double(BLOCCO) / FREQ * 1e9
        var pol = thread_time_constraint_policy_data_t(
            period: UInt32(periodo * ns2abs), computation: UInt32(1_000_000 * ns2abs),
            constraint: UInt32(periodo * ns2abs), preemptible: 1)
        let conta = MemoryLayout<thread_time_constraint_policy_data_t>.size / MemoryLayout<integer_t>.size
        let r = withUnsafeMutablePointer(to: &pol) {
            $0.withMemoryRebound(to: integer_t.self, capacity: conta) {
                thread_policy_set(pthread_mach_thread_np(pthread_self()), thread_policy_flavor_t(THREAD_TIME_CONSTRAINT_POLICY),
                                  $0, mach_msg_type_number_t(conta))
            }
        }
        log(r == KERN_SUCCESS ? "filo dell'audio: priorita' tempo reale" : "filo dell'audio: priorita' normale (tempo reale rifiutato)")
    }
}
