# LumiViz

**English** · [Deutsch](README.de.md)

**Audio visualizer and loop studio for Windows — Qt 6 / OpenGL, C++20.**

LumiViz plays music and renders images to it: classic visualizations
(equalizer, oscilloscope, superscope, waveform, pulsing) and a node-based
multi-effect host that imports and reproduces **AVS** and **MilkDrop** presets.
It also has shader nodes for **Shadertoy** GLSL and the
**Interactive Shader Format (ISF)**, a **Composer** that arranges visuals and
songs over time, a **karaoke layer** that puts the lyrics on top of any
image, and a **loop studio** with instruments that compute their sound from a
physical model. The interface is available in German and English.

> **Status:** in active development, a one-developer project. Ready-made binaries
> for Windows x64 are under [Releases](../../releases); if you want to build it
> yourself, see [BUILDING.md](BUILDING.md) (in German).

---

## What it looks like

**AVS presets**, rendered in LumiViz:

| | |
|:--:|:--:|
| ![Fractal Dreams](asset/img/screenshots/avs/fractal-dreams.png) | ![Flowers](asset/img/screenshots/avs/flowers.png) |
| ![Rings](asset/img/screenshots/avs/rings.png) | ![Wormhole](asset/img/screenshots/avs/wormhole.png) |

**MilkDrop presets**, the same application:

| | |
|:--:|:--:|
| ![Rock The House](asset/img/screenshots/milkdrop/rock-the-house.png) | ![The Beauty and the Math](asset/img/screenshots/milkdrop/beauty-and-the-math.png) |
| ![Twisted](asset/img/screenshots/milkdrop/twisted.png) | ![Playaround](asset/img/screenshots/milkdrop/playaround.png) |

All eight are stills from running presets — they move to the music, and
literally so: the images were taken with a real piece of music, not with a test
tone. The presets shown are in the repository and are copied next to the
application by the build, so you can start them yourself right away.

**Composer with the karaoke layer** — six moments from a composition of 23 minutes:

| | |
|:--:|:--:|
| ![Composition at 6:00](asset/img/screenshots/composer/glassworks.png) | ![Composition at 7:20](asset/img/screenshots/composer/juggernaut.png) |
| ![Composition at 8:45 — two presets mixed](asset/img/screenshots/composer/liquid-circuitry-cyberpunk-rain.png) | ![Composition at 16:30](asset/img/screenshots/composer/stratospheric-turbulences.png) |
| ![Composition at 19:30 — two presets mixed](asset/img/screenshots/composer/double-chase-gin-tonic.png) | ![Composition at 1:00 — two presets mixed](asset/img/screenshots/composer/ghosts-frosty-caves.png) |

Thirteen visual clips run here in four channels, and six songs in four audio
channels; where clips overlap, the Composer mixes them, and the songs fade into
each other. The lines at the bottom of the image come from the karaoke layer:
the current line of the lyrics with the sung word highlighted, and the next line
below it. **These six images show works by others:** the MilkDrop presets come
from the MilkDrop3 collection (authors include martin, cope, shifter,
MilkDrop2077 and Flexi), the music and its lyrics from the respective artists.
Neither the presets nor the music are in the repository — see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

---

## What it can do

**Audio.** Playback through [BASS](https://www.un4seen.com/) (MP3, FLAC, WAV and
others), a playlist with M3U support, FFT and waveform analysis as the signal
source for everything visual, beat detection.

**Visualization.** Five standalone visualizers plus a **multi-effect host** in
which effect nodes are wired into chains — renderers, transformations, buffer
feedback, script nodes. Scripts run in EEL syntax (translated to Lua) or
directly in Lua, in a sandboxed environment.

**Composer.** A composition (`.lvcomp`) arranges presets as clips in visual
channels and songs in audio channels over time — like the arrangement view of a
sequencer. Clips overlap with a selectable blend mode, each has fades and a level
curve (curve editor), and the composition as a whole has its own master rows for
image, sound and karaoke; the loop can overlap its end and its beginning. Editing
happens on a timeline with zoom, snapping and undo.

**Loop.** A loop (`.lvloop`) is a small arrangement in bars: drums, instruments
and audio recordings in channels, with effects, a tempo lane and articulations
per note. More than 140 instruments and 15 drum kits are included. Thirty-six of
the instruments **compute** their sound key by key from a physical model — grand
piano, harpsichord, guitar, harp, marimba, timpani, accordion, trumpet and
others. There is also an instrument creator, chords and tabs, MIDI import and
export, and export as WAV. A loop can run as a clip in the Composer, too.

**Lyrics and karaoke.** LumiViz reads lyrics with time stamps (`.lrc`, also word
by word) and offers them to presets as nodes and in scripts. The **karaoke
layer** puts the text on top of any running image — also on top of a composition
— and is itself an effect chain that can be saved as a karaoke preset
(`.lvkar`).

**Interface.** Dockable panels (Qt Advanced Docking System), freely assignable
hotkeys, full screen, a screenshot folder, saved layouts. The language — German
or English — is chosen in the settings. If LumiViz is started with a preset or a
composition as a file while it is already running, the running LumiViz opens it.

---

## Importing presets from elsewhere

This is the core of the project: LumiViz plays **presets of two visualizers from
the 2000s** that no longer exist in that form — and makes them editable.

### AVS (Winamp Advanced Visualization Studio)

An `.avs` file is a tree of effects with embedded formulas. LumiViz reads the
container, translates every effect into a node of its own and the EEL formulas to
Lua. After that the preset is an ordinary LumiViz chain: every node can be
switched off on its own, every value changed, everything saved.

**Coverage:** 44 built-in effects and 17 APEs (extensions). Fidelity is not
estimated but measured — against **AvsRef**, the original Winamp renderer, which
is in the repository as a comparison tool. Image against image, effect by effect.

### MilkDrop

A `.milk` file is something quite different: a grid that distorts every image,
plus shader stages for warp and composite. LumiViz reproduces the grid,
translates the preset shaders from HLSL to GLSL and runs them.

**Measured against MilkdropRef**, the original MilkDrop3 core — also in the
repository.

### Shaders

**Shadertoy** GLSL runs in a node of its own, with the audio data at the
`iChannel` inputs. LumiViz runs **ISF** files (Interactive Shader Format)
**unchanged**, including the vertex stage and multipass — of 327 files of the
Vidvox library, 321 compile and link.

### What is included — and what is not

The repository holds a **small selection of our own presets** (10 AVS, 22
MilkDrop), which the build copies next to the application. That gives LumiViz
something to show right away.

**Preset collections by others are deliberately not included** — they are the
works of their authors. LumiViz loads them from any folder, but does not ship
them. The reasons are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), section
“Nicht enthaltene Inhalte” (content not included).

---

## Building your own presets

Importing is only the way in — chains can also be built from scratch: more than 90
node types, buffer feedback, and the audio data available in every script field.

These guides are in German:

- **[Preset quick start](projects/apps/LumiViz/docs/Preset_Quickstart.md)** —
  one page, five steps to your first visual
- **[Preset guide](projects/apps/LumiViz/docs/Preset_Anleitung.md)** —
  how a chain thinks, the node types, feedback, formulas, troubleshooting
- **[User manual](projects/apps/LumiViz/docs/Benutzerhandbuch.md)** —
  how to use all of LumiViz, including the Composer and the loop studio

The build puts all three into `docs/` next to the application.

---

## Building

The short version for Windows:

```bash
git clone https://github.com/PatrikNeunteufel/LumiViz.git
```

Then **get BASS** (proprietary, must not be shipped — instructions:
[`externals/bass/SETUP.md`](externals/bass/SETUP.md)) and build Lua once, set `QT_ROOT` and run:

```bash
cmake --preset windows-vs-x64-debug_dynamic
```

```bash
cmake --build --preset build-vs-x64-Debug
```

**The complete instructions with all requirements are in
[BUILDING.md](BUILDING.md)** (in German) — please start there, the build needs
three preparatory steps.

---

## Layout of the repository

| Path | Content |
|---|---|
| `projects/apps/LumiViz/` | the application — `audio/`, `visualizers/`, `composer/`, `loop/`, `UI/`, `services/`, `scripting/` |
| `projects/libs/` | reusable libraries: import (`EelTranspiler`, `HlslTranspiler`, `AvsParser`, `MilkParser`), computed instruments (`InstrumentCore`, `InstrumentModels`, `InstrumentBody`, `InstrumentMeasure`), `AudioCore`, `BasicLogger` |
| `projects/exec/` | programs without the app: `AvsStandalone`, `MilkdropStandalone` (view and check presets), tools for instruments |
| `projects/apps/LumiViz/docs/` | architecture and user documentation (in German), entry point: [`docs/INDEX.md`](projects/apps/LumiViz/docs/INDEX.md) |
| `tools/AvsRef`, `tools/MilkdropRef` | reference renderers of the originals, the yardstick for the calibration |
| `.sichttest/`, `asset/sichttest/` | project file and fixed material (templates, presets, test signals) for the visual tests |
| `asset/` | our own presets, effect chains, shaders, instruments, loops and calibration material |
| `externals/` | bundled third-party libraries (doctest, glad, miniz, pocketfft, signalsmith-stretch, Eigen, Spectra, CDT) |
| `Solution.json` | description of the solution: targets, dependencies, externals |

Code, comments and commit messages are in English, the documentation under
`docs/` is in German.

The build system lives in a repository of its own:
**[CMakeCraft](https://github.com/PatrikNeunteufel/CMakeCraft)** — a JSON-driven
CMake setup, fetched automatically during configuration in the version pinned in
`cmakecraft.pin`.

## Tests

```bash
ctest --preset ctest-vs-x64-Testing -R "UnitTests|IntegrationTests"
```

More than 2200 doctest cases in three programs: unit tests, integration tests and
reference tests (computed sounds against reference values; long, run selectively).
They require a configuration with the testing preset (see
[BUILDING.md](BUILDING.md)). Some cases open a window or play a few seconds of
very quiet sound.

What can only be judged by eye and ear is covered by **visual tests**: lists of
checks shown by the tool
[Sichttest](https://github.com/PatrikNeunteufel/SichtTest_Helper). With
`LumiViz.exe --testing` LumiViz connects to it, and the tester sets up the initial
state of a section by itself (load a template, switch on the Composer, show
panels). Described for developers in
[Sichttest_Steuerung.md](projects/apps/LumiViz/docs/Sichttest_Steuerung.md) (in
German).

---

## License

LumiViz is available under **MIT** ([LICENSE-MIT](LICENSE-MIT)) or
**Apache-2.0** ([LICENSE-APACHE](LICENSE-APACHE)) — pick whichever suits you better.

This applies to LumiViz's own code. The application uses and ports third-party
components with terms of their own — among them the **proprietary BASS**, which is
free for non-commercial use but requires a license from un4seen for commercial
use. The complete list: **[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)**.

Unless you explicitly state otherwise, any contribution you submit for inclusion
is licensed under the same two licenses.
