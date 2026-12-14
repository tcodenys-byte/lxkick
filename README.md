# lxkick

**by byte**

lxkick is a kick drum instrument plugin (VST3, Windows) built from the open
source firmware of the LXR-02 drum machine. It contains exactly two parts of
that firmware:

- the **kick voice** (drum voice 1) with all of its sound parameters, its LFO
  and velocity modulation;
- **one step sequencer lane** for it: 4 bars of 16 steps with per-step
  velocity, probability, note, flams, micro timing and two parameter locks,
  plus shuffle.

None of the other drums, the FX bus or the rest of the machine are included.

> lxkick is not affiliated with, approved by or endorsed by Erica Synths.
> "LXR" and "LXR-02" are used only to say where the code comes from.

![lxkick, cream theme](docs/lxkick.png)
![lxkick, dark theme](docs/lxkick-dark.png)

Two colour schemes: cream, and dark brushed gunmetal with purple. Switch with
**DARK / LIGHT** in the header; the choice is remembered
(`Documents\lxkick\settings.txt`).

## Install

1. Download `lxkick-windows-x64-vst3.zip` from the
   [Releases](https://github.com/tcodenys-byte/lxkick/releases) page, or from
   the latest run of the **build** workflow under *Actions*.
2. Unzip it and copy the `lxkick.vst3` folder to
   `C:\Program Files\Common Files\VST3\`.
3. Rescan plugins in your DAW. lxkick appears as an instrument by **byte**.

## Using it

**Presets.** The bar at the top shows the current preset; `*` means it was
changed since it was loaded or saved.

- **< >** step through the 12 factory kicks and then your own presets: every
  `.lxkick` and `.SND` file in `Documents\lxkick\Presets`, sub folders
  included. If you LOAD a file from another folder, that folder's files join
  the list too, so **< >** moves to its neighbours.
- **SAVE** stores the current sound as a `.lxkick` file, **LOAD** opens one
  (clicking the name does the same). Your presets live in
  `Documents\lxkick\Presets` and show up in the **< >** list.
- **LXR-02 kits:** LOAD also opens LXR-02 kit files (`*.SND`) and takes their
  kick channel. Copy `.SND` files into the presets folder and they appear in
  the **< >** list under their kit name. Only the kick (voice 1) is used: an LFO
  or velocity routing that points at another drum is switched off. To make
  `.lxkick` files from many kits at once, run
  `python tools/lxr_snd_to_lxkick.py OUTPUT_FOLDER *.SND`.
- A preset holds the sound (all 35 parameters). The sequencer pattern belongs
  to the project, so browsing presets keeps your groove.

**Sound.** The eight panels are the eight menu pages the LXR has for its kick:
OSC, AMP EG, PITCH / VELO, FM, TRANSIENT, FILTER, LFO and MIX, with the same
parameters and value ranges. The defaults are the LXR init kit, except that
velocity → volume is on.

- Drag a knob up or down (hold **Shift** for fine steps), use the mouse wheel,
  or double-click to reset it.
- **V.Dest / V.Amt** route step or MIDI velocity to any parameter; **LFO Dest**
  routes the LFO. Both modulate around the knob value, as on the LXR.
- **RANDOM** (header) rolls new settings in ranges that still give a kick (low
  pitch, mostly sine, sensible decay and pitch sweep, sometimes FM, a
  transient, filter colour, LFO or bit reduction). Volume, Pan and Vel>Vol are
  kept. Each click is one undo step per knob in most DAWs.

**Sequencer.** The lane follows your DAW's transport and tempo: press play and
it runs from the song position.

- **Click** a pad to switch the step on or off. **Right-click** selects it
  without switching it. The selected step has an orange outline and is shown
  in the step editor at the bottom.
- **BAR 1–4** show the four pages of 16 steps; **Length** sets the track length
  (1–64 steps).
- The small orange bar under a pad is the play position.
- Pad colour (cream / dark theme): blue / purple = normal step,
  rose / pink purple = step with parameter locks, olive / grey lavender = step
  with probability below 100 %. The fill height is the velocity.
- Step editor: **Velocity**, **Prob** (probability), **Note** (C4 = no
  transpose), **Flam** (x2–x8 inside the step), **Shift** (−7…+7 micro timing),
  and two **locks**: pick a parameter and a value that applies while that step
  plays.
- **EUCLID Hits / Rotate** spread a number of hits as evenly as possible over
  the track length (Euclidean rhythm, e.g. 3 of 8 = tresillo, 5 of 16) and
  rotate the result. Turning either knob rewrites the on/off state of the
  steps inside the track length; velocity, probability, flams and locks stay
  on their steps.
- **Random** writes a new 4-bar groove: likely on the beat, less likely in
  between, with varied velocity and the odd probability, flam or shift step.
  **4 on floor** and **Clear** reset the lane.
- **Shuffle** delays every second 16th as on the LXR. **Seq** switches the
  lane off so only MIDI plays.

**MIDI.** Any note triggers the kick with its velocity. With **Note>Pitch** on,
the note transposes the kick relative to C4 the way the LXR does; off, every
note plays at the tuned pitch.

The pattern is saved with your project.

## How it differs from the hardware

- The engine renders in blocks of the same length *in time* as the LXR
  (64 samples at its 44 140 Hz codec rate), so envelopes, LFOs and pitch match
  the hardware at any sample rate. Hits are sample accurate instead of falling
  on 1.45 ms block boundaries.
- Filter cutoff, transient samples and the sample rate reducer are scaled to
  the host rate. At full sample rate the reducer is off.
- Float → integer conversions behave as on the Cortex-M7 (saturating), which
  matters for the sound of FM.
- Parameter locks of shifted notes come from the step that plays (the firmware
  takes them from the current step).
- User samples from the SD card are not available as oscillator waveforms.

## Building

You need CMake 3.15+, and either MinGW-w64 (cross compiling from Linux) or
MinGW on Windows. Clone with submodules:

```sh
git clone --recursive https://github.com/tcodenys-byte/lxkick.git
cd lxkick
```

Cross compile the Windows plugin on Linux (Ubuntu:
`sudo apt install g++-mingw-w64-x86-64-posix cmake`):

```sh
cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
# -> build-win/bin/lxkick.vst3
```

Offline engine test (renders WAV files and checks pitch, length, timing):

```sh
mkdir -p build-test && cd build-test
gcc -std=c11 -O2 -I../engine -I../engine/lxr ../tests/render_test.c ../engine/*.c ../engine/lxr/*.c -lm -o lxkick_render_test
./lxkick_render_test
```

Every push builds the plugin with GitHub Actions; pushing a tag `v*` attaches
the zip to a release.

## Source layout

| Folder | Contents |
|---|---|
| `engine/lxr/` | LXR firmware DSP files (oscillator, envelopes, filter, transient, distortion, LFO, drum voice) ported to run on a computer |
| `engine/` | kick engine (parameter handling and modulation from the firmware), sequencer lane, parameter table |
| `plugin/` | VST3 plugin and editor (DPF) |
| `tests/` | offline engine tests |
| `dpf/` | DISTRHO Plugin Framework (submodule) |

## Licence

GPL-3.0-only, like the LXR firmware it is based on. See [LICENSE](LICENSE) and
[NOTICE.md](NOTICE.md) for the upstream copyright, the additional terms and the
list of changes.

Copyright (C) 2026 byte. Based on the LXR firmware, Copyright (C) 2012-2026
Erica Synths.
