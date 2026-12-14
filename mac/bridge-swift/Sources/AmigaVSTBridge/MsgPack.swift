// MsgPack.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
// Lettore msgpack minimo (solo lettura): AudioGridder manda l'elenco dei plugin in questo formato.
// Scritto dalla specifica pubblica di msgpack, nessuna libreria esterna.
import Foundation

indirect enum MP {
    case niente, vero(Bool), intero(Int64), decimale(Double), testo(String), binario([UInt8]), lista([MP]), mappa([(MP, MP)])

    var comeTesto: String? {
        switch self {
        case .testo(let s): return s
        case .intero(let i): return String(i)
        case .binario(let b): return String(decoding: b, as: UTF8.self)
        default: return nil
        }
    }
    var comeBool: Bool? {
        switch self {
        case .vero(let b): return b
        case .intero(let i): return i != 0
        default: return nil
        }
    }
    var comeIntero: Int? {
        switch self {
        case .intero(let i): return Int(i)
        case .decimale(let d): return Int(d)
        default: return nil
        }
    }
    /// Il primo campo che c'e' fra i nomi dati (come campo() del Python).
    func campo(_ nomi: String...) -> MP? {
        guard case .mappa(let m) = self else { return nil }
        for n in nomi { for (k, v) in m where k.comeTesto == n { return v } }
        return nil
    }
    var elementi: [MP] {
        switch self {
        case .lista(let l): return l
        case .mappa(let m): return m.map { $0.1 }
        default: return []
        }
    }
}

struct LettoreMP {
    let b: [UInt8]
    var i = 0
    init(_ b: [UInt8]) { self.b = b }

    enum Errore: Error { case finito, sconosciuto(UInt8) }

    mutating func u8() throws -> UInt8 { guard i < b.count else { throw Errore.finito }; defer { i += 1 }; return b[i] }
    mutating func be(_ n: Int) throws -> UInt64 {
        guard i + n <= b.count else { throw Errore.finito }
        var v: UInt64 = 0
        for k in 0..<n { v = v << 8 | UInt64(b[i + k]) }
        i += n
        return v
    }
    mutating func pezzo(_ n: Int) throws -> [UInt8] {
        guard n >= 0, i + n <= b.count else { throw Errore.finito }
        defer { i += n }
        return Array(b[i..<(i + n)])
    }

    mutating func valore() throws -> MP {
        let t = try u8()
        switch t {
        case 0x00...0x7F: return .intero(Int64(t))
        case 0x80...0x8F: return try mappa(Int(t & 0x0F))
        case 0x90...0x9F: return try lista(Int(t & 0x0F))
        case 0xA0...0xBF: return .testo(String(decoding: try pezzo(Int(t & 0x1F)), as: UTF8.self))
        case 0xC0: return .niente
        case 0xC2: return .vero(false)
        case 0xC3: return .vero(true)
        case 0xC4: return .binario(try pezzo(Int(try be(1))))
        case 0xC5: return .binario(try pezzo(Int(try be(2))))
        case 0xC6: return .binario(try pezzo(Int(try be(4))))
        case 0xC7: let n = Int(try be(1)); _ = try u8(); return .binario(try pezzo(n))     // ext: come binario
        case 0xC8: let n = Int(try be(2)); _ = try u8(); return .binario(try pezzo(n))
        case 0xC9: let n = Int(try be(4)); _ = try u8(); return .binario(try pezzo(n))
        case 0xCA: return .decimale(Double(Float(bitPattern: UInt32(try be(4)))))
        case 0xCB: return .decimale(Double(bitPattern: try be(8)))
        case 0xCC: return .intero(Int64(try be(1)))
        case 0xCD: return .intero(Int64(try be(2)))
        case 0xCE: return .intero(Int64(try be(4)))
        case 0xCF: return .intero(Int64(bitPattern: try be(8)))
        case 0xD0: return .intero(Int64(Int8(bitPattern: UInt8(try be(1)))))
        case 0xD1: return .intero(Int64(Int16(bitPattern: UInt16(try be(2)))))
        case 0xD2: return .intero(Int64(Int32(bitPattern: UInt32(try be(4)))))
        case 0xD3: return .intero(Int64(bitPattern: try be(8)))
        case 0xD4: _ = try u8(); return .binario(try pezzo(1))                                 // fixext
        case 0xD5: _ = try u8(); return .binario(try pezzo(2))
        case 0xD6: _ = try u8(); return .binario(try pezzo(4))
        case 0xD7: _ = try u8(); return .binario(try pezzo(8))
        case 0xD8: _ = try u8(); return .binario(try pezzo(16))
        case 0xD9: return .testo(String(decoding: try pezzo(Int(try be(1))), as: UTF8.self))
        case 0xDA: return .testo(String(decoding: try pezzo(Int(try be(2))), as: UTF8.self))
        case 0xDB: return .testo(String(decoding: try pezzo(Int(try be(4))), as: UTF8.self))
        case 0xDC: return try lista(Int(try be(2)))
        case 0xDD: return try lista(Int(try be(4)))
        case 0xDE: return try mappa(Int(try be(2)))
        case 0xDF: return try mappa(Int(try be(4)))
        case 0xE0...0xFF: return .intero(Int64(Int8(bitPattern: t)))
        default: throw Errore.sconosciuto(t)
        }
    }
    mutating func lista(_ n: Int) throws -> MP {
        var l: [MP] = []; l.reserveCapacity(min(n, 100000))
        for _ in 0..<n { l.append(try valore()) }
        return .lista(l)
    }
    mutating func mappa(_ n: Int) throws -> MP {
        var m: [(MP, MP)] = []; m.reserveCapacity(min(n, 100000))
        for _ in 0..<n { let k = try valore(); m.append((k, try valore())) }
        return .mappa(m)
    }
}
