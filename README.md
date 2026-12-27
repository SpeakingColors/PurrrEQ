<p align="center"><img src="packaging/icon/purrreq-256.png" width="120" alt="PurrrEQ logo"></p>

# PurrrEQ

An equaliser with everything in one window: EQ, dynamics and saturation in every band. Free and open source, by Studio 87. For Linux, Windows and macOS (VST3 and standalone app). No AI.

<p align="center"><img src="docs/screenshot.png" width="900" alt="PurrrEQ window"><br><sub>The real plugin window.</sub></p>

**[Download the latest release](https://github.com/SpeakingColors/PurrrEQ/releases)**. [Manual (PDF)](docs/PurrrEQ-manual.pdf)

## What it does
- Up to 24 bands: bell, shelves, cuts, notch, band pass and tilt. Shelves and cuts from 6 to 96 dB per octave.
- Eight types of EQ, chosen per dot: clean, linear phase, analog, tube, transformer, butter (smooth highs), passive and digital.
- Dynamics on every shape: compress, expand, or lift quiet parts, with threshold, range, ratio, attack and release.
- Saturation in every bell and shelf: Tape, Tube, Crunch and Fold, for that range only, level matched, 4x oversampled.
- Each band on both sides, left, right, middle or sides, with Width and Turbo for bells and shelves.
- Peaks: dB, note and frequency on the loudest tones while the sound plays.
- Sniff listens to your sound and suggests soft dynamic cuts where something sticks out, as strong as you like.
- Solo a band to hunt for a tone, A/B, undo, auto gain, an amount knob for the whole curve.
- The curve stays true up to 20 kHz: bells near the top are not squashed.
- No added delay, except while a linear phase dot is on (88 ms at 48 kHz, reported to the DAW).

## Install
One zip for all systems. Linux: open the `linux` folder and double click `PurrrEQ-Setup`. Windows: run the `.exe`. macOS: open the `.pkg`. Details, removing and the "unknown publisher" warning: `INSTALL.txt`. Works offline.

## Build
`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build` (JUCE is fetched by CMake). Playable mockup with the same engine: `docs/mockup/index.html`. `engine_test` measures curves, dynamics, unwanted tones and clicks, and checks that the plugin and the mockup sound the same.

## Privacy and licence
No telemetry, no network, no data collected. AGPL-3.0-or-later; the logo is not included, see LOGO.txt. Fonts: Barlow Condensed and JetBrains Mono (OFL).

This repository does not take issues or pull requests. You are welcome to fork it. Support: https://ko-fi.com/studio87
