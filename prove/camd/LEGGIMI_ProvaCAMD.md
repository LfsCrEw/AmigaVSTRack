# Prova OctaMED → CAMD → Mac (05/12/2026)

Scopo: capire se OctaMED SoundStudio 1.03 manda davvero le note a una porta CAMD.
Usiamo il driver `udp` di amiditools (GPL-3) SOLO come strumento di prova: non entra nel Rack.

## Già fatto
- Driver in `DEVS:Midi/udp` e `DEVS:Midi/echo` (si tolgono con amigent: install_undo "amiditools-udp-prova").
- Strumenti in `Dati:Coding/AmigaVSTRack/ProvaCAMD` (midi-info, midi-send, midi-recv, midi-perf, midi-echo, midi-expunge).
- Provato con midi-send: note, CC e pitch bend arrivano sul Mac. 0 messaggi persi.

## Sul Mac
    python3 AmigaVSTRack/ProvaCAMD/Mac/ascolta_camd.py
Stampa ogni nota che arriva dalla porta `udp.out.0`.

## In OctaMED
1. Nelle impostazioni MIDI scegliere CAMD e come uscita `udp.out.0`.
2. Uno strumento con canale MIDI (es. 1) e qualche nota in una traccia.
3. Play: le note devono comparire nella finestra del Mac.

Se OctaMED non offre CAMD o la porta non compare: è proprio la risposta che cercavamo.

## Sorgenti compilati
`amiditools-amiga/` è una copia di `@Sorgenti/amiditools-master/amiga` + cartella `compat/` per l'NDK 3.2.
Comando: vedi Scoperte-Amiga/compilazione.md (vbcc + NDK 3.2).
