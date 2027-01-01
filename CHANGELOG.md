CHANGELOG.md 📜 - 07/12/2026
All notable changes to the Harmonia plugin (JUCE / C++ interface) will be documented in this file.

[Unreleased]
Changed
JUCE 8.0.8 -> 8.0.18: the VST3 SDK it contains is now 3.8.0, under the MIT license (3.7.12 was GPLv3 or a license signed with Steinberg). It also brings the JUCE security fixes on audio files and on the data sent by the host.

[2.1.0] - Sound library
Added
Sound library: the presets of the Harmonia V4 model can now use piano, strings, brass, woodwind, organ and mallet sounds. It comes with the installer, for the plugin and the standalone app. This update is larger than usual because of it (1.3 GB); the next ones will be small again.
macOS version: one installer for the VST3 plugin and the standalone app, Intel and Apple Silicon (macOS 11 or later).
Changed
DX7 sounds can be edited: the filter, envelope, LFO, unison and effects now act on them. Only the oscillator waveforms, mix and tuning stay reserved to the analog engine.
Fixed
Running out of memory while a sound loads can no longer close your DAW.

Details
- Sample source of the analog engine (charter 3.1, #58): 125 instruments of Salamander Grand Piano, VSCO 2 CE and VCSL, decoded in the background. Four more charter parameters (instrument, level, tune, start), set by the AI, saved in presets and automatable, not shown.
- One instrument library for the whole process: a grand piano holds 1.3 GB once decoded, and every Harmonia track used to load its own copy. The memory kept is a quarter of the machine's, 512 MB to 2.5 GB; an instrument being played is never unloaded. An instrument that does not fit is tried again when room is freed.
- Sample folder: the installers put it in `C:\ProgramData\Harmonia\Samples` or `/Library/Application Support/Harmonia/Samples`, for the plugin and the app. Also looked for: `HARMONIA_SAMPLES_DIR` (first), `Harmonia Samples` next to the plugin or in the Music folder, `Harmonia/Samples` in the application data.
- Updates: an installation that already has the published sounds gets `HarmoniaUpdate.exe` (plugin and app only); the others, and every version before 2.1, get the full `HarmoniaSetup.exe`.
- DX7 voices play through the analog chain (#59): unison runs several msfa voices, the LFO and the pitch envelope retune them, the effects are no longer bypassed. A DX7 preset from the AI loads the shared controls neutral, so it sounds as before. The greyed panels and their overlays are gone; the DX7 badge says what acts.

Infra / CI
macOS: `packaging/make_pkg.sh` builds `HarmoniaSetup.pkg` (VST3, app and sounds, universal). Minimum version of macOS set to 11.0 (`CMAKE_OSX_DEPLOYMENT_TARGET`), architectures chosen with `HARMONIA_OSX_ARCHITECTURES`.
The sounds are the `samples-1.0.0` release of Harmonia-AI in 16-bit FLAC, what the plugin plays (the same samples, 1.3 GB instead of 2.9): `packaging/make_sounds.py` makes the archive, published once as the `sounds-1.0.0` pre-release and pinned in `packaging/sounds.json`.
The installers are published as GitHub releases (`v<version>`), no longer on the VPS, which keeps the small files: `latest.json` points to them and gains `sounds`, `windows_update` and `macos`. `packaging/README.txt` is the install guide, in English and French.
Every PR installs Harmonia for real: on Windows, full installer, light update and uninstall (`packaging/test_windows_installer.ps1`); on macOS, the package and the launch of the app.
Tests: chords beyond the number of voices on recorded instruments and on a 16-voice DX7 unison, preset, engine and folder changes during chords, one library for several instances, lack of memory. Also run with AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer.

[2.0.0] - Community
Added
Saved presets: save the current sound from the plugin under a name you choose. The list is the same "My presets" as on the website.
Shared with me: presets your friends shared with you, loaded in one click.
History, Saved and Shared tabs in a single capsule, each with its own animated icon.
Delete one of your presets from the plugin (two clicks: it is deleted everywhere, plugin and website).
Automatic updates: a pop-up tells you when a new version is available, then downloads and installs it.
Tooltip level and plugin colours chosen on the website now apply in the plugin.
Refine mode: a padlock on each section keeps or releases all of its parameters in one click.
Changed
Keyboard focus returns to the piano after closing the history, the AI model menu, the colour picker or a file dialog.
Presets remember the AI model that generated them.
The prompt bar always shows the Harmonia logo: your account avatar now only appears on the website.
Presets saved locally by older versions are uploaded once to your account.

Details
- Saving: the "+" button turns the search bar into an editable name field, prefilled with the current preset name (Enter / tick saves, Esc cancels). Sent to `POST /presets` (private preset, added to "My presets"); a full list shows a clear message (`LIBRARY_FULL`).
- Lists: `GET /library` (My presets) and `GET /presets/shared-with-me`, refreshed each time the capsule opens (at most every 3 s) and after sign-in. Shared presets without parameters are fetched with `GET /presets/{id}` when loaded.
- Deleting: my own preset -> `DELETE /presets/{id}` (everywhere); someone else's preset -> `DELETE /library/{id}` (only removed from my list). Shared-with-me presets cannot be deleted from the plugin.
- Each saved preset shows its status (Private / Shared with friends / Published) or its author.
- Capsule icons: cards (history), disk with an oscilloscope wave (saved), two people with equalizer bars (shared). Hover and open animations, fade between tabs.
- Update check: reads `https://harmonia-eip.com/downloads/latest.json` once per launch, compares with the plugin version, shows the pop-up (once per launch) and an "Update x.y.z" badge under import / export. "Skip this version" hides it until the next one. The installer is only accepted over HTTPS with a valid SHA-256. Standalone: silent install, then the app restarts. In a DAW: the installer asks to close the DAW.
- Versions older than `min_version` get a mandatory "Update required" pop-up.

Infra / CI
Single version number in `CMakeLists.txt`: MAJOR.MINOR set by hand, PATCH computed by the CI on each merge to main (see `RELEASING.md`).
Windows installer (Inno Setup, `installer/Harmonia.iss`): app in Program Files, VST3 in the standard VST3 folder.
`build-deploy.yml` builds the installer and publishes `HarmoniaSetup.exe` + `latest.json` (version, minimum version, notes, SHA-256) next to the zips; `latest.json` is moved last.
Tests: update check (versions, `latest.json`), presets mapping, keyboard focus.

[1.4.0] - Generation & Refinement History
Added
History of generations and refinements, loadable from the UI (PR #52, branch `prompt_historic`).
Custom avatar replaces the logo in the top bar once the user is signed in.
Fixed
Pseudo display no longer resizes the other components of the top bar.

[1.3.0] - AI Models Discovery and Backend Error Handling
Added
Dynamic list of AI models: the plugin now fetches the available models from the backend instead of relying on a hardcoded list (branch `check_models`).
Backend error code mapping: each error code returned by the backend is translated to a clean user-facing message (branch `exception_handler`).
New alert style used to display those errors in the UI.
Fixed
AI models check broken after the merge of `check_models`.

[1.2.0] - Backend Refactoring, Tests and Deployment Fixes
Added
Unit tests on the processor, the preset loader and the parameters.
UI tests.
Build of every target in a single step for deployment.
Changed
Backend logic now lives in the processor: the HTTP client, API errors, storage and services are split into dedicated classes (branch `top-bar-refacto`, then `refacto-backend-processor`).
Fixed
Backend URL.
Deployment workflow.

[1.1.0] - Refine Mode, Logo and Faster CI
Added
Switch between Generate and Refine mode from the top bar; the top bar options are never locked.
Lock on known parameters, only active when Refine mode is on; lock colors are updated with the backend.
Hints (tooltips) on buttons.
Refine mode is implemented but disabled for now.
New logo and reworked sign up / sign in pages.
sccache in the CI to build roughly twice as fast.
Generation and storage of the executable on the VPS.
Changed
Removed the redundant "plugin" from the `harmoniaPlugin` names.
Removed the clang-format job that auto-pushed commits and created conflicts.
Fixed
CI/CD pipeline of the executable generation.
Merge issues after `dev` was merged back into `main`.

[1.0.0] - First Release (v1)
Added
Automatic pull request + clang-format in the CI.
Changed
Second AI model slot renamed to "Charter v1".
Fixed
Crash when reopening the plugin window repeatedly.
TOCTOU race condition in the startup profile resync thread.
clang-format auto fixes (several iterations).

[0.0.8] - Model Choice, Network Errors and License
Added
Model selection in the UI, sent along with the generation request.
Network error exception with a dedicated message.
MIT license.
Fixed
Model sent in the backend call.
Server URL.
Network error message.
CMake build on macOS.
CI/CD deploy test workflow.

[0.0.7] - Exceptions, Guest Mode and Multi-Instances
Added
Exceptions and cleaner error messages.
Colors and guest mode.
Support for multiple plugin instances at the same time.
Fixed
Workflow deploy VPS (many iterations).

[0.0.6] - 20 Parameters, macOS and VPS Deployment
Added
macOS version with 20 parameters, merged into the main branch.
Deployment of the VST3 on the VPS.
Documentation and README fixes.
Changed
Parameters and visuals reworked (branch `malo-macos`).
Fixed
Usage of strings, error message displayed on empty prompt, knots size.
Local session update (branch `refacto_param`).
Waveform selector changing randomly.
.gitignore.
CI/CD refactoring (several iterations).

[0.0.5] - Standalone / VST3 Build and Architecture Refactoring
Added
Compilation to VST3 and standalone executable.
CI/CD checking that the VST3 and the exe compile, standalone tests, Doxygen.
Wrapper to support both the exe and the plugin.
Config file and strings file.
Asynchronous backend calls.
Changed
Only the VST3 is built, since it already builds an exe by default; synth works in standalone and in FL Studio.
Main component split into several classes: Theme and Color manager, AI manager.
Backend now hosted on Railway.
README translated to English.

[0.0.4] - Themes, Layouts and Waveform Visual
Added
Themes in the app (first not saved in the database).
4 different layouts (including oscillators on the right).
Visual of the waveform.
Layout and theme stored in the user session and updated from the "get profile me" route.
Theme and layout update synced with the backend.
Doc comments and Doxygen CI.
Fixed
Layout with oscillators on the right.
CI/CD (many test iterations).

[0.0.3] - Authentication and Custom Errors
Added
Sign up and sign in.
Custom error messages, linked with the backend.
.gitignore.
Fixed
Class comments and README.

[0.0.2] - Generation Flow
Added
Components created and split into multiple files.
Parameters and Generate button.
Multiple options and prompt to generate the JSON.
Loading of a preset file.
Route to request the AI and load the generated preset, export file button, and synth keyboard (not fully functional yet).
CI/CD standalone app test.
Fixed
Display of the Generate and Load buttons.
Text button.
JUCE re-added as a proper git submodule.

[0.0.1] - Project Base and CI/CD
Added
Project base.
Window size set through a JSON config.
CI/CD, with the JUCE submodule and a branch mirror push.
Fixed
Executable path and CI/CD workflow (many iterations).