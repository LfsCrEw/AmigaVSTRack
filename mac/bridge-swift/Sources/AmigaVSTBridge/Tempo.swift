import Foundation

/// TEMPO AI PLUGIN (1.0w, 18/12/2026). L'utente: Elastik diceva 120 mentre eravamo a 125, il loop di Battery perdeva
/// tempo. Causa: a ogni blocco AudioGridder gira al plugin la "PositionInfo" di JUCE cosi' come la mandiamo, e noi la
/// mandavamo tutta a zero (nessun tempo, nessuna battuta, nessun play): il plugin usava il suo 120 di riserva.
///
/// Da dove viene il tempo (a scelta dal rack, "TEMP"):
///  - AUTOMATICO: il MIDI clock (OctaMED "Send Sync" o la DAW: 24 colpi al quarto, Start/Continua/Stop) se arriva,
///    altrimenti il BPM scritto nel rack;
///  - SEMPRE DAL RACK: il BPM del rack comanda, il clock si ignora.
/// 1.0x (19/12/2026, prima prova dal vivo col clock di AmigaPeyoteDAW): col brano a 145 il BPM ballava fra 143,6 e 152,6
/// piu' volte al secondo, la posizione da meta' brano e nei giri di loop era sbagliata, i cambi di tempo lenti. Ora:
///  - ogni colpo e' messo in coda con la sua ora e vale per il blocco audio di quell'ora, come le note;
///  - BPM = retta ai minimi quadrati sugli ultimi 13..97 colpi: la finestra piu' lunga che resta dritta (tempo cambiato =
///    finestra corta). Il valore cambia solo se la differenza supera l'errore possibile di quella finestra;
///  - F2 (posizione, in sedicesimi) si legge; il primo colpo dopo Start/Continua e' la posizione esatta (standard MIDI);
///  - fermato il clock si resta ESTERNI col suo ultimo BPM (l'utente: il numero deve seguire la DAW) finche' non si tocca
///    il BPM o il tasto CLOCK sul rack; fermo lui, fermi i plugin;
///  - Stop seguito subito da Continua (giro di loop) non ferma il plugin: salta soltanto la posizione.
/// 1.0z (23/12/2026, dal Bridge Windows 1.0yW3-W6 provato col clock di AmigaPeyoteDAW): con l'Amiga occupata i colpi arrivano con decine di
/// ms di ritardo e il BPM ballava fra 101 e 103. Ora l'errore ammesso cresce col ballo misurato dei colpi, la retta passa
/// dai colpi puntuali (un colpo puo' solo arrivare tardi), finestre fino a 193 colpi; dopo Play/Continua il primo quarto
/// non si misura (alla ripartenza della DAW i primi colpi storti davano per un secondo 82-90 BPM).
///
/// Formato PositionInfo di JUCE 7 (AudioGridder 1.2.0), 104 byte little endian, misurato al caricamento:
///   0 numeratore i32, 4 denominatore i32, 8 loop inizio f64, 16 loop fine f64, 24 frame rate (i32 + 2 bool, 8 byte),
///   32 secondi f64, 40 inizio battuta (quarti) f64, 48 posizione (quarti) f64, 56 origine f64, 64 BPM f64,
///   72 campioni i64, 80 battute i64, 88 ora dell'host ns u64, 96 bandierine i64.
/// Con un'altra grandezza non si manda niente (zeri come prima): meglio nessun tempo che un tempo nel posto sbagliato.
let POSINFO_JUCE7 = 104

final class Tempo {
    private struct Evento { let x: UInt8, d1: UInt8, d2: UInt8, t: Double }
    private let lk = NSLock()
    private var coda: [Evento] = []                 // arrivati, non ancora raggiunti dall'audio
    private var bpmRack = 120.0
    private var soloRack = false
    private var colpi: [Double] = []                // ora degli ultimi clock (F8), di seguito e senza salti
    private var bpmClock = 0.0
    private var candidato = 0.0, conferme = 0, lente = 0       // tempo nuovo visto da una finestra corta: prima si conferma
    private var tColpo = 0.0                        // ultimo clock
    private var conta = 0                           // posizione (in 1/24 di quarto) del PROSSIMO clock
    private var aggancia = false                    // il prossimo clock da' la posizione esatta
    private var suonaMED = false
    private var tenuto = false                      // clock fermato: il tempo resta il suo finche' il rack non lo riprende a mano
    private var battefermo = false                  // chi manda il clock lo manda anche da fermo (DAW 0.36): se tace, se n'e' andato
    private var tFermo = 0.0                        // ora in cui ci si e' fermati
    private var tPartito = 0.0                      // ora di Start/Continua: il primo colpo puo' arrivare un po' dopo
    private var perso = false                       // clock sparito in play: se torna da solo si riprende
    private var tStop = -1.0                        // Stop arrivato: vale dopo "grazia", se non riparte subito
    private var q0 = 0.0, t0 = adesso()             // modello della posizione
    private var bpmModello = 120.0
    private var ultimoDetto = ""
    private var chiaveDetta = -1
    private var dopoStop = false                    // dopo lo Stop i colpi continuano: puo' essere un giro di loop
    private var salto = false                       // Stop/Start/posizione appena passati: il prossimo intervallo puo' essere storto
    private var scarta = 0                          // 1.0z: colpi da non misurare dopo una ripartenza (il primo quarto)

    /// Quanto si aspetta prima di credere allo Stop. La DAW riparte sempre su un sedicesimo: se il loop non comincia li',
    /// fra FC e FB passa fino a un sedicesimo e in mezzo escono colpi (detto dalla chat di AmigaPeyoteDAW, 19/12/2026).
    private var grazia: Double {
        let bpm = bpmClock > 0 ? bpmClock : 120
        return dopoStop ? 15 / bpm + 0.06 : max(0.06, 1.5 * 2.5 / bpm)
    }

    /// il rack: BPM (decimi), "sempre dal rack", e se l'ha toccato l'utente (allora un clock fermo lascia il comando)
    func dalRack(decimi: Int, soloRack sr: Bool, aMano: Bool = false) {
        lk.lock()
        bpmRack = max(20, min(300, Double(decimi) / 10))
        if soloRack && !sr { aggancia = true }                                // si torna al clock: posizione dal prossimo colpo
        soloRack = sr
        if aMano { tenuto = false }                                           // clock ancora vivo: il prossimo colpo lo rimette
        lk.unlock()
        dillo(adesso())
    }

    /// i messaggi di tempo arrivati dall'Amiga (ora d'arrivo sul Mac): F8, FA, FB, FC, F2 + 2 byte
    func tempoReale(_ x: UInt8, _ t: Double, _ d1: UInt8 = 0, _ d2: UInt8 = 0) {
        lk.lock()
        coda.append(Evento(x: x, d1: d1, d2: d2, t: t))
        lk.unlock()
    }

    /// applica gli eventi fino all'ora t (lock gia' preso)
    private func avanza(_ t: Double) {
        var n = 0
        while n < coda.count && coda[n].t <= t { fermaSeOra(coda[n].t); applica(coda[n]); n += 1 }
        if n > 0 { coda.removeFirst(n) }
        fermaSeOra(t)
        if suonaMED && t - max(tColpo, tPartito) >= 1.0 {                     // clock sparito senza Stop
            ribasa(t); suonaMED = false; aggancia = false; perso = tStop < 0; tStop = -1; tFermo = t
        }
        // clock spento o DAW chiusa: il rack torna al suo tempo. Chi da fermo non manda colpi (DAW fino alla 0.35) tace anche
        // a ogni Stop: con lui il BPM si tiene, come prima.
        if tenuto && battefermo && t - tColpo >= 2.0 { ribasa(t); tenuto = false; battefermo = false; perso = false }
    }

    private func fermaSeOra(_ t: Double) {
        guard tStop >= 0, t - tStop >= grazia else { return }
        if !soloRack { q0 = Double(conta) / 24; t0 = t }
        suonaMED = false; tStop = -1; tFermo = t
    }

    private func applica(_ e: Evento) {
        let t = e.t
        switch e.x {
        case 0xF8:
            misura(t)
            tColpo = t; tenuto = true
            if perso { parti(t) }
            if tStop >= 0 { dopoStop = true }
            if !suonaMED && t - tFermo > 0.5 { battefermo = true }            // non le code di uno Stop
            guard suonaMED && tStop < 0 else { return }                       // fermo: il clock da' solo il BPM
            let q = Double(conta) / 24
            conta += 1
            if soloRack { return }
            let err = q - quarti(t)
            if aggancia || abs(err) > 1 { q0 = q; t0 = t; aggancia = false }
            else { q0 += err * (abs(err) > 0.08 ? 0.2 : 0.05) }               // piano: il ballo della rete non deve passare
        case 0xF2:                                                            // posizione, in sedicesimi (6 colpi)
            conta = (Int(e.d1 & 127) | Int(e.d2 & 127) << 7) * 6
            aggancia = true; salto = true
            if !suonaMED && !soloRack { q0 = Double(conta) / 24; t0 = t }
        case 0xFA: conta = 0; parti(t)
        case 0xFB: parti(t)                                                   // da F2, o da dove si era fermato
        case 0xFC: perso = false; salto = true; if suonaMED && tStop < 0 { tStop = t; dopoStop = false }
        default: break
        }
    }
    private func parti(_ t: Double) { suonaMED = true; perso = false; tPartito = t; tStop = -1; aggancia = true; salto = true; scarta = 24 }

    // ------------------------------------------------------------ BPM
    /// retta sugli ultimi n colpi: secondi per colpo, quanto e' curva (estremi contro centro, in secondi) e quanto ballano
    /// i colpi attorno alla retta (scarto, secondi). 1.0z: la pendenza si rifa' coi soli colpi non in ritardo.
    private func retta(_ n: Int) -> (passo: Double, curva: Double, scarto: Double) {
        let i0 = colpi.count - n, m = Double(n - 1) / 2, rif = colpi[i0]
        var sy = 0.0, sxy = 0.0, sxx = 0.0
        for i in 0..<n {
            let x = Double(i) - m, y = colpi[i0 + i] - rif
            sy += y; sxy += x * y; sxx += x * x
        }
        let p = sxy / sxx, my = sy / Double(n), terzo = n / 3
        var fuori = 0.0, dentro = 0.0, q = 0.0
        for i in 0..<n {
            let r = colpi[i0 + i] - rif - my - p * (Double(i) - m)
            if i < terzo || i >= n - terzo { fuori += r } else { dentro += r }
            q += r * r
        }
        let curva = fuori / Double(2 * terzo) - dentro / Double(n - 2 * terzo)
        let scarto = (q / Double(n - 2)).squareRoot()
        // un colpo puo' solo arrivare TARDI: la retta giusta passa dai colpi puntuali. Si rifa' con quelli non in ritardo
        // (scarto sotto meta' del ballo); servono almeno un terzo dei colpi, se no resta la prima.
        var s2 = 0.0, sx = 0.0, sxy2 = 0.0, sxx2 = 0.0, k = 0
        for i in 0..<n {
            let x = Double(i) - m, y = colpi[i0 + i] - rif
            if y - my - p * x > scarto / 2 { continue }
            s2 += y; sx += x; sxy2 += x * y; sxx2 += x * x; k += 1
        }
        let den = Double(k) * sxx2 - sx * sx
        let passo = k >= n / 3 && k >= 8 && den > 0 ? (Double(k) * sxy2 - sx * s2) / den : p
        return (passo, curva, scarto)
    }

    private func misura(_ t: Double) {
        if scarta > 0 { scarta -= 1; return }                               // 1.0z: il primo quarto dopo Play/Continua
        if let u = colpi.last {
            // ripartito dopo una pausa o un salto: si ricomincia a misurare. Un loop che gira a tempo continua la serie.
            let passo = bpmClock > 0 ? 2.5 / bpmClock : 0.02
            if t - u > 0.5 || (salto && abs(t - u - passo) > passo * 0.4) { colpi.removeAll() }
        }
        salto = false
        colpi.append(t)
        if colpi.count > 193 { colpi.removeFirst(colpi.count - 193) }
        for n in [193, 145, 97, 73, 49, 33, 25, 13] where n <= colpi.count {
            let (p, curva, scarto) = retta(n)
            guard p > 0.005 && p < 0.15 else { continue }                     // 17..500 BPM
            // il tempo e' cambiato qui dentro: finestra piu' corta. Il ballo dei colpi sposta anche la curva: la soglia cresce con lui
            if n > 13 && abs(curva) > max(0.005, 4 * scarto * (3.0 / Double(n)).squareRoot()) { continue }
            // errore possibile (relativo) del BPM: quello di sempre (~3 volte lo scarto atteso con 6 ms di ballo), o 3 volte
            // quello che il ballo misurato da' alla pendenza
            let nd = Double(n)
            let errore = max(0.0025, 0.062 / (pow(nd, 1.5) * p), 3 * scarto * (12.0 / (nd * nd * nd)).squareRoot() / p)
            let b = 2.5 / p, intero = b.rounded()
            let nuovo = n < 73 || abs(b - intero) < max(0.35, b * errore) ? intero : (b * 10).rounded() / 10
            if bpmClock == 0 { if n >= 25 { bpmClock = nuovo }; return }
            let diff = abs(nuovo - bpmClock)
            if diff / bpmClock > errore {
                // una finestra corta puo' essere ingannata da un ritardo della rete: il valore deve restare per un po'
                if abs(nuovo - candidato) / nuovo < errore { conferme += 1 } else { candidato = nuovo; conferme = 1 }
                lente = 0
                if conferme >= 8 {
                    bpmClock = nuovo; conferme = 0
                    if colpi.count > n { colpi.removeFirst(colpi.count - n) }   // quelli di prima avevano il tempo vecchio
                }
            } else {
                conferme = 0
                // differenza piccola ma costante su una finestra lunga: si corregge (misura migliore della precedente)
                lente = diff > max(0.15, bpmClock * errore / 2) && n >= 73 ? lente + 1 : 0
                if lente >= 24 { bpmClock = nuovo; lente = 0 }
            }
            return
        }
    }

    // ------------------------------------------------------------ posizione
    private func clockVivo(_ t: Double) -> Bool { !soloRack && bpmClock > 0 && t - tColpo < 1.0 }
    private func esterno(_ t: Double) -> Bool { clockVivo(t) || (tenuto && !soloRack && bpmClock > 0) }

    /// posizione in quarti all'istante t (lock gia' preso)
    private func quarti(_ t: Double) -> Double {
        if esterno(t) {
            if !suonaMED { return q0 }
            if aggancia && tStop < 0 { return Double(conta) / 24 }            // partito: si aspetta il primo colpo
        }
        return q0 + (t - t0) * bpmModello / 60
    }
    private func ribasa(_ t: Double) { q0 = quarti(t); t0 = t }

    /// per il pannello del rack: BPM che ricevono i plugin (decimi), bit 0 esterno, 1 in play, 2 il clock arriva adesso. Senza strumenti l'audio non
    /// chiede la posizione: gli eventi vecchi si applicano da qui.
    func perRack(_ ora: Double) -> [UInt8] {
        lk.lock(); defer { lk.unlock() }
        avanza(ora - 0.6)
        let est = esterno(ora - 0.6)
        let d = Int(((est ? bpmClock : bpmRack) * 10).rounded())
        return [UInt8(d >> 8 & 255), UInt8(d & 255), (est ? 1 : 0) | (!est || suonaMED ? 2 : 0) | (clockVivo(ora - 0.6) ? 4 : 0)]
    }

    /// La PositionInfo per il blocco che suona all'istante t (ora d'arrivo delle note sul Mac). Vuota se il formato
    /// di AudioGridder non e' quello conosciuto.
    func posizione(t: Double, freq: Double, grandezza: Int) -> [UInt8] {
        guard grandezza == POSINFO_JUCE7 else { return [] }
        lk.lock()
        avanza(t)
        let vivo = esterno(t)
        let bpm = vivo ? bpmClock : bpmRack
        if bpm != bpmModello { ribasa(t); bpmModello = bpm }                  // cambio di tempo: niente salto
        let q = max(0, quarti(t))
        let suona = vivo ? suonaMED : true
        let chiave = (vivo ? 1000 : 0) + (suona ? 2000 : 0) + Int(bpm * 10) * 4000
        let cambiato = chiave != chiaveDetta
        chiaveDetta = chiave
        lk.unlock()
        let sec = q * 60 / bpm
        var p = [UInt8](repeating: 0, count: POSINFO_JUCE7)
        func i32(_ o: Int, _ v: Int32) { withUnsafeBytes(of: v.littleEndian) { for k in 0..<4 { p[o + k] = $0[k] } } }
        func i64(_ o: Int, _ v: Int64) { withUnsafeBytes(of: v.littleEndian) { for k in 0..<8 { p[o + k] = $0[k] } } }
        func f64(_ o: Int, _ v: Double) { i64(o, Int64(bitPattern: v.bitPattern)) }
        i32(0, 4); i32(4, 4)                                                  // 4/4
        f64(32, sec)
        f64(40, (q / 4).rounded(.down) * 4)
        f64(48, q)
        f64(64, bpm)
        i64(72, Int64(sec * freq))
        i64(80, Int64(q / 4))
        // bandierine: battuta 1<<0, secondi 1<<3, inizio battuta 1<<4, posizione 1<<5, tempo 1<<7, campioni 1<<8,
        // battute 1<<9, sta suonando 1<<11
        i64(96, 1 | 8 | 16 | 32 | 128 | 256 | 512 | (suona ? 2048 : 0))
        if cambiato { dillo(t) }                                              // il filo dell'audio non scrive a ogni blocco
        return p
    }

    /// nel log solo quando cambia qualcosa
    private func dillo(_ t: Double) {
        lk.lock()
        let vivo = esterno(t)
        let testo = vivo ? "tempo ai plugin: \(fmt(bpmClock)) BPM dal clock MIDI, \(suonaMED ? "in play" : "fermo")"
                         : "tempo ai plugin: \(fmt(bpmRack)) BPM dal rack\(soloRack ? " (sempre dal rack)" : "")"
        let nuovo = testo != ultimoDetto
        ultimoDetto = testo
        lk.unlock()
        if nuovo { log(testo) }
    }
    private func fmt(_ b: Double) -> String { b == b.rounded() ? String(Int(b)) : String(format: "%.1f", b) }
}
