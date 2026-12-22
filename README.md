# Entropy Piano Tuner (Fork from Qt6 with approvements, simulated annealing process, and upgrade to FFTW3.3.11)

This is a fork of the Entropy Piano Tuner project, updated to support **FFTW 3.3.11** with oignial cmake within Qt 6.20

## Information
This fork was taken from the QT6 port at https://github.com/smcoppola/Entropy-Piano-Tuner-Qt6

## Key Changes in this Fork (simulated annealing algorithm)
This version of the project has added a new optimization algorithm based on the 'simulated annealing' process.

- **Addition of a new simulated annealing process:** automatic tuning of start temperature and adaption during re-heating process
- **Audio API Updates**: Correction of some initialization issues with the audio player
- **adding of newest FFT algorithms:** included FFT 3.3.11 from https://www.fftw.org/download.html, with original cmake environment embedded into qmake.

- **Encoding**: Removed dependencies on `QTextCodec` as Qt 6 defaults to UTF-8.
- **Modern Regex**: Migrated from `QRegExp` to `QRegularExpression`.
- **Dependency Updates**: Compatible with **Qwt 6.2+**, **FFTW3**, and **libuv**.

## Building

### Prerequisites
- **Qt 6.10+** (specifically tested with 6.21.0)
- **embedded MingW compierenvironmentQt 6.10+** (specifically tested with 6.21.0)


### Windows Build Instructions
A automated build script is provided to simplify the process:

1.  **Build MIDI Dependency**:
    ```powershell
    .\build_qtmidi.bat
    ```
2.  **Build Main Project**:
    ```powershell
    .\build_project.bat
    ```

The compiled binaries will be located in the `bin/` directory.

### External Dependencies
This project uses several third-party libraries located in the `thirdparty/` directory:
- **Qwt**: Used for high-quality plotting.
- **FFTW3**: Used for Fast Fourier Transforms.
- **libuv**: Used for asynchronous I/O.
- **qtmidi**: MIDI support (maintained as a submodule/local copy).

## Deployment
To create a standalone deployment of the application:
1. Ensure the project is built in Release mode.
2. Run the `windeployqt` tool on the generated `bin/entropypianotuner.exe`.
3. Manually include `core.dll`, `fftw3.dll`, and the `algorithms/` folder in your deployment directory.