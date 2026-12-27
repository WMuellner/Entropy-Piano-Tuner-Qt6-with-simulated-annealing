# Entropy Piano Tuner (Fork from Qt6 with approvements)
This is a fork of the Entropy Piano Tuner project, updated to support **FFTW 3.3.11** with qmake.

## Information
This fork was taken from the QT6 port at https://github.com/smcoppola/Entropy-Piano-Tuner-Qt6

## Key Changes in this Fork (simulated annealing algorithm)
This version of the project has added a new optimization algorithm based on the 'simulated annealing' process.

- **Added new simulated annealing algorithm:** automatic tuning of start temperature and adaption during re-heating process
- **Audio API Updates**: Correction of some initialization issues with the audio player
- **adding of newest FFT algorithms:** included FFT 3.3.11 from https://www.fftw.org/download.html, subfolder in thirdparty/fftw3 renamed accordingly.
- **TuningCurve display:** added cent scale at both sides of the tuning curve
- **TuningCurve scaling:** added scaling of tuning curve between -100/+100 o -60/+60 cents, in global options
- **Added staged tuning:** added 'staged tuning' to the original tuning algoritm to allow 'temperature' setting first (D4-E5) and then tuning of all keys

## Building

### Prerequisites
- **Qt 6.10+** (specifically tested with 6.21.0)
- **embedded MingW compierenvironmentQt 6.10+** (specifically tested with 6.21.0)

### External Dependencies
This project uses several third-party libraries located in the thirdparty/... directories:
- **Qwt**: Used for high-quality plotting.
- **FFTW3**: Used for Fast Fourier Transforms.
- **libuv**: Used for asynchronous I/O.
- **qtmidi**: MIDI support (maintained as a submodule/local copy).

### Windows Build Instructions
**1. run the 4 setup\_xxx.bat files** to get the 3 ./thirdparty/... + the ./qtmidi packages
		a) thirdparty/libuv/libuv
		b) thirdparty/qwt-lib
		c) thirdparty/tp3log
		d) midi
							
which pull the required thirdparty software from corresponding github repositories

1.  **Build MIDI Dependency**:
In Qt Creator open .\/qtmidi/qtmidi.pro and build qtmidi

**3. Build Main Project:**
In Qt Creator open main project file ./entropypianotuner.pro and build the project.
 
The compiled binaries will be located in the configured directory.

