# Concert-PHX

[![Release](https://img.shields.io/github/v/release/pschopen/concert-phx?include_prereleases)](https://github.com/pschopen/concert-phx/releases)
[![Build](https://github.com/pschopen/concert-phx/actions/workflows/build.yml/badge.svg)](https://github.com/pschopen/concert-phx/actions/workflows/build.yml)
[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)

**Concert-PHX** is an open source algorithmic reverb (VST3, AU, LV2 and standalone for macOS, Windows and Linux)
with plate, chamber and hall engines, shaped early reflections and attack, a five-band EQ with cut filter and
117 factory presets. It belongs to the Concert family of reverbs ([Concert7](https://github.com/pschopen/concert7)).

> **Beta:** 0.1.0-beta. Please report problems in the [issue tracker](https://github.com/pschopen/concert-phx/issues).

![Concert-PHX](doc/concertphx.png)

## About this project

Concert-PHX is an attempt to build a reverb that sounds and behaves like **PhoenixVerb** by Exponential Audio
(now iZotope), a well-known algorithmic reverb, and to keep presets made in PhoenixVerb usable: Concert-PHX has
the same set of parameters and can import PhoenixVerb user presets. This is a hobby project without any
guarantee - **nothing is promised**: Concert-PHX may sound different from PhoenixVerb, and imported presets may
not sound the same or may not load at all.

Concert-PHX is an independent implementation with its own code, user interface, factory presets, parameter names
and texts. It is not affiliated with, endorsed by or connected to iZotope or Exponential Audio. PhoenixVerb is a
trademark of its owner and is named here only to describe the aim of the project.

## Features

- **Three engines** - Plate, Chamber and Hall - with diffusion, diffuser size, room size (4 - 40 m) and reverb
  time from no tail (gated sounds) up to almost endless
- **Main controls always in view**: Predelay, Reverb Time (with the decay you actually hear at the current
  size), Size, Early and Reverb level, Mix, input / output meters
- **Attack, Tail, Early and EQ pages**: how the reverb builds up (algorithm, diffusion, attack, time, slope), how
  it decays (crossover, low-mid balance, damping frequency and amount, width), the early reflections (attack,
  time, slope) and the EQ, which is the page a new instance opens on
- **EQ of the reverb signal**: a low- or high-pass cut filter (6 or 12 dB per octave) and five bands (low shelf,
  three bells, high shelf), edited right in the display over the live spectrum; one switch bypasses all of it
- **117 factory presets** under 16 keywords: Essentials, Halls, Rooms, Chambers, Plates, Ambience, Churches,
  Creative, Vocals, Drums, Instruments, Orchestral, Post Production, Small, Medium, Large
- **Workflow**: user presets (store with keywords, import / export), favourites, search, compare and reload,
  typed values, tooltips, freely resizable window (100 / 150 / 200 % in the settings), mix that stays when
  presets change
- **Import of PhoenixVerb user presets** (experimental, see below)
- Stereo, mono-to-stereo and mono; 44.1 - 192 kHz

## Download and installation

Get the files from the [releases page](https://github.com/pschopen/concert-phx/releases).

| System | File | Contents |
| --- | --- | --- |
| macOS 10.13 or newer (Apple Silicon and Intel) | `Concert-PHX-<version>-macOS.pkg` | installer: Audio Unit, VST3, standalone app (selectable) |
| Windows 10 / 11 (64 bit) | `Concert-PHX-<version>-Windows-x64-Setup.exe` | installer: VST3, standalone app (selectable) |
| | `Concert-PHX-<version>-Windows-x64.zip` | the same without installer, with `INSTALL.txt` |
| Linux (x86_64) | `Concert-PHX-<version>-Linux-x64.tar.gz` | VST3, LV2, standalone app, `INSTALL.txt` |

The files are **not signed**:

- **macOS** warns before the first start of the installer: *System Settings -> Privacy & Security* ->
  **Open Anyway**, or in Terminal `xattr -d com.apple.quarantine ~/Downloads/Concert-PHX-*-macOS.pkg`.
- **Windows**: SmartScreen may warn before the first start of the installer: *More info* -> *Run anyway*. The
  installer puts the VST3 plugin into `C:\Program Files\Common Files\VST3` and can be removed again under
  *Settings -> Apps*. Without the installer, copy `Concert-PHX.vst3` from the zip to that folder.
- **Linux**: copy `Concert-PHX.vst3` to `~/.vst3` and `Concert-PHX.lv2` to `~/.lv2`.

User presets, favourites and preferences are kept in `~/Library/Application Support/ConcertPHX` (macOS),
`%APPDATA%\ConcertPHX` (Windows) or `~/.config/ConcertPHX` (Linux).

The macOS build is tested on the developer's machine; the Windows and Linux builds are made and tested
(preset tests, pluginval) by the automatic build, but have seen less use in real hosts so far. Reports are welcome.

## Importing PhoenixVerb presets (experimental)

User presets saved in PhoenixVerb are XML files; on macOS they are in
`~/Library/Application Support/ExponentialAudio/PhoenixVerb/User`. On the STORE page, with no user preset
selected, **Import** opens that folder (when it exists) or your documents folder; the chosen files become
Concert-PHX user presets with the same settings, their keywords and the keyword PhoenixVerb. PhoenixVerb does
not need to stay installed. Settings stored inside DAW sessions of PhoenixVerb cannot be taken over (it is a
different plugin); save them as a user preset in PhoenixVerb first.

The import was written for the preset format as far as it is known and has not been tested with many real
preset files. If a preset does not load or sounds clearly different, please open an issue and attach the file.

## Building from source

Requirements: CMake 3.22 or newer, git, and a C++17 compiler: Xcode 15+ (macOS), Visual Studio 2022 (Windows)
or GCC / Clang (Linux). JUCE 8.0.15 is downloaded by CMake on the first configure (or used from `libs/JUCE` when
a copy is there).

```bash
git clone https://github.com/pschopen/concert-phx.git
cd concert-phx
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

On Linux install the development packages first (Debian / Ubuntu):

```bash
sudo apt install build-essential cmake pkg-config libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev libxcomposite-dev
```

Artefacts: `build/ConcertPHX_artefacts/Release/{AU,VST3,LV2,Standalone}`; add `-DCONCERTPHX_COPY_AFTER_BUILD=ON`
to install the plugins into the user plugin folders. For a universal macOS binary add
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. Packages: `packaging/macos/build_pkg.sh <version> <artefacts dir>
<output dir>` (macOS installer), `packaging/windows/build_installer.sh <version> <artefacts dir> <output dir>` (Windows
installer, needs Inno Setup 6) and `packaging/make_archive.sh <windows|linux> <version> <artefacts dir>
<output dir>`; `packaging/version.sh` prints the version. The GitHub workflow in `.github/workflows/build.yml`
builds and tests all three systems and drafts a release for a tag `v*`.

`ConcertPHXSnapshot` renders the editor to PNG files and runs the preset, import and EQ tests:

```bash
cmake --build build --target ConcertPHXSnapshot
build/ConcertPHXSnapshot_artefacts/Release/ConcertPHXSnapshot.app/Contents/MacOS/ConcertPHXSnapshot "$PWD/snapshots"
```

## Factory presets

`tools/presets/make_presets.py` describes every preset as a space - engine, size in metres, reverb time,
predelay, tone (dark, warm, bright) and single overrides - and turns it into the parameter values of
`data/presets.json`. To change or add presets, edit the script and run it (`--calibrate` needs the
`feenx-render` target and numpy):

```bash
cmake --build build --target feenx-render
python3 tools/presets/make_presets.py --calibrate
```

The reverb time of a preset is the decay you hear (mid-frequency T20 of the tail). Larger spaces ring longer than
the Reverb Time control shows, so `--calibrate` renders each changed preset and sets the control so that the
decay comes out right; the results are stored in `tools/presets/decay_calibration.json`. The control never goes
above the preset's reverb time: small rooms, which decay faster than the control, keep it.

Factory presets keep the EQ bands flat; loading a preset leaves Mix unchanged. The default is "Concert Hall";
Small Hall, Medium Hall and Large Hall are the standard halls (28 / 32 / 37 m, decay 1.4 / 2.1 / 2.7 s, 14 / 19 /
27 ms predelay).

## Repository layout

- `src/dsp` - the reverb engine (plain C++): `Engine`, `LoopLaw` (decay, shelf, damping), `Params` (parameter
  steps and display texts), `Eq` (five-band EQ), generated model tables.
- `src/ui`, `src/Plugin*`, `src/PresetLibrary*` - JUCE plugin, user interface, preset library, preferences.
- `data/presets.json` - factory presets (generated, see above).
- `tools/` - preset generator, heard-decay table, snapshot / test tool, offline renderer.
- `doc/ENGINE.md` - how the engine works.
- `packaging/` - installer and archive scripts.

## License

Concert-PHX is free software under the GNU General Public License v3.0 or later (see `LICENSE`). The released
binaries include JUCE, used under the AGPLv3, and are therefore distributed under the terms of the AGPLv3; see
`THIRD_PARTY_NOTICES.md` for all components and their licenses. Concert-PHX comes without any warranty.
