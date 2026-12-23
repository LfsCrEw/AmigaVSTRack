// Rete.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
// Socket POSIX semplici (TCP e UDP), senza librerie esterne. Tutto bloccante con attese precise (poll):
// ogni filo sa sempre quanto aspetta al massimo.
import Foundation
import Darwin

enum ErroreRete: Error, CustomStringConvertible {
    case chiuso, tempo, sistema(String)
    var description: String {
        switch self {
        case .chiuso: return "collegamento chiuso"
        case .tempo: return "tempo scaduto"
        case .sistema(let t): return t
        }
    }
}

/// Orologio del Mac che va solo avanti (secondi): note, anticipo, misure.
@inline(__always) func adesso() -> Double { Double(clock_gettime_nsec_np(CLOCK_UPTIME_RAW)) / 1e9 }

func erroreSistema(_ cosa: String) -> ErroreRete { .sistema("\(cosa): \(String(cString: strerror(errno)))") }

func indirizzo(_ host: String, _ porta: UInt16) -> sockaddr_in? {
    var a = sockaddr_in()
    a.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
    a.sin_family = sa_family_t(AF_INET)
    a.sin_port = porta.bigEndian
    if inet_pton(AF_INET, host, &a.sin_addr) != 1 {
        // nome (es. "localhost"): si risolve una volta
        var ris: UnsafeMutablePointer<addrinfo>?
        var h = addrinfo(); h.ai_family = AF_INET; h.ai_socktype = SOCK_STREAM
        guard getaddrinfo(host, nil, &h, &ris) == 0, let r = ris, let sa = r.pointee.ai_addr else { return nil }
        defer { freeaddrinfo(ris) }
        sa.withMemoryRebound(to: sockaddr_in.self, capacity: 1) { a.sin_addr = $0.pointee.sin_addr }
    }
    return a
}

func testoIP(_ a: in_addr) -> String {
    var a = a
    var b = [CChar](repeating: 0, count: 32)
    inet_ntop(AF_INET, &a, &b, 32)
    return String(cString: b)
}

/// Aspetta che fd sia leggibile (true) o che passi 'attesa' secondi (false). attesa nil = per sempre.
func aspettaLeggibile(_ fd: Int32, _ attesa: Double?) throws -> Bool {
    var p = pollfd(fd: fd, events: Int16(POLLIN), revents: 0)
    let ms: Int32 = attesa.map { Int32(max(0, min(Double(Int32.max), $0 * 1000))) } ?? -1
    while true {
        let r = poll(&p, 1, ms)
        if r > 0 { return true }
        if r == 0 { return false }
        if errno != EINTR { throw erroreSistema("poll") }
    }
}

final class TCP: @unchecked Sendable {
    let fd: Int32
    private var chiusa = false
    private let lockChiudi = NSLock()

    init(fd: Int32) {
        self.fd = fd
        var uno: Int32 = 1
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &uno, socklen_t(MemoryLayout<Int32>.size))
    }

    static func connetti(_ host: String, _ porta: UInt16, attesa: Double = 5) throws -> TCP {
        guard var a = indirizzo(host, porta) else { throw ErroreRete.sistema("indirizzo sconosciuto: \(host)") }
        let fd = socket(AF_INET, SOCK_STREAM, 0)
        if fd < 0 { throw erroreSistema("socket") }
        // collegamento con tempo massimo: non bloccante, poi poll in scrittura
        let fl = fcntl(fd, F_GETFL, 0)
        _ = fcntl(fd, F_SETFL, fl | O_NONBLOCK)
        let r = withUnsafePointer(to: &a) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
            connect(fd, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) } }
        if r != 0 {
            if errno != EINPROGRESS { let e = erroreSistema("connect \(host):\(porta)"); close(fd); throw e }
            var p = pollfd(fd: fd, events: Int16(POLLOUT), revents: 0)
            if poll(&p, 1, Int32(attesa * 1000)) <= 0 { close(fd); throw ErroreRete.tempo }
            var err: Int32 = 0; var l = socklen_t(MemoryLayout<Int32>.size)
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &l)
            if err != 0 { close(fd); throw ErroreRete.sistema("connect \(host):\(porta): \(String(cString: strerror(err)))") }
        }
        _ = fcntl(fd, F_SETFL, fl)
        let t = TCP(fd: fd)
        t.senzaRitardo()
        return t
    }

    func senzaRitardo() {
        var uno: Int32 = 1
        setsockopt(fd, Int32(IPPROTO_TCP), TCP_NODELAY, &uno, socklen_t(MemoryLayout<Int32>.size))
    }

    func manda(_ p: UnsafeRawBufferPointer) throws {
        var fatto = 0
        while fatto < p.count {
            let n = send(fd, p.baseAddress! + fatto, p.count - fatto, 0)
            if n < 0 { if errno == EINTR { continue }; throw erroreSistema("send") }
            fatto += n
        }
    }
    func manda(_ b: [UInt8]) throws { try b.withUnsafeBytes { try manda($0) } }

    /// Esattamente n byte in p (attesa = tempo massimo fra un pezzo e l'altro; nil = per sempre).
    func leggi(_ p: UnsafeMutableRawPointer, _ n: Int, attesa: Double?) throws {
        var fatto = 0
        while fatto < n {
            if let a = attesa, !(try aspettaLeggibile(fd, a)) { throw ErroreRete.tempo }
            let r = recv(fd, p + fatto, n - fatto, 0)
            if r == 0 { throw ErroreRete.chiuso }
            if r < 0 { if errno == EINTR || errno == EAGAIN { continue }; throw erroreSistema("recv") }
            fatto += r
        }
    }
    func leggi(_ n: Int, attesa: Double?) throws -> [UInt8] {
        if n == 0 { return [] }
        var b = [UInt8](repeating: 0, count: n)
        try b.withUnsafeMutableBytes { try leggi($0.baseAddress!, n, attesa: attesa) }
        return b
    }
    /// Butta n byte (risposte che non servono).
    func salta(_ n: Int, attesa: Double?) throws {
        var resta = n
        var b = [UInt8](repeating: 0, count: min(max(n, 1), 65536))
        while resta > 0 {
            let k = min(resta, b.count)
            try b.withUnsafeMutableBytes { try leggi($0.baseAddress!, k, attesa: attesa) }
            resta -= k
        }
    }

    func chiudi() {
        lockChiudi.lock(); defer { lockChiudi.unlock() }
        if !chiusa { chiusa = true; shutdown(fd, SHUT_RDWR); close(fd) }
    }
    deinit { chiudi() }
}

final class Ascoltatore {
    let fd: Int32
    init(porta: UInt16) throws {
        fd = socket(AF_INET, SOCK_STREAM, 0)
        if fd < 0 { throw erroreSistema("socket") }
        var uno: Int32 = 1
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &uno, socklen_t(MemoryLayout<Int32>.size))
        var a = sockaddr_in(); a.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        a.sin_family = sa_family_t(AF_INET); a.sin_port = porta.bigEndian; a.sin_addr.s_addr = INADDR_ANY
        let r = withUnsafePointer(to: &a) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
            bind(fd, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) } }
        if r != 0 { let e = erroreSistema("porta TCP \(porta)"); close(fd); throw e }
        listen(fd, 2)
    }
    /// -> (collegamento, indirizzo di chi si collega)
    func accetta() throws -> (TCP, String) {
        while true {
            var a = sockaddr_in(); var l = socklen_t(MemoryLayout<sockaddr_in>.size)
            let c = withUnsafeMutablePointer(to: &a) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { accept(fd, $0, &l) } }
            if c < 0 { if errno == EINTR { continue }; throw erroreSistema("accept") }
            let t = TCP(fd: c); t.senzaRitardo()
            return (t, testoIP(a.sin_addr))
        }
    }
}

final class UDP: @unchecked Sendable {
    let fd: Int32
    init(porta: UInt16 = 0) throws {
        fd = socket(AF_INET, SOCK_DGRAM, 0)
        if fd < 0 { throw erroreSistema("socket UDP") }
        var a = sockaddr_in(); a.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        a.sin_family = sa_family_t(AF_INET); a.sin_port = porta.bigEndian; a.sin_addr.s_addr = INADDR_ANY
        let r = withUnsafePointer(to: &a) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
            bind(fd, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) } }
        if r != 0 { let e = erroreSistema("porta UDP \(porta)"); close(fd); throw e }
    }
    /// Non aspetta mai (se l'Amiga si sta riavviando "Host is down": si ignora, l'audio non deve fermarsi).
    func manda(_ p: UnsafeRawBufferPointer, a dest: sockaddr_in) {
        var d = dest
        _ = withUnsafePointer(to: &d) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
            sendto(fd, p.baseAddress, p.count, 0, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) } }
    }
    func manda(_ b: [UInt8], a dest: sockaddr_in) { b.withUnsafeBytes { manda($0, a: dest) } }
    /// Un pacchetto in b (o nil se non c'e' niente entro 'attesa'). -> (byte letti, indirizzo di chi manda)
    func ricevi(_ b: UnsafeMutableRawBufferPointer, attesa: Double?) -> (Int, String)? {
        guard (try? aspettaLeggibile(fd, attesa)) == true else { return nil }
        var a = sockaddr_in(); var l = socklen_t(MemoryLayout<sockaddr_in>.size)
        let n = withUnsafeMutablePointer(to: &a) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
            recvfrom(fd, b.baseAddress, b.count, 0, $0, &l) } }
        return n < 0 ? nil : (n, testoIP(a.sin_addr))
    }
    func chiudi() { close(fd) }
}

// ---------- byte in fila (big endian per l'Amiga, little endian per AudioGridder) ----------
struct Byte {
    var b: [UInt8] = []
    init(capienza: Int = 64) { b.reserveCapacity(capienza) }
    mutating func u8(_ x: Int) { b.append(UInt8(truncatingIfNeeded: x)) }
    mutating func u16be(_ x: Int) { b.append(UInt8(truncatingIfNeeded: x >> 8)); b.append(UInt8(truncatingIfNeeded: x)) }
    mutating func u32be(_ x: Int) { for s in [24, 16, 8, 0] { b.append(UInt8(truncatingIfNeeded: x >> s)) } }
    mutating func i32le(_ x: Int) { let v = UInt32(truncatingIfNeeded: x); for s in [0, 8, 16, 24] { b.append(UInt8(truncatingIfNeeded: v >> UInt32(s))) } }
    mutating func u16le(_ x: Int) { b.append(UInt8(truncatingIfNeeded: x)); b.append(UInt8(truncatingIfNeeded: x >> 8)) }
    mutating func u64le(_ x: UInt64) { for s in stride(from: 0, to: 64, by: 8) { b.append(UInt8(truncatingIfNeeded: x >> UInt64(s))) } }
    mutating func f32le(_ x: Float) { let v = x.bitPattern; for s in [0, 8, 16, 24] { b.append(UInt8(truncatingIfNeeded: v >> UInt32(s))) } }
    mutating func f64le(_ x: Double) { u64le(x.bitPattern) }
    mutating func zeri(_ n: Int) { b.append(contentsOf: repeatElement(0, count: n)) }
    mutating func byte(_ x: [UInt8]) { b.append(contentsOf: x) }
    mutating func byte<S: Sequence>(_ x: S) where S.Element == UInt8 { b.append(contentsOf: x) }
}

@inline(__always) func i32le(_ b: [UInt8], _ i: Int) -> Int {
    Int(Int32(bitPattern: UInt32(b[i]) | UInt32(b[i + 1]) << 8 | UInt32(b[i + 2]) << 16 | UInt32(b[i + 3]) << 24))
}
@inline(__always) func u16be(_ b: [UInt8], _ i: Int) -> Int { Int(b[i]) << 8 | Int(b[i + 1]) }
@inline(__always) func u32be(_ b: [UInt8], _ i: Int) -> Int { Int(b[i]) << 24 | Int(b[i + 1]) << 16 | Int(b[i + 2]) << 8 | Int(b[i + 3]) }

/// Testi verso l'Amiga: parti separate da \0 (UTF-8, come il Bridge Python).
func testo(_ parti: String...) -> [UInt8] {
    var b: [UInt8] = []
    for (i, p) in parti.enumerated() { if i > 0 { b.append(0) }; b.append(contentsOf: Array(p.utf8)) }
    return b
}
/// Testo latin-1 (avvisi e registrazione: l'Amiga li stampa cosi' come sono), tagliato a 'max' byte.
func latin1(_ t: String, max: Int) -> [UInt8] {
    var b: [UInt8] = []
    for u in t.unicodeScalars { b.append(u.value < 256 ? UInt8(u.value) : 63); if b.count >= max { break } }
    return b
}
/// Primo testo terminato da \0.
func primoTesto(_ b: ArraySlice<UInt8>, latin: Bool = false) -> String {
    let fine = b.firstIndex(of: 0) ?? b.endIndex
    let s = b[b.startIndex..<fine]
    if latin { return String(s.map { Character(Unicode.Scalar($0)) }) }
    return String(decoding: s, as: UTF8.self)
}

/// Divide i byte in messaggi MIDI completi (anche con lo "stato corrente"), come camd.dividi.
func dividiMIDI(_ b: ArraySlice<UInt8>) -> [[UInt8]] {
    var out: [[UInt8]] = []
    var stato: UInt8 = 0
    var i = b.startIndex
    while i < b.endIndex {
        let x = b[i]
        if x >= 0xF8 { out.append([x]); i += 1; continue }                  // tempo reale: un byte da solo
        if x == 0xF2 && i + 2 < b.endIndex && b[i + 1] < 0x80 && b[i + 2] < 0x80 {   // 1.0x: posizione nel brano
            out.append([x, b[i + 1], b[i + 2]]); stato = 0; i += 3; continue
        }
        if x >= 0xF0 {                                                       // sistema / sysex: si salta
            stato = 0; i += 1
            while i < b.endIndex && b[i] < 0x80 { i += 1 }
            continue
        }
        if x >= 0x80 { stato = x; i += 1 }
        if stato == 0 { i += 1; continue }                                   // dati senza stato
        let n = (stato & 0xF0) == 0xC0 || (stato & 0xF0) == 0xD0 ? 1 : 2
        if i + n > b.endIndex { break }
        out.append([stato] + b[i..<(i + n)])
        i += n
    }
    return out
}
