// Tasti.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
// I tasti premuti nella finestra del plugin sull'Amiga (RackFinestra 0.6, messaggio "TAST") arrivano al plugin sul Mac.
//   tipo 0 = carattere (valore = byte ISO-8859-1, gia' tradotto dalla keymap dell'Amiga)
//   tipo 1 = tasto speciale (valore = numero in `speciali`)
//   modificatori: 1 Shift, 2 Ctrl, 4 Alt, 8 Amiga (sul Mac diventa Cmd: Amiga+C/V/X/A/Z = copia/incolla/...)
// Il carattere diventa il tasto VERO del Mac che lo scrive con la tastiera scelta sul Mac (italiana, americana...):
// la tabella si fa una volta sola con UCKeyTranslate, DAL FILO PRINCIPALE (macOS 14+ lo pretende), prima dei fili.
import Foundation
import Carbon
import CoreGraphics

enum Tasti {
    /// tasti speciali: numero che manda l'Amiga -> codice del tasto sul Mac (kVK_*)
    static let speciali: [Int: CGKeyCode] = [1: 0x24, 2: 0x4C, 3: 0x33, 4: 0x75, 5: 0x30, 6: 0x35,
                                             7: 0x7E, 8: 0x7D, 9: 0x7C, 10: 0x7B, 11: 0x73, 12: 0x77]
    struct Voce: Equatable { let kc: CGKeyCode; let shift: Bool; let opt: Bool }
    private(set) static var tabella: [UInt32: Voce] = [:]     // carattere (Unicode) -> tasto

    static func prepara() {
        var t: [UInt32: Voce] = [:]
        if let src = TISCopyCurrentKeyboardLayoutInputSource()?.takeRetainedValue(),
           let p = TISGetInputSourceProperty(src, kTISPropertyUnicodeKeyLayoutData) {
            let dati = Unmanaged<CFData>.fromOpaque(p).takeUnretainedValue()
            if let base = CFDataGetBytePtr(dati) {
                let lay = UnsafeRawPointer(base).assumingMemoryBound(to: UCKeyboardLayout.self)
                let tipo = UInt32(LMGetKbdType())
                var buf = [UniChar](repeating: 0, count: 4)
                for (shift, opt) in [(false, false), (true, false), (false, true), (true, true)] {   // prima senza modificatori
                    let mod = UInt32((shift ? 2 : 0) | (opt ? 8 : 0))           // (shiftKey >> 8), (optionKey >> 8)
                    for kc in 0..<128 {
                        if [0x24, 0x30, 0x31, 0x33, 0x35, 0x4C].contains(kc) || (0x41...0x5C).contains(kc) { continue }
                        var morto: UInt32 = 0, n = 0
                        let r = UCKeyTranslate(lay, UInt16(kc), UInt16(kUCKeyActionDown), mod, tipo,
                                               OptionBits(kUCKeyTranslateNoDeadKeysMask), &morto, 4, &n, &buf)
                        guard r == noErr, n == 1, let u = Unicode.Scalar(UInt32(buf[0])),
                              ![.control, .format, .unassigned, .surrogate, .privateUse, .lineSeparator, .paragraphSeparator].contains(u.properties.generalCategory), u.value != 0x20, t[u.value] == nil else { continue }
                        t[u.value] = Voce(kc: CGKeyCode(kc), shift: shift, opt: opt)
                    }
                }
            }
        } else {
            log("tasti: tastiera del Mac non letta")
        }
        t[0x20] = Voce(kc: 0x31, shift: false, opt: false)
        tabella = t
    }

    /// -> (codice tasto Mac o nil, flag, testo da attaccare o nil), oppure nil se il tasto non si sa fare.
    static func traduci(tipo: Int, valore: Int, mod: Int) -> (CGKeyCode?, CGEventFlags, String?)? {
        var flag: CGEventFlags = []
        if mod & 2 != 0 { flag.insert(.maskControl) }
        if mod & 8 != 0 { flag.insert(.maskCommand) }
        if tipo == 1 {
            guard let kc = speciali[valore] else { return nil }
            if mod & 1 != 0 { flag.insert(.maskShift) }
            if mod & 4 != 0 { flag.insert(.maskAlternate) }
            return (kc, flag, nil)
        }
        let c = UInt32(valore & 255)                            // ISO-8859-1 = i primi 256 punti di Unicode
        let testo = String(Character(Unicode.Scalar(c)!))
        let minuscola = testo.lowercased().unicodeScalars.first.map { $0.value } ?? c
        let voce = tabella[c] ?? tabella[minuscola]
        if mod & (2 | 8) != 0 {                                 // Ctrl/Cmd + lettera: conta il tasto, non il testo
            guard let v = voce else { return nil }
            if mod & 1 != 0 { flag.insert(.maskShift) }
            return (v.kc, flag, nil)
        }
        if let v = tabella[c] {
            if v.shift { flag.insert(.maskShift) }
            if v.opt { flag.insert(.maskAlternate) }
            return (v.kc, flag, testo)
        }
        return (nil, [], testo)                                  // carattere che la tastiera del Mac non ha: solo il testo
    }

    /// Senza permesso Accessibilita': i codici per il messaggio Key (67) di AudioGridder (Shift 0x38, Option 0x3A,
    /// Control 0x3B; Cmd+C/V/X/A diventano i suoi codici copia/incolla/taglia/tutto). nil = non si sa fare.
    static func codiciAudioGridder(tipo: Int, valore: Int, mod: Int) -> [Int]? {
        guard let (kc0, flag, _) = traduci(tipo: tipo, valore: valore, mod: mod), let kc = kc0 else { return nil }
        if mod & 8 != 0 {
            let l = String(Character(Unicode.Scalar(UInt32(valore & 255))!)).lowercased()
            if let s = ["c": 0xF0, "v": 0xF1, "x": 0xF2, "a": 0xF3][l] { return [s] }
            return nil
        }
        var c: [Int] = []
        if flag.contains(.maskShift) { c.append(0x38) }
        if flag.contains(.maskAlternate) { c.append(0x3A) }
        if flag.contains(.maskControl) { c.append(0x3B) }
        return c + [Int(kc)]
    }
}
