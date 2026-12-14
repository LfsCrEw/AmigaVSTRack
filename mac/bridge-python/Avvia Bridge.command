#!/bin/bash
# Amiga VST Rack - avvia il Bridge sul Mac (doppio clic). SkIzZoLFs / LfsCrew
# Prima apri AudioGridderServer. Questa finestra deve restare aperta: chiuderla ferma il Bridge.
cd "$(dirname "$0")/Fase_A2/Mac" || exit 1
pkill -f "servizio.py" 2>/dev/null && sleep 1          # un Bridge vecchio ancora acceso: si ferma
echo "Amiga VST Rack - Bridge acceso. Ora accendi VSTRack sull'Amiga."
echo "Per fermarlo: chiudi questa finestra (i plugin si scaricano)."
echo
# caffeinate: il Mac non si addormenta mentre il Bridge lavora
exec caffeinate -i /Library/Frameworks/Python.framework/Versions/3.13/bin/python3 -u servizio.py
