# Building

*[Deutsche Fassung](BUILDING.de.md)*

## Requirements

- Qt 6.10 or later (used: 6.12.0 and 6.12.1) with the modules Core, Gui, Widgets, Multimedia and Concurrent; SVG is optional
- A C++ compiler; used under Windows: MinGW-w64 15.1 as supplied with Qt
- Git

## Windows, Qt Creator

1. **Set the environment variable `QTDIR`** to the Qt kit, e.g. `C:\Qt\6.12.1\mingw_64`. The build copies a Qt library from `%QTDIR%\bin`.
2. **Fetch the libraries** by running these four scripts in the project folder. Each script first deletes the existing folder of its library.

   | Script | Library | Source | Target folder |
   |---|---|---|---|
   | `setup_libuv_libuv.bat` | libuv 1.10.0 | github.com/libuv/libuv | `thirdparty/libuv/libuv` |
   | `setup_opencor_qwt.bat` | Qwt 6.2.0 | github.com/opencor/qwt | `thirdparty/qwt-lib` |
   | `setup_tp3_tp3log.bat` | tp3log | gitlab.com/tp3/tp3log | `thirdparty/tp3log` |
   | `setup_tp3_qtmidi.bat` | qtmidi | gitlab.com/tp3/qtmidi | `qtmidi` |

   FFTW 3.3.11 is already included. Qwt needs the project file `qwt-lib.pro`, which the script copies from `thirdparty/qwt-lib-pro`.
3. **Build and install MIDI support first:** open `qtmidi/qtmidi.pro`, build it and run the `install` step.
4. **Build the program:** open `entropypianotuner.pro`, run *qmake* and build.

After changes to the core or to an algorithm, run *qmake* again and rebuild everything, because the algorithms are separate libraries that depend on the core.

`build_project.bat` and `build_qtmidi.bat` are meant for Visual Studio 2022 with Qt 6.10.2 and contain fixed paths that need to be adapted.

## Other platforms

The `.bat` files run under Windows only. Under Linux and macOS, `sh setup_dependencies.sh` fetches the same libraries.

There is no confirmed build of this fork for Linux, macOS or Android yet. Known obstacles:

- Outside Windows, the build looks for Qwt in `thirdparty/qwt-lib` of the build folder, but Qwt 6.2.0 places its library in the subfolder `lib`.
- Under Linux, Qwt, FFTW and libuv installed on the system are used if they are found.
- Under macOS and iOS, building qtmidi stops with "Midi not supported". The version fetched (3ac5ac2) includes MIDI for Windows, Linux and Android only.
- Under Linux, note that file names are case-sensitive: `modules/algorithms/humantunersa` contains `humanTunerSA.pro`, but `humantunersa.pro` is expected.

## Translations

Texts of the user interface are in `translations/*.ts`. The program loads the compiled `.qm` files, which the build does **not** create. After changing texts, run `lrelease`. The files `qt_xx.qm` contain the texts of Qt itself, such as "Cancel". They are copies of `qtbase_xx.qm` from the Qt distribution and should be replaced after changing to a new major version of Qt. Texts of the algorithms are in the XML file of each algorithm.

## Adding an algorithm

See `modules/algorithms/readme.txt`.
