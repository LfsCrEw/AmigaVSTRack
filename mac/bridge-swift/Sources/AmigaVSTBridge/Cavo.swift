import Foundation
import Darwin

/// MIDI DAL CAVO FTDI (1.0z, 23/12/2026). OctaMED non usa CAMD: scrive il MIDI direttamente nella porta seriale dell'Amiga.
/// Sulla V4 Ultimate la seriale, le prese MIDI e il cavo FTDI verso il Mac sono sulla stessa linea: a 31250 baud il Mac
/// riceve gli stessi byte (provato col Bridge Python il 06/12/2026, OctaMED SoundStudio 1.02). Qui passa anche il CLOCK:
/// OctaMED lo scrive diretto nella porta (non nella coda che il rack legge in memoria), quindi dal cavo arriva sempre.
/// Si accende quando il rack dice "SERI" 1 ("Attiva MED: dal cavo FTDI"), si spegne con "SERI" 0 o quando il rack se ne
/// va: il cavo torna libero per il debug. Note e clock vanno a smista() come quelli che arrivano dalla rete.
final class Cavo {
    private let lock = NSLock()
    private var fd: Int32 = -1
    private var giro = 0                            // ogni accendi/spegni cambia giro: il filo vecchio si ferma da solo
    private let smista: ([[UInt8]]) -> Void
    private let avviso: (String) -> Void

    init(smista: @escaping ([[UInt8]]) -> Void, avviso: @escaping (String) -> Void) {
        self.smista = smista; self.avviso = avviso
    }

    var acceso: Bool { lock.lock(); defer { lock.unlock() }; return fd >= 0 }

    func accendi() {
        lock.lock()
        if fd >= 0 { lock.unlock(); return }        // gia' acceso
        giro += 1
        let mio = giro
        lock.unlock()
        Thread.detachNewThread { [weak self] in self?.filo(mio) }
    }

    func spegni(motivo: String = "") {
        lock.lock()
        giro += 1
        let f = fd; fd = -1
        lock.unlock()
        if f >= 0 { close(f); log("MIDI dal cavo FTDI: spento\(motivo) (il cavo e' di nuovo libero per il debug)") }
    }

    /// il primo /dev/cu.usbserial-* (il cavo FTDI della V4)
    private func nomeCavo() -> String? {
        let tutti = (try? FileManager.default.contentsOfDirectory(atPath: "/dev")) ?? []
        return tutti.filter { $0.hasPrefix("cu.usbserial-") }.sorted().first.map { "/dev/" + $0 }
    }

    private func apri(_ nome: String) -> Int32 {
        let f = open(nome, O_RDWR | O_NOCTTY | O_NONBLOCK)
        if f < 0 { return -1 }
        var t = termios()
        if tcgetattr(f, &t) != 0 { close(f); return -1 }
        cfmakeraw(&t)
        t.c_cflag |= tcflag_t(CLOCAL | CREAD)
        t.c_cflag &= ~tcflag_t(CRTSCTS | PARENB | CSTOPB)
        t.c_cflag = (t.c_cflag & ~tcflag_t(CSIZE)) | tcflag_t(CS8)
        cfsetspeed(&t, speed_t(B38400))             // provvisorio: i 31250 baud del MIDI si mettono dopo (non sono uno standard)
        if tcsetattr(f, TCSANOW, &t) != 0 { close(f); return -1 }
        var v = speed_t(31250)
        let IOSSIOSPEED: UInt = 0x80085402            // _IOW('T', 2, speed_t): velocita' qualsiasi sui driver che la reggono (FTDI si')
        if ioctl(f, IOSSIOSPEED, &v) != 0 { close(f); return -1 }
        tcflush(f, TCIFLUSH)
        return f
    }

    private func filo(_ mio: Int) {
        guard let nome = nomeCavo() else { avviso("MIDI dal cavo: il cavo FTDI non e' collegato al Mac"); return }
        let f = apri(nome)
        if f < 0 { avviso("MIDI dal cavo: \(nome) occupato o non si apre (monitor del debug acceso?)"); return }
        lock.lock()
        if mio != giro || fd >= 0 { lock.unlock(); close(f); return }             // spento (o riacceso) nel frattempo
        fd = f
        lock.unlock()
        avviso("MIDI dal cavo FTDI acceso (\(nome), 31250 baud): note e clock di OctaMED")
        var buf = [UInt8](repeating: 0, count: 256)
        var stato: UInt8 = 0, dati: [UInt8] = [], inSistema = false
        var pf = pollfd(fd: f, events: Int16(POLLIN), revents: 0)
        while true {
            lock.lock(); let vivo = mio == giro; lock.unlock()
            if !vivo { return }
            pf.revents = 0
            let r = poll(&pf, 1, 100)
            if r < 0 && errno == EINTR { continue }
            if r < 0 || pf.revents & Int16(POLLHUP | POLLERR | POLLNVAL) != 0 { break }
            if r == 0 { continue }
            let n = read(f, &buf, buf.count)
            if n < 0 && (errno == EAGAIN || errno == EINTR) { continue }
            if n <= 0 { break }
            var out: [[UInt8]] = []
            for x in buf[0..<n] {
                if x >= 0xF8 {                      // tempo reale: puo' cadere in mezzo a un messaggio, non lo tocca
                    if x == 0xF8 || (0xFA...0xFC).contains(x) {
                        if !out.isEmpty { smista(out); out = [] }   // il colpo va al tempo subito, con la sua ora
                        smista([[x]])
                    }
                    continue                        // FE (active sensing) e il resto: ai plugin non serve
                }
                if x >= 0xF0 {                      // sistema: F2 (posizione) si tiene, il resto si salta
                    stato = x == 0xF2 ? 0xF2 : 0; dati = []; inSistema = x != 0xF2
                    continue
                }
                if x >= 0x80 { stato = x; dati = []; inSistema = false; continue }
                if stato == 0 || inSistema { continue }
                dati.append(x)
                let serve = stato == 0xF2 ? 2 : (stato & 0xF0) == 0xC0 || (stato & 0xF0) == 0xD0 ? 1 : 2
                if dati.count == serve {
                    out.append([stato] + dati); dati = []
                    if stato == 0xF2 { stato = 0 }  // dopo un messaggio di sistema niente "stato corrente"
                }
            }
            if !out.isEmpty { smista(out) }
        }
        lock.lock()
        let mioAncora = mio == giro && fd == f
        if mioAncora { fd = -1 }
        lock.unlock()
        if mioAncora { close(f); avviso("MIDI dal cavo: il cavo FTDI si e' staccato") }
    }
}
