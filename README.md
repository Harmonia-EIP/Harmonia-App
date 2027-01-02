# Harmonia App – JUCE Synthesizer Frontend

Epitech Innovation Project (EIP)

Harmonia App is a modern audio synthesizer application developed in **C++17 using JUCE 8**.  
It provides both a **standalone desktop application** and a **VST3 plugin**, featuring a custom synthesizer engine, real-time DSP, waveform visualization, preset management, and backend-powered AI preset generation.

---

# 🔗 Links

- GitHub Repository: https://github.com/Harmonia-EIP/Harmonia-App
- Documentation: https://harmonia-eip.github.io/Harmonia-App/

---

# Features

## Audio Engine

- Two engines: analog (subtractive synthesis) and DX7 (FM synthesis, 6 operators)
- 125 recorded instruments: piano, strings, brass, woodwind, organ, mallets
- Two oscillators with mix, detune, sync, cross modulation and ring modulation
- Unison up to 16 voices, stereo width
- Noise generator
- Multi-mode filter with its own envelope and key tracking
- ADSR, pitch envelope and LFO
- Drive, chorus, delay and reverb
- MIDI keyboard support

---

## Interface

- Oscilloscope, envelope and LFO visualizers
- Interactive knobs and waveform selectors
- Sound randomizer
- Tooltips and choice of colours, shared with the website
- Animated particle system

---

## AI and Account

- Preset generation from a text
- Refine mode: change the current sound with a text, with a padlock to keep the settings you like
- Choice of the AI model
- History of generations
- Saved presets, the same list as on the website, and presets shared by friends
- Import and export of presets as JSON files
- Login, signup and session persistence
- Automatic updates on Windows

---

# Technologies Used

- C++17
- JUCE 8
- CMake
- Visual Studio 2022
- CPR (HTTP Client)
- nlohmann/json

---

# Project Structure

```text
src/
├── backend/      HTTP client, session, errors
├── components/   Synth voices, main interface and its components
├── config/       Constants and displayed text
├── engine/       Analog and DX7 engines, recorded instruments
├── pages/        Welcome, login and signup pages
├── parameters/   Plugin parameters
├── sections/     Header of the main interface
├── themes/       Colours and look
├── tools/        Presets and utilities
└── update/       Update check
tests/            Catch2 tests
```

---

# Application Architecture

```text
PluginProcessor
        │
        ▼
PluginEditor
        │
        ▼
AppController
        │
        ▼
MainComponent
        │
 ┌──────┼────────────────────────────┐
 ▼      ▼            ▼               ▼
DSP   UI Panels   Oscilloscope   Backend/API
```

---

# Main Components

## HarmoniaAudioProcessor

Core DSP engine responsible for:

- Audio rendering
- MIDI processing
- Synth voice management
- Reverb processing
- Parameter management (APVTS)
- Oscilloscope audio streaming

---

## MainComponent

Main synthesizer interface containing:

- Oscillator controls
- Filter section
- Envelope section
- LFO section
- FX section
- Oscilloscope display
- AI prompt system
- Preset management

---

## OscilloscopeComponent

Real-time waveform renderer:

- Circular ring buffer
- Timer-driven repaint
- Stereo → mono visualization
- Glow waveform rendering

---

## HarmoniaParameters

Centralized parameter system using:

- `juce::AudioProcessorValueTreeState`
- Atomic parameter references
- Logarithmic ranges
- Shared parameter IDs

---

# Build System

The project uses:

- CMake
- JUCE as a submodule
- CPR as HTTP library
- nlohmann/json

---

# Requirements

## Windows

- Windows 10/11
- Visual Studio 2022
- CMake ≥ 3.15
- Git

---

## macOS

- Xcode
- CMake ≥ 3.15
- A local build targets Intel (`x86_64`) by default, and runs on Apple Silicon through Rosetta. For both architectures, add `-DHARMONIA_OSX_ARCHITECTURES="x86_64;arm64"` to the configure command, as the published version does, and build only the plugin and the app: `cmake --build build --config Release --target Harmonia_VST3 Harmonia_Standalone`.

---

# Clone Repository

```bash
git clone --recurse-submodules https://github.com/Harmonia-EIP/Harmonia-App.git
cd Harmonia-App
```

If already cloned:

```bash
git submodule update --init --recursive
```

---

# Build Instructions

## Configure

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

## Build Release

```bash
cmake --build build --config Release
```

---

# Generated Outputs

## Standalone Application

```text
build/Harmonia_artefacts/Release/Standalone/Harmonia.exe   (Windows)
build/Harmonia_artefacts/Release/Standalone/Harmonia.app   (macOS)
```

It runs on its own, without a DAW.

---

## VST3 Plugin

```text
build/Harmonia_artefacts/Release/VST3/Harmonia.vst3
```

Copy `Harmonia.vst3` into the VST3 folder of your system, then scan the plugins again in your DAW:

| System  | VST3 folder                            |
|---------|----------------------------------------|
| Windows | `C:\Program Files\Common Files\VST3`   |
| macOS   | `/Library/Audio/Plug-Ins/VST3`         |

A local build does not include the sound library (1.3 GB): it comes with the installers on https://harmonia-eip.com.

---

# Tests

The tests use Catch2, which CMake downloads. They are off by default:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DHARMONIA_BUILD_TESTS=ON
cmake --build build --config Release --target Harmonia_Tests HarmoniaEngine_Tests
ctest --test-dir build -C Release --output-on-failure
```

---

# Running the Application

## Standalone Version

Launch `Harmonia.exe` (Windows) or `Harmonia.app` (macOS) from the folder shown in [Generated Outputs](#generated-outputs).

---

## VST3 Version

Load the plugin inside a DAW such as:

- Ableton Live
- FL Studio
- Reaper
- Cubase

---

# CMake Configuration

Main dependencies configured in CMake:

- JUCE
- CPR
- nlohmann/json

The project supports:

- Standalone app
- VST3 plugin
- Universal macOS binaries
- Static dependency linking

---

# Audio Features

## Oscillators

Available waveforms:

- Sine
- Triangle
- Saw
- Pulse, with adjustable width

The DX7 engine uses six FM operators instead.

---

## Modulation

- LFO → Pitch
- LFO → Filter cutoff
- LFO → Level
- LFO → Pulse width
- Filter envelope → Filter cutoff
- Pitch envelope → Pitch
- Velocity → Filter
- Velocity → Level

---

## Effects

- Drive
- Chorus
- Delay
- Reverb

---

# Preset System

Supports:

- Save presets as JSON
- Load presets from JSON
- Save presets to your account, and load them from the plugin or the website
- Load presets shared by friends
- AI-generated presets
- User metadata

---

# Backend Integration

The frontend communicates with backend services for:

- Authentication
- Session management
- AI preset generation and refinement
- Generation history
- Saved and shared presets
- Profile settings

Requests go through CPR to [Harmonia-Backend](https://github.com/Harmonia-EIP/Harmonia-Backend). The address is set in `src/config/AppConfig.h`, and points to the production API by default.

---

# Notes

- `build/` is auto-generated
- JUCE is included as a Git submodule
- Do not modify JUCE source directly
- Recommended build mode: `Release`

---

# Contributing

Bug reports, fixes, tests and translations are welcome: see [CONTRIBUTING.md](CONTRIBUTING.md).

---

# Team

Developed as part of the Epitech Innovation Project (EIP)

---

# License

Harmonia is licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE): you may use, modify and share it for noncommercial purposes (personal use, study, research, teaching). Commercial use is reserved to the Harmonia team; contact harmoniaeip@gmail.com for a commercial license.

This is a source-available license, not an OSI-approved open source one.

Versions published before this change were released under the MIT License and stay available under its terms.

Third-party code keeps its own license:

- [JUCE 8](https://juce.com/legal/juce-8-licence/): AGPLv3 or the JUCE license. AGPLv3 does not allow the noncommercial restriction above, so anyone who builds and distributes Harmonia needs to comply with the JUCE license.
- DX7 engine (`src/engine/dx7/msfa/`, from Dexed): Apache License 2.0, see [its license](src/engine/dx7/msfa/LICENSE).
- CPR and nlohmann/json: MIT.
- Sound library shipped with the installers: credits and licenses in [packaging/README.txt](packaging/README.txt).