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

- Polyphonic synthesizer engine
- Multiple oscillator waveforms
- Oscillator mixing and detune
- Noise generator
- ADSR envelope
- LFO modulation
- Multi-mode filter
- Reverb effect
- Distortion control
- MIDI keyboard support
- Real-time DSP processing

---

## Visual Components

- Oscilloscope waveform display
- Envelope visualizer
- LFO visualizer
- Animated particle system
- Modern custom JUCE LookAndFeel
- Interactive knobs and waveform selectors

---

## Backend Features

- Authentication system
- Login / Signup pages
- Session persistence
- AI-generated presets
- Preset save/load system
- HTTP backend integration using CPR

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
- Apple Silicon + Intel supported (Universal2 build)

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
- Square

---

## Modulation

- LFO → Pitch
- LFO → Filter cutoff
- Velocity → Filter

---

## Effects

- Reverb
- Distortion

---

# Preset System

Supports:

- Save presets as JSON
- Load presets from JSON
- AI-generated presets
- User metadata

---

# Backend Integration

The frontend communicates with backend services for:

- Authentication
- Session management
- AI preset generation
- Cloud synchronization

Communication is handled through CPR HTTP requests.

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

Academic project  
License to be defined as the project evolves.