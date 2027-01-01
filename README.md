# Entropy Tuner (Qt 6)

*[Deutsche Fassung](README.de.md)*

The Entropy Tuner is free software for tuning pianos. Up to version 2.4.0 it was called Entropy Piano Tuner. For the entropy tuning it records every key of a piano and computes a tuning that fits this particular instrument. It does so by minimising the entropy of the combined spectrum of all keys. The standard tunings also work with few recordings or none at all. The more keys are recorded, the more closely the stretch follows your own piano. The program then guides you through tuning, key by key.

This project is an independent continuation of the Entropy Piano Tuner by Haye Hinrichsen and Christoph Wick. It is based on the Qt 6 port [smcoppola/Entropy-Piano-Tuner-Qt6](https://github.com/smcoppola/Entropy-Piano-Tuner-Qt6). It adds new calculation methods, a revised user interface and bug fixes.

![Main window in Tune mode](docs/images/main-window.png)

## What this project adds

**Calculation**
- **Human Tuner (simulated annealing):** one cooling run over all keys followed by a systematic search, with adjustable cooling speed, start temperature and tolerance model
- **Entropy minimizer:** two additional modes, *Staged tuning* (temperament first) and *Systematic search* (no random numbers, always the same result)
- **Standard tunings:** classical tunings without a search for the smallest entropy, with selectable stretch (6:3, 4:2, 2:1, 3:1) and ten temperaments; the entropy is displayed for comparison
- **Pianos far out of tune:** *Measure pitch* uses A4 to find out how far the piano is off. You can then choose a target and tune roughly without recordings
- Limits around the initial curve that keep keys from settling a semitone away
- Much shorter computing time for both algorithms: only the changed part of the entropy is computed, own fast logarithm, no artificial pauses. Examples are given under [Computing time](#computing-time)
- Run time and three figures describing the tuning curve: fifths, octaves, roughness, for comparison also for the recorded state

**User interface**
- Algorithm dialog stays open during the calculation (*Apply*) and shows entropy, temperature and current stage
- Progress bar and stage display for simulated annealing
- Cent scale on both sides of the tuning curve, range ±60, ±75 or ±100 cents
- Microphone muted at program start, switched on for recording and tuning
- Explanations of the parameters are wrapped onto several lines
- A click on a key shows its recorded spectrum (blue) and the same spectrum shifted to the computed pitch (red)
- Optional overtone view of the spectrum: the fundamental of the key at the left, numbered lines at its multiples, so that overtones of high keys and the inharmonicity become visible
- Large tuning indicator: key, direction, deviation in cents and Hz, with spectral display and stroboscope at the same time
- While tuning, noises such as coughing or knocking usually no longer change the measured value
- *Quality* bar in green, yellow and red while recording, hints about disturbing noises, conspicuous pitches and strings of a key at different pitches
- *Graphs* window with the same colours as the main window
- Log viewer that includes the messages of the algorithms
- Ten languages: de, en, es, fr, it (new), ko, pl, pt, ru, zh

**Technology**
- Qt 6, FFTW 3.3.11, `qmake`
- Input device and sampling rate can be selected again; initialisation of the audio player fixed
- Level meter returns to zero when the microphone is switched off
- The *Off* mark of the level meter is fixed, and a recording takes at least 3 and at most 20 seconds
- A red message tells when and why a recording has not been saved
- Protection against wrong recordings: coughing or knocking is usually discarded, and flat keys are compared with the neighbouring keys already recorded

All changes are listed in the [CHANGELOG](CHANGELOG).

## Computing time

Measured with the Human Tuner (simulated annealing) on a Windows laptop:

| State | Start temperature 0.1 | Start temperature 0.5 |
|---|---|---|
| before the changes | 26.3 s | 25.9 s |
| without pauses, smoothing with a table of weights | 14.7 s | 15.4 s |
| own logarithm in addition (version 2.2.0) | **6.4 s** | **6.5 s** |
| Entropy, the same in all three states | 6.42802 | 6.40600 |

Conditions: one piano recording, cooling speed Medium, seed 91, still without the narrower limit from A6 upwards, one calculation each, read from the *Run time* field. Other computers and pianos will give other times.

Why it is faster is explained in [ALGORITHMS.md, section 1.4](docs/ALGORITHMS.md#14-why-the-calculation-has-become-faster). More measurements, including the Entropy minimizer, are in [section 6](docs/ALGORITHMS.md#6-measurements) there.

## Documentation

| | English | Deutsch |
|---|---|---|
| User guide and technical documentation (PDF) | [PDF](docs/Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf) | [PDF](docs/Entropy_Piano_Tuner_Qt6_Dokumentation-DE.pdf) |
| Algorithms | [ALGORITHMS.md](docs/ALGORITHMS.md) | [ALGORITHMS.de.md](docs/ALGORITHMS.de.md) |
| Android app, short guide | [ANDROID.md](docs/ANDROID.md) | [ANDROID.de.md](docs/ANDROID.de.md) |
| Building | [BUILDING.md](BUILDING.md) | [BUILDING.de.md](BUILDING.de.md) |

## Download

For Windows (64 bit), the program is offered as a ZIP file under [Releases](https://github.com/WMuellner/Entropy-Piano-Tuner-Qt6-with-simulated-annealing/releases). Extract it completely and start `entropypianotuner.exe`; Qt does not need to be installed. For Android phones there is an APK file from version 2.6.1 on, see [ANDROID.md](docs/ANDROID.md). On other systems, build the program yourself.

## Quick start

1. Enter the number of keys, concert pitch and piano type (F9).
2. **Only if the piano is far out of tune:** first choose *Tools → Measure pitch* (button with the tuning fork) and strike A4. Otherwise the keys are recognised wrongly or not at all.
3. *Record*: play every key separately and in order (fewer are enough for the standard tunings), with only one string per note sounding. A measurement or condenser microphone with a frequency response as flat as possible is recommended.
4. *Calculate*: choose an algorithm and start.
5. *Tune*: bring key after key to the computed pitch.

Tuning a piano requires practice, and mistakes can damage strings and instrument. Use the program at your own risk.

## Building

Required: **Qt 6.10 or later** (used: 6.12.0 and 6.12.1) and a C++ compiler; under Windows, MinGW-w64 15.1 as supplied with Qt was used.

The libraries Qwt and qtmidi are not part of this repository. The setup scripts in the main folder fetch them; FFTW is included. See [BUILDING.md](BUILDING.md).

## Platforms

The extensions of this project were built and used under **Windows** (Qt 6.12, MinGW-w64). The original project also supports other platforms, but apart from Android there is no confirmed build of this continuation for them yet. The Android app has so far been tried on a Samsung Galaxy A52 with Android 14, see [ANDROID.md](docs/ANDROID.md).

## Known limitations

See [ALGORITHMS.md](docs/ALGORITHMS.md#7-known-limitations).

## Origin and licence

Copyright 2016 Haye Hinrichsen, Christoph Wick. Extensions of this project: 2026, Walter Müllner (based on Haye Hinrichsen).

Scientific basis of the method: Haye Hinrichsen, [Entropy-based Tuning of Musical Instruments](https://arxiv.org/abs/1203.5101), arXiv:1203.5101, Revista Brasileira de Ensino de Física 34 (2), 2012.

Licensed under the **GNU General Public License, version 3 or later**, see [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT). There is no warranty. Third-party components are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
