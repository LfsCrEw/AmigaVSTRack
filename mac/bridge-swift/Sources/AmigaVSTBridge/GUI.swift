// GUI.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
// La finestrella del Bridge: indirizzi, porte, AudioGridderServer, slot, canali, MIXER, registrazione e il log.
// Solo AppKit, costruita nel codice (niente file di interfaccia). Si aggiorna 2 volte al secondo leggendo una
// "fotografia" dei dati: non tocca mai il filo dell'audio.
import AppKit
import ApplicationServices

/// Gli indirizzi IPv4 del Mac (senza 127.0.0.1), con il nome della scheda: "en0 192.168.0.10".
/// Riavvio pulito (dal tasto o con "kill -HUP"): scarica i plugin, chiude tutto e riparte lo stesso programma
/// con gli stessi argomenti, nello stesso processo (execv). Il rack sull'Amiga si ricollega da solo.
func riavviaOra(_ sv: Servizio) {
    log("Bridge: riavvio")
    sv.chiudi()
    for fd in 3..<getdtablesize() { _ = fcntl(fd, F_SETFD, FD_CLOEXEC) }       // nessuna porta resta occupata
    let prog = Bundle.main.executablePath ?? CommandLine.arguments[0]
    var argv: [UnsafeMutablePointer<CChar>?] = CommandLine.arguments.map { strdup($0) } + [nil]
    execv(prog, &argv)
    log("Bridge: riavvio non riuscito (errore \(errno))")                  // se execv torna, qualcosa non va
}

func indirizziMac() -> [String] {
    var r: [String] = []
    var lista: UnsafeMutablePointer<ifaddrs>?
    guard getifaddrs(&lista) == 0, let primo = lista else { return r }
    defer { freeifaddrs(lista) }
    var p: UnsafeMutablePointer<ifaddrs>? = primo
    while let a = p {
        defer { p = a.pointee.ifa_next }
        guard let sa = a.pointee.ifa_addr, sa.pointee.sa_family == UInt8(AF_INET),
              a.pointee.ifa_flags & UInt32(IFF_UP) != 0, a.pointee.ifa_flags & UInt32(IFF_LOOPBACK) == 0 else { continue }
        var h = [CChar](repeating: 0, count: Int(NI_MAXHOST))
        if getnameinfo(sa, socklen_t(sa.pointee.sa_len), &h, socklen_t(h.count), nil, 0, NI_NUMERICHOST) == 0 {
            r.append("\(String(cString: a.pointee.ifa_name)) \(String(cString: h))")
        }
    }
    return r
}

final class Finestrella: NSObject, NSApplicationDelegate, NSWindowDelegate {
    let sv: Servizio
    private var finestra: NSWindow!
    private let stato = NSTextView()
    private let registro = NSTextView()
    private var orologio: Timer?
    private var ipMac: [String] = []
    private var tIpMac = 0.0

    init(_ sv: Servizio) { self.sv = sv }

    // ---------------------------------------------------------------- costruzione
    func applicationDidFinishLaunching(_ n: Notification) {
        menu()
        finestra = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 760, height: 640),
                            styleMask: [.titled, .closable, .miniaturizable, .resizable], backing: .buffered, defer: false)
        finestra.title = "Amiga VST Bridge \(VERSIONE)"
        finestra.minSize = NSSize(width: 520, height: 420)
        finestra.delegate = self
        finestra.setFrameAutosaveName("AmigaVSTBridge")
        if !finestra.setFrameUsingName("AmigaVSTBridge") { finestra.center() }

        let carattere = NSFont.monospacedSystemFont(ofSize: 11.5, weight: .regular)
        for t in [stato, registro] {
            t.isEditable = false; t.isSelectable = true; t.isRichText = true
            t.font = carattere; t.textContainerInset = NSSize(width: 6, height: 6)
            t.autoresizingMask = [.width]
            t.isVerticallyResizable = true; t.isHorizontallyResizable = false
            t.textContainer?.widthTracksTextView = true
        }
        stato.drawsBackground = false
        registro.backgroundColor = NSColor.textBackgroundColor

        let s1 = scorre(stato), s2 = scorre(registro)
        s2.borderType = .bezelBorder

        let titoloLog = NSTextField(labelWithString: "Log")
        titoloLog.font = NSFont.boldSystemFont(ofSize: 12)
        let copia = NSButton(title: "Copia il log", target: self, action: #selector(copiaLog))
        let pulisci = NSButton(title: "Svuota", target: self, action: #selector(svuotaLog))
        let cartella = NSButton(title: "Cartella registrazioni", target: self, action: #selector(apriCartella))
        let riavvia = NSButton(title: "Riavvia Bridge", target: self, action: #selector(riavviaBridge))
        let spegni = NSButton(title: "Spegni", target: self, action: #selector(spegniBridge))
        spegni.contentTintColor = .systemRed
        let riga = NSStackView(views: [titoloLog, NSView(), cartella, pulisci, copia, riavvia, spegni])
        riga.orientation = .horizontal; riga.spacing = 8
        riga.setHuggingPriority(.defaultHigh, for: .vertical)

        // stato sopra, log sotto: la divisione si sposta col mouse
        let sotto = NSStackView(views: [riga, s2])
        sotto.orientation = .vertical; sotto.alignment = .leading; sotto.spacing = 4
        sotto.edgeInsets = NSEdgeInsets(top: 6, left: 8, bottom: 8, right: 8)
        riga.widthAnchor.constraint(equalTo: sotto.widthAnchor, constant: -16).isActive = true
        s2.widthAnchor.constraint(equalTo: sotto.widthAnchor, constant: -16).isActive = true

        let div = NSSplitView()
        div.isVertical = false; div.dividerStyle = .thin
        div.addArrangedSubview(s1); div.addArrangedSubview(sotto)
        div.autosaveName = "AmigaVSTBridge.divisione"
        finestra.contentView = div
        div.setPosition(330, ofDividerAt: 0)

        finestra.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
        aggiorna()
        orologio = Timer.scheduledTimer(withTimeInterval: 0.5, repeats: true) { [weak self] _ in self?.aggiorna() }
    }

    private func scorre(_ t: NSTextView) -> NSScrollView {
        let s = NSScrollView()
        s.hasVerticalScroller = true; s.autohidesScrollers = false     // la barra c'e' sempre e si trascina
        s.drawsBackground = false
        s.documentView = t
        t.minSize = NSSize(width: 0, height: 0)
        t.maxSize = NSSize(width: CGFloat.greatestFiniteMagnitude, height: CGFloat.greatestFiniteMagnitude)
        return s
    }

    private func menu() {
        let m = NSMenu()
        let app = NSMenuItem(); m.addItem(app)
        let ma = NSMenu()
        ma.addItem(withTitle: "Informazioni su Amiga VST Bridge", action: #selector(informazioni), keyEquivalent: "").target = self
        ma.addItem(.separator())
        ma.addItem(withTitle: "Nascondi", action: #selector(NSApplication.hide(_:)), keyEquivalent: "h")
        ma.addItem(.separator())
        ma.addItem(withTitle: "Esci da Amiga VST Bridge", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        app.submenu = ma
        let mod = NSMenuItem(); m.addItem(mod)
        let mm = NSMenu(title: "Modifica")
        mm.addItem(withTitle: "Copia", action: #selector(NSText.copy(_:)), keyEquivalent: "c")
        mm.addItem(withTitle: "Seleziona tutto", action: #selector(NSText.selectAll(_:)), keyEquivalent: "a")
        mod.submenu = mm
        let fin = NSMenuItem(); m.addItem(fin)
        let mf = NSMenu(title: "Finestra")
        mf.addItem(withTitle: "Riduci", action: #selector(NSWindow.miniaturize(_:)), keyEquivalent: "m")
        fin.submenu = mf
        NSApp.mainMenu = m
    }

    // ---------------------------------------------------------------- azioni
    @objc private func copiaLog() {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(Log.tutti.copia().joined(separator: "\n"), forType: .string)
    }
    @objc private func svuotaLog() { Log.tutti.svuota(); registro.string = "" }
    @objc private func apriCartella() {
        try? FileManager.default.createDirectory(atPath: cartellaMac, withIntermediateDirectories: true)
        NSWorkspace.shared.open(URL(fileURLWithPath: cartellaMac))
    }
    private func chiedi(_ titolo: String, _ testo: String, _ si: String) -> Bool {
        let a = NSAlert()
        a.messageText = titolo; a.informativeText = testo
        a.addButton(withTitle: si); a.addButton(withTitle: "Annulla")
        return a.runModal() == .alertFirstButtonReturn
    }
    /// Riavvio pulito: scarica i plugin, chiude tutto e riparte lo stesso programma con gli stessi argomenti
    /// (stesso processo, execv). Il rack sull'Amiga si ricollega da solo.
    @objc private func riavviaBridge() {
        guard chiedi("Riavvio il Bridge?", "I plugin caricati si scaricano e la registrazione, se c'e', si ferma. " +
                     "Il rack sull'Amiga si ricollega da solo; poi ricarichi i tuoi strumenti.", "Riavvia") else { return }
        riavviaOra(sv)
    }
    @objc private func spegniBridge() {
        guard chiedi("Spengo il Bridge?", "I plugin caricati si scaricano e l'Amiga resta senza Bridge finche' non lo riapri.",
                     "Spegni") else { return }
        NSApp.terminate(nil)
    }
    @objc private func informazioni() {
        let a = NSAlert()
        a.messageText = "Amiga VST Bridge \(VERSIONE)"
        a.informativeText = "Il ponte fra Amiga VST Rack (sull'Amiga) e AudioGridderServer (sul Mac).\n\nSkIzZoLFs / LfsCrew"
        a.runModal()
    }

    func windowWillClose(_ n: Notification) { NSApp.terminate(nil) }
    func applicationShouldTerminateAfterLastWindowClosed(_ a: NSApplication) -> Bool { true }
    func applicationWillTerminate(_ n: Notification) { log("Bridge: chiudo"); sv.chiudi() }

    // ---------------------------------------------------------------- aggiornamento
    private func aggiorna() {
        if let righe = Log.tutti.seCambiato() {
            let giu = registro.visibleRect.maxY >= registro.bounds.maxY - 30     // era in fondo? allora resta in fondo
            registro.string = righe.joined(separator: "\n")
            if giu { registro.scrollToEndOfDocument(nil) }
        }
        guard finestra.isVisible, !finestra.isMiniaturized else { return }
        if adesso() - tIpMac > 10 || ipMac.isEmpty { ipMac = indirizziMac(); tIpMac = adesso() }
        stato.textStorage?.setAttributedString(scheda(sv.fotoGUI()))
    }

    private func scheda(_ f: Servizio.Foto) -> NSAttributedString {
        let t = NSMutableAttributedString()
        let fnt = NSFont.monospacedSystemFont(ofSize: 11.5, weight: .regular)
        let grassetto = NSFont.monospacedSystemFont(ofSize: 11.5, weight: .bold)
        func s(_ x: String, _ c: NSColor = .labelColor, _ b: Bool = false) {
            t.append(NSAttributedString(string: x, attributes: [.font: b ? grassetto : fnt, .foregroundColor: c]))
        }
        func pallino(_ ok: Bool) { s("● ", ok ? .systemGreen : .systemRed) }
        func titolo(_ x: String) { s("\n" + x + "\n", .secondaryLabelColor, true) }
        let imp = sv.imp

        titolo("COLLEGAMENTI")
        pallino(!f.collegatoDa.isEmpty)
        s("Amiga        "); s(f.collegatoDa.isEmpty ? "non collegato (aspetto il rack)" : f.collegatoDa, .labelColor, true); s("\n")
        pallino(f.agsAcceso)
        s("AudioGridder "); s(f.agsAcceso ? "acceso" + (f.agsVersione.isEmpty ? "" : " (versione \(f.agsVersione))") : "SPENTO: avvia AudioGridderServer",
                              f.agsAcceso ? .labelColor : .systemRed, true)
        s("  su \(imp.server)\n")
        s("  Mac        " + (ipMac.isEmpty ? "nessuna rete" : ipMac.joined(separator: "   ")) + "\n")
        s("  Porte      regia \(imp.portaRegia) TCP + note UDP \(imp.portaRegia) · finestra \(imp.portaFinestra) · suono da \(imp.baseSuono)\n",
          .secondaryLabelColor)

        titolo("FINESTRA DEL PLUGIN SULL'AMIGA")
        if let (n, nome, mandate, kb, saltate, sorg) = sv.fotoFinestra() {
            s("  ● ", .systemGreen); s("slot \(n): \(nome)", .labelColor, true)
            s("  ·  \(mandate) immagini, \(kb) KB, saltate \(saltate)" + (sorg == "mac" ? "" : "  (immagini di AudioGridder)") + "\n")
        } else { s("  chiusa (si apre col tasto GUI del rack)\n", .secondaryLabelColor) }
        let reg = CGPreflightScreenCaptureAccess(), acc = AXIsProcessTrusted()
        s("  Permessi del Mac: "); pallino(reg); s("Registrazione schermo  ", reg ? .labelColor : .systemOrange)
        pallino(acc); s("Accessibilita'\n", acc ? .labelColor : .systemOrange)
        if !reg || !acc {
            s("  (Impostazioni di Sistema → Privacy e sicurezza: senza permessi la finestra va lo stesso, ma col puntatore e i clic via AudioGridder)\n",
              .secondaryLabelColor)
        }

        titolo("SLOT")
        if f.slot.isEmpty { s("  nessuno strumento caricato\n", .secondaryLabelColor) }
        for x in f.slot {
            let (st, col): (String, NSColor) = x.stato == 2 ? ("pronto", .systemGreen) : x.stato == 1 ? ("carico…", .systemOrange) : ("errore", .systemRed)
            s(String(format: "  %2d ", x.n)); s("● ", col)
            let nome = x.nome + (x.marca.isEmpty ? "" : "  (\(x.marca))")
            s(nome.padding(toLength: 40, withPad: " ", startingAt: 0), .labelColor, true)
            s(" MIDI \(x.midi == 0 ? "tutti" : String(x.midi))  " + (x.arne == 0 ? "AHI" : "Arne \(x.arne)") + "  vol \(x.volume)%" + (x.muto != 0 ? "  MUTO" : "") + "  ")
            s(st, col)
            if x.latenza > 0 {
                let ms = Int(Double(x.latenza) / f.freq * 1000)
                s("  latenza \(ms) ms", ms > 50 ? .systemOrange : .secondaryLabelColor)
            }
            if x.stato != 2 && !x.msg.isEmpty { s("  " + x.msg, col) }
            s("\n")
        }

        titolo("SUONO VERSO L'AMIGA")
        s("  Uscita " + (f.ahi ? "AHI" : "Arne") + String(format: " %.0f Hz · riserva %d blocchi · blocco medio %.2f ms, max %.1f ms",
                                                          f.freq, f.obiettivo, f.renderMedio, f.renderMax) + (f.auto ? " · riserva automatica" : "") + "\n")
        if f.canali.isEmpty { s("  nessun canale aperto\n", .secondaryLabelColor) }
        for c in f.canali {
            let vol = 100 * c.picco / 32767
            let barra = String(repeating: "▮", count: min(20, vol / 5)) + String(repeating: "▯", count: 20 - min(20, vol / 5))
            s("  " + (c.numero == 0 ? "AHI   " : String(format: "Arne %-2d", c.numero)))
            s(String(format: "  coda %2d  buchi %-5d ", c.coda, c.buchi), c.buchi > 0 ? .systemOrange : .labelColor)
            s(barra, vol > 95 ? .systemRed : .systemGreen); s(String(format: " %3d%%", vol))
            s(c.limitati > 0 ? "  limitatore \(c.limitati)\n" : "\n", .systemOrange)
        }
        let kb = f.canali.count * (f.ahi ? Int(f.freq) * 4 / 1024 : 188)
        s("  Rete audio ~\(kb) KB/s · note ricevute \(f.note)\n", .secondaryLabelColor)

        let attive = f.righe.enumerated().filter { $0.element.zitto == 0 }
        if !attive.isEmpty {
            titolo("MIXER")
            for (i, r) in attive {
                s(String(format: "  riga %d: ingresso %d → uscita %d  vol %d%%", i + 1, r.ingresso, r.uscita, r.volume) + (r.muto != 0 ? "  MUTO" : "") + "\n")
            }
        }

        titolo("REGISTRAZIONE")
        if f.registra { s("  ● REC ", .systemRed, true); s(String(format: "%d:%02d\n", f.secondiReg / 60, f.secondiReg % 60)) }
        else { s("  ferma · i file vanno in \(cartellaMac)\n", .secondaryLabelColor) }
        return t
    }
}
