// main.swift - Amiga VST Rack, Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
import Foundation
import Darwin
import AppKit

signal(SIGPIPE, SIG_IGN)
var _segnali: [DispatchSourceSignal] = []
// il Mac non deve "addormentare" il Bridge (App Nap) quando si lavora con altri programmi: e' audio dal vivo
let _attivita = ProcessInfo.processInfo.beginActivity(options: [.userInitiated, .latencyCritical, .idleSystemSleepDisabled],
                                                      reason: "Amiga VST Bridge: audio dal vivo verso l'Amiga")
Tasti.prepara()                                     // tastiera del Mac: dal filo principale, prima dei fili
let servizio = Servizio(Impostazioni.daArgomenti())
servizio.avvia()
for s in [SIGINT, SIGTERM] {
    signal(s, SIG_IGN)
    let src = DispatchSource.makeSignalSource(signal: s, queue: .main)
    src.setEventHandler { log("Bridge: chiudo"); servizio.chiudi(); exit(0) }
    src.resume()
    _segnali.append(src)
}
signal(SIGHUP, SIG_IGN)
let _hup = DispatchSource.makeSignalSource(signal: SIGHUP, queue: .main)
_hup.setEventHandler { riavviaOra(servizio) }
_hup.resume()
if CommandLine.arguments.contains("--senza-finestra") {
    dispatchMain()                                  // solo Terminale, come il vecchio Bridge in Python
} else {
    let app = NSApplication.shared
    let fin = Finestrella(servizio)
    app.delegate = fin
    app.setActivationPolicy(.regular)
    app.run()
}
