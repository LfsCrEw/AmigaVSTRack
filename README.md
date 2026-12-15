<p align="center"><img src="docs/icons/rack.png" width="200" alt="Amiga VST Rack icon"></p>

# Amiga VST Rack

Play the VST3 and Audio Unit plugins of your Mac from your **Amiga** — best on a **Vampire V4** (Arne channels), also through **AHI** on any 68020+ Amiga with RTG.
The plugins live on the Mac; you load, play and tweak them from a 19" rack window on the Amiga,
and their sound comes back over the network to the Amiga (Arne channels on a Vampire V4, or AHI), together with your Amiga software
(OctaMED SoundStudio included, no MIDI cable needed).

*You make music on the Amiga. The Mac just does the heavy lifting.*

By **SkIzZoLFs / LfsCrew** — beta, version **0.21** (Amiga) / **1.0v** (Mac Bridge).

> **AudioGridderServer is required.** The Bridge does not host the plugins itself: it asks
> [AudioGridder](https://github.com/apohl79/audiogridder) Server (free, by other authors, **not included**) to load and
> run them. Install it on the Mac and start it before the Bridge. Tested with AudioGridderServer 1.2.0 on Apple Silicon.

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
| *REC: everything the rack plays, to 24‑bit WAV/AIFF on the Mac or the Amiga.* | *Preferences: Bridge address, MIDI, OctaMED without cable, audio reserve, output.* |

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
 Amiga (Vampire V4)                                   Mac
 ┌──────────────┐   commands (TCP 9003)     ┌──────────────────┐   AudioGridder    ┌───────────────────┐
 │ VSTRack      │ ────────────────────────▶ │ Amiga VST Bridge │ ◀───────────────▶ │ AudioGridderServer│
 │ RackA1 x N   │ ◀── sound, UDP 9100+ch ── │ (Swift app)      │     protocol      │  (VST3 / AU)      │
 │ RackFinestra │ ◀── plugin window (TCP) ─ │                  │                   └───────────────────┘
 │ VSTKeys      │ ── mouse / keys ────────▶ │                  │
 └──────────────┘                           └──────────────────┘
```

- **VSTRack** – the rack: 16 slots, MIDI channel / Arne channel / volume / MUTE per slot, MIXER (8 faders),
  FX (4 rows × 3 effects with delay compensation), REC (24‑bit WAV/AIFF), projects with the full plugin state.
- **RackA1** – one per Arne channel: asks the Mac for sound and plays it on Arne (16‑bit stereo).
  **RackAHI** – the same through AHI, for Amigas without Arne.
- **RackFinestra** – the plugin's own window on the Amiga, used with the Amiga mouse, wheel and keyboard
  (LZ4 + XOR delta, whole‑frame drawing).
- **VSTKeys** – on‑screen keyboard.
- **Amiga VST Bridge** – macOS app (Universal 2, macOS 12.3+): talks to AudioGridderServer, mixes, compensates
  latency, captures the plugin windows (ScreenCaptureKit) and keeps the V4 network under its ~600 KB/s limit.

## Repository

| Folder | What |
|---|---|
| `amiga/` | Amiga sources (C for vbcc, a little vasm) and `build.sh` |
| `mac/bridge-swift/` | The Mac Bridge (Swift Package + `crea_app.sh` that builds the .app) |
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

Never rebuild the app while the Bridge is running (macOS takes the local‑network permission away from the running
copy and it goes deaf).

## Requirements

- Amiga: 68020 or better, AmigaOS 3.x (also tested on 3.9), RTG graphics (cybergraphics.library: CyberGraphX or
  P96), bsdsocket TCP/IP (tested: Miami); sound on a Vampire V4 (Arne, recommended and tested) or through AHI on any
  Amiga (less tested); camd.library for MIDI from keyboards and other programs.
- Mac: macOS 12.3 or newer on the same wired network, AudioGridderServer, Screen Recording and Accessibility
  permissions for the Bridge.

## Licence

GPL v3 — see [LICENSE](LICENSE). AudioGridder is a separate program by its own authors and is not part of this
repository. VST is a trademark of Steinberg Media Technologies GmbH; Audio Unit and macOS are trademarks of Apple Inc.

---

## Italiano

Suona i plugin VST3 e Audio Unit del Mac dal tuo **Amiga**: al meglio con **Vampire V4** (canali Arne), ma anche con **AHI** su qualunque Amiga 68020+ con scheda grafica RTG. I plugin stanno sul Mac; dall'Amiga li carichi,
li suoni e li regoli in una finestra a forma di rack, e il suono torna in rete all'Amiga (canali Arne sulla V4, oppure AHI), insieme
ai tuoi programmi Amiga (OctaMED SoundStudio compreso, senza cavo MIDI).

**Serve AudioGridderServer** (gratuito, di altri autori, non incluso): è lui che ospita i plugin. Va installato sul
Mac e acceso prima del Bridge.

Le cartelle: `amiga/` sorgenti Amiga, `mac/bridge-swift/` il Bridge per Mac, `mac/bridge-python/` il primo Bridge
(storia), `prove/` i programmi di misura delle prime fasi, `readme/` il readme completo in inglese e italiano.
I pacchetti pronti sono nelle *Releases*. Licenza GPL v3.

Di **SkIzZoLFs / LfsCrew**.
