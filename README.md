# Entropy Piano Tuner (Qt6 Fork with Improvements)

![Qt](https://shields.io)
![Platform](https://shields.io)
![License](https://shields.io)

This is a fork of the [Entropy-Piano-Tuner-Qt6](https://github.com) port, updated to support **FFTW 3.3.11** with `qmake` and enhanced with new tuning features.

## Key Changes in this Fork (Simulated Annealing Algorithm)
This version introduces a new optimization algorithm based on the **simulated annealing** process.

- **New Simulated Annealing Algorithm:** Automatic tuning of the initial temperature and adaptive adjustment during the reheating process.
- **Audio API Updates:** Fixed initialization issues with the audio player.
- **Microphone Input Level Meter:** Fixed an issue where the level meter froze at its last value upon deactivation instead of resetting to zero.
- **Updated FFT Algorithms:** Integrated [FFTW 3.3.11](https://fftw.org) and renamed the subfolder in `thirdparty/fftw3` accordingly.
- **Tuning Curve Display:** Added a cent scale on both sides of the tuning curve.
- **Tuning Curve Scaling:** Added an option in the global settings to scale the tuning curve between +100/-100, +75/-75, or +60/-60 cents.
- **Staged Tuning:** Added "staged tuning" to the original algorithm, allowing the user to set the temperament (D4–E5) first before tuning all remaining keys.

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
