<p align="center"><img src="packaging/icon/purrreq-256.png" width="120" alt="PurrrEQ logo"></p>

# PurrrEQ

An equaliser with everything in one window: EQ, dynamics and saturation in every band. Free and open source, by Studio 87. For Linux, Windows and macOS. No AI.

<p align="center"><img src="docs/screenshot.png" width="900" alt="PurrrEQ mockup"><br><sub>The playable mockup, with the real sound engine inside.</sub></p>

## Status
Design stage: there is no plugin to download yet. The mockup in `docs/mockup/index.html` runs the real engine in your browser: download the repo, open that file, press Play and drag. The plugin will be built from it.

## What it does
- Up to 24 bands: bell, shelves, cuts, notch, band pass and tilt. Shelves and cuts from 6 to 96 dB per octave.
- Dynamics in every bell and shelf: compress, expand, or lift quiet parts, with threshold, range, ratio, attack and release.
- Saturation in every bell and shelf: Tape, Tube, Crunch and Fold, for that range only, level matched, 4x oversampled.
- Each band on both sides, left, right, middle or sides.
- Sniff listens to your sound and suggests soft dynamic cuts where something sticks out.
- Solo a band to hunt for a tone, A/B, undo, auto gain, an amount knob for the whole curve.
- The curve stays true up to 20 kHz: bells near the top are not squashed.

## Test
`node src_mock/test.js` measures the engine: filter curves against the ideal ones, slopes, dynamics, unwanted tones of the saturation, auto gain, and wild settings.

## Privacy and licence
No telemetry, no network, no data collected. AGPL-3.0-or-later; the logo is not included, see LOGO.txt. Fonts: Barlow Condensed and JetBrains Mono (OFL).

This repository does not take issues or pull requests. You are welcome to fork it. Support: https://ko-fi.com/studio87
