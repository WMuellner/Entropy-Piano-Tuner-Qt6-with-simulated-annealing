# Entropy Piano Tuner (Qt6 Fork with Improvements)

![Qt](https://shields.io)
![Platform](https://shields.io)
![License](https://shields.io)

This is a fork of the [Entropy-Piano-Tuner-Qt6](https://github.com) port, updated to support **FFTW 3.3.11** with `qmake` and enhanced with new tuning algorithms, UI improvements, and bug fixes.

> **Documentation:** Detailed technical documentation covering the Simulated Annealing algorithm (`HumanTunerSA`), Staged Tuning (`EntropyMinimizer`), and UI/audio enhancements is available directly on GitHub in [docs/ALGORITHMS.md](docs/ALGORITHMS.md) or as a formatted PDF with screenshots in [docs/Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf](docs/Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf).

## Key Changes in this Fork

- **New Simulated Annealing Algorithm (`HumanTunerSA`):** Multi-stage optimization featuring automatic initial temperature calibration, temperature-coupled step sizes, adaptive reheating, dual cubic bounding envelopes, and selectable tolerance models (*Strict*, *Human Tuner*, *Wide*).
- **Staged Tuning (`EntropyMinimizer`):** Added a *Staged tuning (temperament first)* option to the classic algorithm to establish the central temperament (D4–E5) first before tuning bass and treble and performing a final global pass.
- **Non-Modal Algorithm Dialog & Live Monitoring:** Added an **Apply** button to the algorithm settings dialog (*Info of algorithm*) so parameters can be updated without closing the window, allowing real-time monitoring of entropy, temperature, and the active optimization stage during calculation.
- **Full Multi-Language Support:** Localized all new algorithms, parameters, descriptions, and stage indicators across all 9 supported languages (`de`, `en`, `es`, `fr`, `ko`, `pl`, `pt`, `ru`, `zh`).
- **Audio API & Settings Fixes:** Restored device and sampling rate configuration under *Options -> Audio* and fixed initialization issues with the audio player.
- **Microphone Input Level Meter:** Fixed an issue where the level meter froze at its last value upon deactivation instead of resetting to zero.
- **Updated FFT Algorithms:** Integrated [FFTW 3.3.11](https://fftw.org) and renamed the subfolder in `thirdparty/fftw3` accordingly.
- **Tuning Curve Display & Scaling:** Added cent scales on both sides of the tuning curve and an option in *Options -> Environment* to scale the vertical range between **±60**, **±75**, or **±100 cents**.

## Prerequisites
- **Qt 6.10+** (specifically tested with **Qt 6.12.0 / 6.12.1**)
- **Embedded MinGW compiler environment** (e.g., MinGW-w64 15.1 included with Qt 6.12)

## External Dependencies
This project relies on several third-party libraries located in the `thirdparty/` directory:
- **Qwt:** Used for high-quality plotting.
- **FFTW3:** Used for Fast Fourier Transforms.
- **libuv:** Used for asynchronous I/O.
- **qtmidi:** Provides MIDI support (maintained as a submodule/local copy).

## Windows Build Instructions

1. **Fetch Dependencies:**
   Run the four `setup_xxx.bat` files to download and set up the three `./thirdparty/...` packages and the `./qtmidi` package:
   - `./thirdparty/libuv/libuv`
   - `./thirdparty/qwt-lib`
   - `./thirdparty/tp3log`
   - `./qtmidi`

2. **Build the MIDI Dependency:**
   Open `./qtmidi/qtmidi.pro` in Qt Creator and build the project.

3. **Build the Main Project:**
   Open the main project file `./entropypianotuner.pro` in Qt Creator and build the application.

The compiled binaries will be located in your configured build output directory.

## License
This project is licensed under the **GNU General Public License v3.0 (GPLv3)**, following the original Entropy Piano Tuner project. See the `LICENSE` or `gpl_v3.md` file in the repository for details.
