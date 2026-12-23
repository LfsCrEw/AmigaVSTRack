import Foundation

/// QUANDO IL FILL TARDA (1.0y, 19/12/2026). Il Mac mandava suono solo su richiesta: se l'Amiga spedisce altri dati al Mac
/// (un file da 2 MB: 53 buchi), le richieste arrivano anche 200 ms dopo e la riserva (42-85 ms) finisce. Ma Arne consuma un
/// blocco ogni BLOCCO/47931 s, sempre: sapendo QUANDO ha contato il suo blocco numero "suonati" si sa quanti ne ha
/// finiti adesso, e si continua a mandare quelli. Quando i FILL arrivano tutti insieme i conti tornano da soli: i blocchi
/// gia' mandati risultano "in volo".
struct Previsione {
    let passo: Double                               // secondi per blocco
    private var base: Double?                       // ora (del Mac) in cui "suonati" era 0: la piu' presto vista = FILL senza ritardo
    private var suonati = 0, buchi = 0, tUltimo = 0.0
    init(passo: Double) { self.passo = passo }

    mutating func fill(suonati s: Int, buchi b: Int, _ ora: Double) {
        let e = ora - Double(s) * passo
        if let x = base, s >= suonati, b >= buchi, ora - tUltimo < 5 {
            // un buco = un blocco di silenzio: il contatore resta indietro di uno. 0,5 ms al secondo: i due orologi non sono uguali
            base = min(e, x + Double(b - buchi) * passo + (ora - tUltimo) * 0.0005)
        } else { base = e }                          // primo FILL, o RackA1 ripartito
        suonati = s; buchi = b; tUltimo = ora
    }
    /// blocchi finiti da Arne dopo quelli contati nell'ultimo FILL
    func finiti(_ ora: Double) -> Int {
        guard let x = base, suonati > 0 else { return 0 }
        return max(0, Int(((ora - x) / passo).rounded(.down)) - suonati)
    }
}
