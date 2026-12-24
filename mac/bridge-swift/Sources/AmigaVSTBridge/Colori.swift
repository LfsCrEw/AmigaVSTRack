// Colori.swift - Amiga VST Rack, Bridge in Swift (24/12/2026) - SkIzZoLFs / LfsCrew
// IMMAGINI PIU' LEGGERE per la finestra del plugin sull'Amiga (PROGETTO_Grafica_Bridge_Amiga.md, punto 1).
// Un cambio di preset di Battery 4 pesava ~930 KB a 24 bit; con 170 KB/s di rete per la finestra erano 4-5 s.
//   16 bit: RGB565 (big endian), 2/3 dei byte.
//   8 bit:  256 colori presi dall'immagine (taglio mediano su un campione), e un cubo 32x32x32 che dice per ogni colore
//           il piu' vicino della tavolozza. La tavolozza resta la stessa finche' basta (i delta XOR restano piccoli);
//           si rifa' solo se i colori nuovi ci stanno male (un preset tutto diverso), e allora si rimanda tutto.
import Foundation

enum FormatoFinestra: Int { case rgb24 = 0, rgb16 = 1, lut8 = 2
    var byte: Int { self == .rgb24 ? 3 : self == .rgb16 ? 2 : 1 }
    var nome: String { self == .rgb24 ? "24 bit" : self == .rgb16 ? "16 bit" : "8 bit" }
}

final class Tavolozza {
    private(set) var rgb = [UInt8](repeating: 0, count: 768)      // 256 colori R,G,B
    private var cubo = [UInt8](repeating: 0, count: 32768)         // (r>>3)<<10 | (g>>3)<<5 | b>>3 -> indice

    /// Taglio mediano su un campione dell'immagine RGB24 (al massimo ~16000 punti).
    init(da img: [UInt8], _ w: Int, _ h: Int) {
        let n = w * h
        let passo = max(1, n / 16000)
        var c: [UInt32] = []
        c.reserveCapacity(n / passo + 1)
        var i = 0
        while i < n { let k = i * 3; c.append(UInt32(img[k]) << 16 | UInt32(img[k + 1]) << 8 | UInt32(img[k + 2])); i += passo }
        var scatole: [ArraySlice<UInt32>] = [c[...]]
        while scatole.count < 256 {
            // la scatola con il lato piu' lungo (fra quelle con piu' di un colore)
            var migliore = -1, lato = 0, canale = 0
            for (j, s) in scatole.enumerated() where s.count > 1 {
                for ch in 0..<3 {
                    let sh = UInt32(16 - ch * 8)
                    var mn: UInt32 = 255, mx: UInt32 = 0
                    for v in s { let x = (v >> sh) & 255; if x < mn { mn = x }; if x > mx { mx = x } }
                    if Int(mx - mn) > lato { lato = Int(mx - mn); migliore = j; canale = ch }
                }
            }
            if migliore < 0 || lato == 0 { break }
            let sh = UInt32(16 - canale * 8)
            let ordinata = scatole[migliore].sorted { ($0 >> sh) & 255 < ($1 >> sh) & 255 }
            let meta = ordinata.count / 2
            scatole[migliore] = ordinata[..<meta]
            scatole.append(ordinata[meta...])
        }
        for (j, s) in scatole.enumerated() {
            var r = 0, g = 0, b = 0
            for v in s { r += Int(v >> 16 & 255); g += Int(v >> 8 & 255); b += Int(v & 255) }
            let k = max(1, s.count)
            rgb[j * 3] = UInt8(r / k); rgb[j * 3 + 1] = UInt8(g / k); rgb[j * 3 + 2] = UInt8(b / k)
        }
        let usati = max(1, scatole.count)
        // il cubo: per ogni cella il colore piu' vicino (centro della cella)
        rgb.withUnsafeBufferPointer { p in
            cubo.withUnsafeMutableBufferPointer { q in
                for cr in 0..<32 { for cg in 0..<32 { for cb in 0..<32 {
                    let r = cr * 8 + 4, g = cg * 8 + 4, b = cb * 8 + 4
                    var best = 0, bd = Int.max
                    for j in 0..<usati {
                        let dr = r - Int(p[j * 3]), dg = g - Int(p[j * 3 + 1]), db = b - Int(p[j * 3 + 2])
                        let d = 3 * dr * dr + 4 * dg * dg + 2 * db * db       // il verde conta di piu' per l'occhio
                        if d < bd { bd = d; best = j }
                    }
                    q[cr << 10 | cg << 5 | cb] = UInt8(best)
                }}}
            }
        }
    }

    /// RGB24 -> indici.
    func indici(_ img: [UInt8]) -> [UInt8] {
        let n = img.count / 3
        var out = [UInt8](repeating: 0, count: n)
        img.withUnsafeBufferPointer { s in cubo.withUnsafeBufferPointer { c in out.withUnsafeMutableBufferPointer { d in
            for i in 0..<n {
                let k = i * 3
                d[i] = c[Int(s[k] >> 3) << 10 | Int(s[k + 1] >> 3) << 5 | Int(s[k + 2] >> 3)]
            }
        }}}
        return out
    }

    /// Quanto ci stanno male i colori di questa immagine (errore medio al quadrato su un campione): sopra ~250 si rifa'.
    func errore(_ img: [UInt8]) -> Int {
        let n = img.count / 3
        let passo = max(1, n / 8000)
        var somma = 0, conti = 0, i = 0
        img.withUnsafeBufferPointer { s in cubo.withUnsafeBufferPointer { c in rgb.withUnsafeBufferPointer { p in
            while i < n {
                let k = i * 3
                let j = Int(c[Int(s[k] >> 3) << 10 | Int(s[k + 1] >> 3) << 5 | Int(s[k + 2] >> 3)])
                let dr = Int(s[k]) - Int(p[j * 3]), dg = Int(s[k + 1]) - Int(p[j * 3 + 1]), db = Int(s[k + 2]) - Int(p[j * 3 + 2])
                somma += (dr * dr + dg * dg + db * db) / 3; conti += 1
                i += passo
            }
        }}}
        return conti > 0 ? somma / conti : 0
    }
}

/// RGB24 -> RGB565 big endian.
func inRGB16(_ img: [UInt8]) -> [UInt8] {
    let n = img.count / 3
    var out = [UInt8](repeating: 0, count: n * 2)
    img.withUnsafeBufferPointer { s in out.withUnsafeMutableBufferPointer { d in
        for i in 0..<n {
            let k = i * 3
            let v = UInt16(s[k] >> 3) << 11 | UInt16(s[k + 1] >> 2) << 5 | UInt16(s[k + 2] >> 3)
            d[i * 2] = UInt8(v >> 8); d[i * 2 + 1] = UInt8(v & 255)
        }
    }}
    return out
}
