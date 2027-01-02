# Contributing to Harmonia-App

Thank you for taking a look at Harmonia. This repository holds the synthesizer: a VST3 plugin and a standalone app, in C++17 with JUCE 8.

Harmonia is source-available under the [PolyForm Noncommercial License 1.0.0](LICENSE). By sending a contribution, you agree that it is published under that license. You also allow the Harmonia team to use, modify and distribute it under other licenses, including commercial ones. You keep the copyright on your work, and you confirm that you have the right to send it.

## Where to start

1. Open the [issues](https://github.com/Harmonia-EIP/Harmonia-App/issues) and look for the `good first issue` label.
2. Leave a comment to say that you are working on it.
3. Nothing fits? Open an issue that describes the problem or the idea before you write a large change.

You do not need to write code to help: a detailed bug report, a documentation fix or a missing test is welcome.

### Reporting a bug

Please include what you did, what you expected, what happened, your system and version, and the error message or logs.

Found a security problem? Do not open a public issue: write to harmoniaeip@gmail.com.

## What we accept

- Bug fixes, in the audio engine, the interface or the presets
- Missing tests
- Documentation fixes and translations
- Build fixes on Windows and macOS, and feedback on Linux, which the CI does not test

What stays with the team:

- The parameter charter (names, order and ranges): the AI, the backend and the saved presets depend on it
- The plugin identifiers, the installers and the release process ([RELEASING.md](RELEASING.md))
- The license

## Set up the project

Follow [Requirements](README.md#requirements) and [Build Instructions](README.md#build-instructions) in the README. The build produces two versions of Harmonia:

- **Standalone app**: opens on its own, without a DAW. It is the quickest way to try a change.
- **VST3 plugin**: loads inside a DAW. Use it to check anything that depends on the host, such as automation or saving a project.

Both share the same code and open without a local backend, but the account and AI features call the Harmonia server.

## Before you open a pull request

The CI builds the plugin and runs the tests on Windows and macOS. Run them first on your machine: see [Tests](README.md#tests). Then try your change in the standalone app, and in a DAW if it touches the plugin side.

- A bug fix comes with a test that fails without it.
- Nothing in the audio thread may allocate memory, lock or wait for the network.

## Send your change

1. Fork the repository and create a branch from `dev`, with a name that describes the change (`fix/...`, `feature/...`, `docs/...`).
2. Keep one subject per pull request.
3. Start commit messages with a tag: `[ADD]`, `[FIX]`, `[UPDATE]`, `[REFACTOR]`, `[TEST]` or `[DOCS]`. Example: `[FIX] clearer message when the server is down`.
4. Open the pull request **against `dev`**, not `main`: the CI refuses any other branch into `main`.
5. Explain what changes and why, how you tested it, and link the issue (`Closes #12`).

## Code style

- C++17, 4 spaces, in the style of the files around your change.
- Text shown to the user goes in `src/config/`, not in the components.
- Do not edit `external/` or `src/engine/dx7/msfa/`: they are copies of other projects.

## Review

- The build and the tests must pass on Windows and macOS.
- A maintainer who did not write the change reviews it, and may ask for modifications.
- We aim to give a first answer within 2 weeks.
- If we refuse a change, we explain why in the pull request.
- If we disagree, we discuss it in the pull request. Without an agreement, the maintainer in charge of the repository decides and writes down the reason.
