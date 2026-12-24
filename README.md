<p align="center"><img src="docs/icons/rack.png" width="200" alt="Amiga VST Rack icon"></p>

# Amiga VST Rack

Play the plugins of your Mac (VST3, Audio Unit) or Windows PC (VST3) from your **Amiga** — best on a **Vampire V4** (Arne channels), also through **AHI** on any 68020+ Amiga with RTG.
The plugins live on the Mac or PC; you load, play and tweak them from a 19" rack window on the Amiga,
and their sound comes back over the network to the Amiga (Arne channels on a Vampire V4, or AHI), together with your Amiga software
(OctaMED SoundStudio included, no MIDI cable needed).

*You make music on the Amiga. The other computer just does the heavy lifting.*

By **SkIzZoLFs / LfsCrew** — beta. Released archives: **0.25** (Amiga) / **1.0z** (Mac Bridge) / **1.0yW6** (Windows Bridge, test version).
Sources in this repository: **0.27** (Amiga) / Mac Bridge of 24.12.2026 / **1.0yW8** (Windows Bridge), in beta testing: the archives come with the next release.

> **AudioGridderServer is required.** The Bridge does not host the plugins itself: it asks
> [AudioGridder](https://audiogridder.com) Server (free, by other authors, **not included**) to load and
> run them. Install it on the Mac or PC and start it before the Bridge. Tested with AudioGridderServer 1.2.0 on Apple
> Silicon and on Windows 11 ARM.

## New in 0.27 (sources, in beta testing)

- **CPU meter**: the real Amiga CPU load (percentage and LED) in the rack header; Amiga stalls, with the likely culprit, in the Bridge log.
- **Lighter plugin windows** (RackFinestra 0.11 + Mac Bridge): pictures travel in 8 or 16 bit with their own palette, so opening
  a plugin and changing a preset is several times faster. `RackFinestra COLORI=8|16|24` forces the quality.
- **OctaMED clock without a cable**, volume in steps of 1 (Shift = 5), MIDI / ARNE / VOL typed by clicking the number.
- **Lighter GUI** everywhere (rack, MIXER, FX, REC, VSTKeys 0.3): a click redraws only what changes.
- **Fewer packets** when channels are silent (RackA1 0.10); the audio reserve goes back down by itself after a dropout
  (Mac Bridge and Windows Bridge 1.0yW8).

## New in 0.25

- **Windows Bridge** (test version): x64, ARM64 and x86. See [Windows](#windows-test-version).
- **Tempo to the plugins**: BPM on the rack panel; arpeggiators, delays and loops follow your song.
- **MIDI clock through camd.library**: tempo, start, stop and song position from another Amiga program. The panel shows who
  is in control: INTERNO (the rack) or ESTERNO (the clock).
- **Fewer dropouts** when the Amiga or the network is busy: the Bridge keeps sending while late requests are on their way.
- **Lighter**: faster drawing, much less CPU when the rack is idle.

![Amiga VST Rack 0.25](docs/screenshots/rack_0.25.jpg)
*The rack 0.25 with Pigments, SampleTank 4 and Minimonsta2 on the Mac. CLOCK is on and the tempo (125 BPM) comes from another
Amiga program: ESTERNO, bottom right.*

## What it looks like

![The whole rack on its own screen](docs/screenshots/esempio1.jpg)
*The rack with four plugins loaded (Mini V3, Battery 4, Cymatics Quake, SampleTank 4), the FX rows, REC, the 8‑fader
MIXER and the VSTKeys keyboard — all on the Amiga.*

| | |
|---|---|
| ![Mini V3 on the Amiga](docs/screenshots/vst1.jpg) | ![Battery 4 on the Amiga](docs/screenshots/vst2.jpg) |
| *Arturia Mini V3: the plugin's own window, played with the Amiga mouse.* | *Native Instruments Battery 4 on the Amiga.* |
| ![Choosing a plugin](docs/screenshots/plugs_windows.jpg) | ![Empty rack](docs/screenshots/esempio2.jpg) |
| *Choosing a plugin: every instrument on the Mac, grouped by format and maker, with search.* | *A fresh rack, ready to load.* |
| ![MIXER](docs/screenshots/mixer.jpg) | ![FX](docs/screenshots/EFX.jpg) |
| *MIXER: one fader per rack slot, steps of 5 or any value.* | *FX: 4 rows, up to 3 effects each, with delay compensation.* |
| ![REC](docs/screenshots/REC.jpg) | ![Preferences](docs/screenshots/Preference.jpg) |
| *REC: everything the rack plays, to 24‑bit WAV/AIFF on the Mac or the Amiga.* | *Preferences 0.25: Bridge address, MIDI, OctaMED without cable, BPM and plugin tempo, audio reserve, output.* |

![AHI output](docs/screenshots/pref_AHI.jpg)
*Output through AHI, for Amigas without Arne: any AHI mode, any frequency.*

### Icons

<p>
<img src="docs/icons/rack.png" width="140" alt="VSTRack">
<img src="docs/icons/vstkeys.png" width="140" alt="VSTKeys">
<img src="docs/icons/drawer.png" width="140" alt="Drawer">
<img src="docs/icons/readme.png" width="140" alt="Readme">
<img src="docs/icons/readme-vst.png" width="140" alt="Readme VST">
</p>

*Original artwork of the program icons (PNG), by SkIzZoLFs / LfsCrew.*

## How it works

```
 Amiga (Vampire V4)                                   Mac or Windows PC
 ┌──────────────┐   commands (TCP 9003)     ┌──────────────────┐   AudioGridder    ┌───────────────────┐
 │ VSTRack      │ ────────────────────────▶ │ Amiga VST Bridge │ ◀───────────────▶ │ AudioGridderServer│
 │ RackA1 x N   │ ◀── sound, UDP 9100+ch ── │ (Mac / Windows)  │     protocol      │  (VST3 / AU*)     │
 │ RackFinestra │ ◀── plugin window (TCP) ─ │                  │                   └───────────────────┘
 │ VSTKeys      │ ── mouse / keys ────────▶ │                  │
 └──────────────┘                           └──────────────────┘
```

*AU: Mac only.*

- **VSTRack** – the rack: 8 instrument slots, MIDI channel / Arne channel / volume / MUTE per slot, BPM, MIXER (8 faders),
  FX (4 rows × 3 effects with delay compensation), REC (24‑bit WAV/AIFF), projects with the full plugin state.
- **RackA1** – one per Arne channel: asks the Bridge for sound and plays it on Arne (16‑bit stereo).
  **RackAHI** – the same through AHI, for Amigas without Arne.
- **RackFinestra** – the plugin's own window on the Amiga, used with the Amiga mouse, wheel and keyboard
  (LZ4 + XOR delta, whole‑frame drawing).
- **VSTKeys** – on‑screen keyboard.
- **Amiga VST Bridge for Mac** – macOS app (Universal 2, macOS 12.3+): talks to AudioGridderServer, mixes, compensates
  latency, captures the plugin windows (ScreenCaptureKit) and keeps the V4 network under its ~600 KB/s limit.
- **Amiga VST Bridge for Windows** – the same job in C++/Win32, same protocol: nothing changes on the Amiga.

## Repository

| Folder | What |
|---|---|
| `amiga/` | Amiga sources (C for vbcc, a little vasm) and `build.sh` |
| `mac/bridge-swift/` | The Mac Bridge (Swift Package + `crea_app.sh` that builds the .app) |
| `windows/` | The Windows Bridge (C++17, Win32) with its tests and `compila.sh` |
| `mac/bridge-python/` | The first Bridge, in Python (history; replaced by the Swift one) |
| `prove/` | Measuring and test programs of the first phases (network bandwidth, drawing, LZ4, CAMD, serial MIDI) |
| `readme/` | The Aminet‑style readme (English + Italian) |
| `docs/` | Screenshots and the program icons (PNG) |

Ready‑to‑use packages are in the [Releases](../../releases).

## Building

**Amiga** (cross‑compile with vbcc + vasm):

```bash
NDK=/path/NDK_3.2 CAMD=/path/camd-dev/camd ./amiga/build.sh
```

See `amiga/compat/README.txt` for the two third‑party headers you must add.

**Mac**:

```bash
./mac/bridge-swift/crea_app.sh
```

**Windows** (cross‑compile with [llvm‑mingw](https://github.com/mstorsjo/llvm-mingw); builds x86, x64 and ARM64):

```bash
./windows/compila.sh /path/llvm-mingw
```

On the Mac, never rebuild the app while the Bridge is running (macOS takes the local‑network permission away from the running
copy and it goes deaf).

## Requirements

- Amiga: 68020 or better, AmigaOS 3.x (also tested on 3.9), RTG graphics (cybergraphics.library: CyberGraphX or
  P96), bsdsocket TCP/IP (tested: Miami); sound on a Vampire V4 (Arne, recommended and tested) or through AHI on any
  Amiga (less tested); camd.library for MIDI from keyboards and other programs.
- Mac: macOS 12.3 or newer on the same wired network, AudioGridderServer, Screen Recording and Accessibility
  permissions for the Bridge.
- Or a Windows PC on the same network: see below.

## Windows (test version)

- `AmigaVSTBridge_x64.exe` is the right one for almost every PC (made for Windows 7 or newer), `ARM64` is for Windows 11 on
  ARM, `x86` for 32‑bit Windows.
- **What was tested:** ARM64 on Windows 11 with a real Amiga and a real plugin. x64 and x86 are built from the same sources
  but were tested **only in simulation (Wine)**, never on a real Windows PC. Reports are welcome in the
  [Issues](../../issues).
- AudioGridderServer for Windows is 64‑bit only and loads 64‑bit plugins only: with the x86 Bridge the plugins must run on a
  second, 64‑bit PC.
- Start AudioGridderServer normally, **not as administrator**, or the plugin window cannot be shown on the Amiga.
- The files are not signed: Windows may warn about an unknown publisher.

## Licence

Free software under the **GNU General Public License version 3** (see [LICENSE](LICENSE)). You can use, change and
share it. If you use this code, **you must credit the author**: keep the line *"Based on Amiga VST Rack by SkIzZoLFs /
LfsCrew"* in the documentation and in the About window (see [NOTICE](NOTICE)). AudioGridder is a separate program by its
own authors and is not part of this repository. VST is a trademark of Steinberg Media Technologies GmbH; Audio Unit and macOS are trademarks of Apple Inc.
Windows is a trademark of Microsoft Corporation.

---

## Italiano

Suona i plugin del Mac (VST3, Audio Unit) o di un PC Windows (VST3) dal tuo **Amiga**: al meglio con **Vampire V4** (canali Arne), ma anche con **AHI** su qualunque Amiga 68020+ con scheda grafica RTG. I plugin stanno sul Mac o sul PC; dall'Amiga li carichi,
li suoni e li regoli in una finestra a forma di rack, e il suono torna in rete all'Amiga (canali Arne sulla V4, oppure AHI), insieme
ai tuoi programmi Amiga (OctaMED SoundStudio compreso, senza cavo MIDI).

**Serve AudioGridderServer** (gratuito, di altri autori, non incluso): è lui che ospita i plugin. Va installato sul
Mac o sul PC e acceso prima del Bridge.

**Novità della 0.27 (sorgenti, in prova dai beta tester):** misuratore della CPU dell'Amiga nella testata del rack; finestre
dei plugin più leggere (8 o 16 bit con la loro tavolozza: aprire un plugin e cambiare preset è molte volte più veloce); clock di
OctaMED senza cavo; volume di 1 in 1; GUI leggera in tutte le finestre; meno pacchetti di rete quando i canali tacciono; la
riserva audio torna giù da sola dopo un buco. Gli archivi arrivano con la prossima release.

**Novità della 0.25:** Bridge anche per Windows (versione di prova); tempo ai plugin, con il BPM sul pannello del rack; clock
MIDI dagli altri programmi Amiga con camd.library, con la scritta INTERNO / ESTERNO che dice chi comanda; meno buchi quando
l'Amiga o la rete sono occupate; rack più leggero.

**Windows:** x64 va bene per quasi tutti i PC, ARM64 per Windows 11 su ARM, x86 per Windows a 32 bit. Solo ARM64 è stato
provato con un Amiga vero; x64 e x86 **solo in simulazione (Wine)**, mai su un PC Windows vero: fateci sapere nelle
[Issues](../../issues). AudioGridderServer va avviato normalmente, **non da amministratore**, e carica solo plugin a 64 bit.

Le cartelle: `amiga/` sorgenti Amiga, `mac/bridge-swift/` il Bridge per Mac, `windows/` il Bridge per Windows, `mac/bridge-python/` il primo Bridge
(storia), `prove/` i programmi di misura delle prime fasi, `readme/` il readme completo in inglese e italiano.
I pacchetti pronti sono nelle *Releases*.

Software libero con licenza **GNU GPL versione 3** (vedi [LICENSE](LICENSE)): puoi usarlo, cambiarlo e condividerlo.
Se usi questo codice **devi citare l'autore**: tieni la riga *"Based on Amiga VST Rack by SkIzZoLFs / LfsCrew"* nella
documentazione e nella finestra Informazioni (vedi [NOTICE](NOTICE)).

Di **SkIzZoLFs / LfsCrew**.
