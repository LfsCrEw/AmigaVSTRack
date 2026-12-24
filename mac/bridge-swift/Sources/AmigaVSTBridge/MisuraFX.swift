// MisuraFX.swift - Amiga VST Rack, Bridge in Swift (1.0z, 23/12/2026) - SkIzZoLFs / LfsCrew
//
// MISURA DEL RITARDO VERO DEGLI EFFETTI. L'utente (23/12/2026): "in FX se metto un effetto e dirotto su un altro canale
// abbiamo un ritardo di poco meno di mezzo secondo". I conti del Bridge dicono 1 ms (Curvature dichiara 59 campioni) e le
// code hanno un tetto (Mac 16 blocchi = 85 ms, Amiga CODA=24 = 128 ms): mezzo secondo da li' non puo' venire. Resta quello
// che il Bridge non vede: AudioGridder o l'effetto che restituiscono il suono piu' tardi di quanto dichiarano.
// Qui si confronta il suono che ENTRA in una riga del MIXER con quello che ESCE dai suoi effetti (correlazione, come si
// allineano due registrazioni) e si scrive nel registro di quanti ms e' spostato davvero, accanto a quanto dichiara.
// Peso: nel filo dell'audio solo una media di 4 campioni e due scritture per blocco; il conto vero (vDSP) gira a parte,
// una volta ogni 4 secondi per riga, e solo se la riga suona.
import Foundation
import Accelerate

final class MisuraFX: @unchecked Sendable {
    private static let DEC = 4                      // 47931 Hz / 4 = ~12 kHz: basta per trovare lo spostamento
    private static let FIN = 12000                  // ~1 s di uscita confrontata
    private static let LAG = 9000                   // spostamenti cercati: da 0 a ~0,75 s
    private static let N = FIN + LAG
    private final class Riga {
        var x = [Float](repeating: 0, count: MisuraFX.N), y = [Float](repeating: 0, count: MisuraFX.N)
        var w = 0, pieni = 0
        var tConto = 0.0, occupata = false
        var ultimoMs = -1000.0, tScritto = 0.0
    }
    private var righe: [Int: Riga] = [:]            // solo il filo dell'audio le crea e ci scrive
    private let lock = NSLock()                     // per occupata / ultimoMs, toccati anche dal conto
    private let coda = DispatchQueue(label: "misura-fx", qos: .utility)

    /// filo dell'audio: un blocco stereo intrecciato che entra e quello che esce dagli effetti della riga
    func metti(_ i: Int, entra: [Float], esce: [Float]) {
        let r: Riga
        if let v = righe[i] { r = v } else { r = Riga(); righe[i] = r }
        let n = entra.count / 2, d = MisuraFX.DEC
        var k = 0
        while k + d <= n {
            var a: Float = 0, b: Float = 0
            for j in k..<(k + d) { a += entra[2 * j] + entra[2 * j + 1]; b += esce[2 * j] + esce[2 * j + 1] }
            r.x[r.w] = a; r.y[r.w] = b
            r.w = (r.w + 1) % MisuraFX.N
            if r.pieni < MisuraFX.N { r.pieni += 1 }
            k += d
        }
    }

    /// riga spenta o senza effetti: si ricomincia da capo quando torna (niente confronti con suono vecchio)
    func dimentica(_ i: Int) { righe[i] = nil }

    /// filo dell'audio: ogni 4 s, se la riga ha abbastanza suono, il conto parte a parte
    func forse(_ i: Int, adesso t: Double, dichiarati: Int, freq: Double, nome: String, log: @escaping (String) -> Void) {
        guard let r = righe[i], r.pieni >= MisuraFX.N, t - r.tConto >= 4 else { return }
        lock.lock()
        if r.occupata { lock.unlock(); return }
        r.occupata = true
        lock.unlock()
        r.tConto = t
        // copia in ordine (dal piu' vecchio): 2 x 21000 numeri, una volta ogni 4 s
        var x = [Float](repeating: 0, count: MisuraFX.N), y = x
        for k in 0..<MisuraFX.N { let q = (r.w + k) % MisuraFX.N; x[k] = r.x[q]; y[k] = r.y[q] }
        let fd = freq / Double(MisuraFX.DEC)
        coda.async { [weak self] in
            defer { self?.lock.lock(); r.occupata = false; self?.lock.unlock() }
            guard let self = self, let (lag, simile) = MisuraFX.conto(x, y) else { return }
            let ms = Double(lag) * 1000 / fd, dich = Double(dichiarati) * 1000 / freq
            self.lock.lock()
            let cambiato = abs(ms - r.ultimoMs) > 5 || t - r.tScritto > 30
            if cambiato { r.ultimoMs = ms; r.tScritto = t }
            self.lock.unlock()
            if cambiato {
                log(String(format: "MISURA FX riga %d (%@): il suono esce %.0f ms dopo l'ingresso (l'effetto dichiara %.0f ms), somiglianza %.2f%@",
                           i + 1, nome, ms, dich, simile, ms - dich > 20 ? " -> RITARDO NON DICHIARATO, la compensazione non lo vede" : ""))
            }
        }
    }

    /// spostamento (in campioni a 12 kHz) a cui l'uscita somiglia di piu' all'ingresso, e quanto (0..1). nil = troppo zitto
    /// o niente di somigliante (un effetto che cambia tutto il suono non si puo' misurare cosi').
    private static func conto(_ x: [Float], _ y: [Float]) -> (Int, Double)? {
        let f = FIN, p = LAG + 1
        var ey: Float = 0
        y.withUnsafeBufferPointer { vDSP_svesq($0.baseAddress! + (N - f), 1, &ey, vDSP_Length(f)) }
        var ex: Float = 0
        x.withUnsafeBufferPointer { vDSP_svesq($0.baseAddress!, 1, &ex, vDSP_Length(N)) }
        guard ey > 1e-3, ex > 1e-3 else { return nil }                        // zitto: niente da misurare
        // c[n] = somma x[n+k] * y[N-f+k]  ->  spostamento = (N-f) - n
        var c = [Float](repeating: 0, count: p)
        x.withUnsafeBufferPointer { xs in
            y.withUnsafeBufferPointer { ys in
                c.withUnsafeMutableBufferPointer { cs in
                    vDSP_conv(xs.baseAddress!, 1, ys.baseAddress! + (N - f), 1, cs.baseAddress!, 1, vDSP_Length(p), vDSP_Length(f))
                }
            }
        }
        // energia dell'ingresso sotto ogni finestra (somma scorrevole) per la somiglianza 0..1
        var q = [Float](repeating: 0, count: N + 1)
        for k in 0..<N { q[k + 1] = q[k] + x[k] * x[k] }
        var meglio = 0, sMeglio = 0.0
        for n in 0..<p {
            let exn = Double(q[n + f] - q[n])
            if exn <= 1e-6 { continue }
            let s = Double(abs(c[n])) / (Double(ey).squareRoot() * exn.squareRoot())
            if s > sMeglio { sMeglio = s; meglio = n }
        }
        guard sMeglio >= 0.3 else { return nil }
        return ((N - f) - meglio, sMeglio)
    }
}
