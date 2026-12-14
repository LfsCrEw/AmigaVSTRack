#!/bin/sh
# crea_app.sh - costruisce "Amiga VST Bridge.app" Universal 2 (ARM + Intel) - SkIzZoLFs / LfsCrew
set -e
cd "$(dirname "$0")"
# 09/12/2026: MAI rifare l'app mentre il Bridge e' acceso. Cancellare e rifirmare l'app di un programma in funzione
# su macOS 15 gli toglie la rete di casa (permesso "Rete locale"): il Bridge restava acceso ma sordo, tutto zitto
# (00:39:53 e 00:57:44 del 09/12, subito dopo due compilazioni). Si compila, ma l'app si cambia solo a Bridge spento.
if pgrep -f "Amiga VST Bridge.app/Contents/MacOS/AmigaVSTBridge" >/dev/null && [ "$FORZA" != "1" ]; then
    for a in arm64 x86_64; do swift build -c release --triple $a-apple-macosx12.3 --scratch-path .build/app-$a; done
    echo "BRIDGE ACCESO: compilato, ma l'app NON e' stata cambiata. Chiudi il Bridge e rilancia crea_app.sh."
    exit 2
fi
for a in arm64 x86_64; do swift build -c release --triple $a-apple-macosx12.3 --scratch-path .build/app-$a; done
APP="Amiga VST Bridge.app"
rm -rf "$APP"; mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
lipo -create .build/app-arm64/release/AmigaVSTBridge .build/app-x86_64/release/AmigaVSTBridge -output "$APP/Contents/MacOS/AmigaVSTBridge"
V=$(grep -o 'VERSIONE = "[^"]*"' Sources/AmigaVSTBridge/Servizio.swift | cut -d'"' -f2)
cat > "$APP/Contents/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Amiga VST Bridge</string>
<key>CFBundleDisplayName</key><string>Amiga VST Bridge</string>
<key>CFBundleIdentifier</key><string>it.lfscrew.amigavstbridge</string>
<key>CFBundleExecutable</key><string>AmigaVSTBridge</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$V</string>
<key>CFBundleVersion</key><string>$V</string>
<key>LSMinimumSystemVersion</key><string>12.3</string>
<key>NSHighResolutionCapable</key><true/>
<key>NSLocalNetworkUsageDescription</key><string>Il Bridge parla con Amiga VST Rack sulla rete di casa.</string>
<key>NSHumanReadableCopyright</key><string>SkIzZoLFs / LfsCrew</string>
</dict></plist>
PL
[ -f Icona.icns ] && cp Icona.icns "$APP/Contents/Resources/" && /usr/libexec/PlistBuddy -c "Add :CFBundleIconFile string Icona" "$APP/Contents/Info.plist"
# Firma "ad-hoc" (senza certificato) MA con un'identita' fissa: macOS riconosce l'app dal suo nome
# (it.lfscrew.amigavstbridge) e non dall'impronta del file, cosi' i permessi Registrazione schermo e Accessibilita'
# restano dati anche dopo una nuova versione. (Con la sola firma ad-hoc ogni versione era un'app "nuova": 09/12/2026)
codesign --force --sign - -r='designated => identifier "it.lfscrew.amigavstbridge"' "$APP"
lipo -info "$APP/Contents/MacOS/AmigaVSTBridge"
