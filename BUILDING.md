# Building

*[Deutsche Fassung](BUILDING.de.md)*

## Requirements

- Qt 6.10 or later (used: 6.12.0 and 6.12.1) with the modules Core, Gui, Widgets, Multimedia and Concurrent; SVG is optional
- A C++ compiler; used under Windows: MinGW-w64 15.1 as supplied with Qt
- Git

## Windows, Qt Creator

1. **Set the environment variable `QTDIR`** to the Qt kit, e.g. `C:\Qt\6.12.1\mingw_64`. The build copies a Qt library from `%QTDIR%\bin`.
2. **Fetch the libraries** by running these two scripts in the project folder. Each script first deletes the existing folder of its library.

   | Script | Library | Source | Target folder |
   |---|---|---|---|
   | `setup_opencor_qwt.bat` | Qwt 6.2.0 | github.com/opencor/qwt | `thirdparty/qwt-lib` |
   | `setup_tp3_qtmidi.bat` | qtmidi | gitlab.com/tp3/qtmidi | `qtmidi` |

   FFTW 3.3.11 is already included. Qwt needs the project file `qwt-lib.pro`, which the script copies from `thirdparty/qwt-lib-pro`.
3. **Build and install MIDI support first:** open `qtmidi/qtmidi.pro`, build it and run the `install` step.
4. **Build the program:** open `entropypianotuner.pro`, run *qmake* and build.

After changes to the core or to an algorithm, run *qmake* again and rebuild everything, because the algorithms are separate libraries that depend on the core.

`build_project.bat` and `build_qtmidi.bat` are meant for Visual Studio 2022 with Qt 6.10.2 and contain fixed paths that need to be adapted.

## Android, Qt Creator under Windows

The build of version 2.5.0 with Qt 6.12.1 for Android (arm64-v8a) and JDK 21 under Windows is confirmed. The app starts on a Samsung Galaxy A52 with Android 14. Other processor variants have not been checked.

1. **Fetch the libraries** as in step 2 above. For Android, qtmidi and Qwt are built together with the app, the separate step 3 is not needed.
2. Open `entropypianotuner.pro` and select the kit **Android arm64-v8a** and the configuration **Release**. Each kit has its own build folder, so the Windows build is kept.
3. **Set up the signature**, because Android does not install an unsigned release app: *Projects → Build → Build Android APK → Details*, select or create a keystore there and enable signing. Keep the keystore outside the project folder and never publish it. A new version can only be installed over the old one if it is signed with the same keystore.
4. Run *qmake* and build. The first build takes longer, because FFTW and Qwt are built as well.
5. Connect the phone with USB debugging switched on and run the program. Or copy the finished file to the phone and open it there. It is in the build folder at `app/android-build/build/outputs/apk/release/android-build-release-signed.apk`.

- If the build stops with "duplicate class: QAndroidMidiInterface", delete the old Android build folder and build again.
- The path to the project folder should be short. The build creates long file names, and Windows normally allows at most 260 characters.

[docs/ANDROID.md](docs/ANDROID.md) describes what is different in the app compared with the PC.

## Other platforms

The `.bat` files run under Windows only. Under Linux and macOS, `sh setup_dependencies.sh` fetches the same libraries.

There is no confirmed build of this project for Linux or macOS yet. Known obstacles:

- Under Linux and macOS, the build looks for Qwt in `thirdparty/qwt-lib` of the build folder, but Qwt 6.2.0 places its library in the subfolder `lib`.
- Under Linux, Qwt and FFTW installed on the system are used if they are found.
- Under macOS and iOS, building qtmidi stops with "Midi not supported". The version fetched (3ac5ac2) includes MIDI for Windows, Linux and Android only.

## Translations

Texts of the user interface are in `translations/*.ts`. The program loads the compiled `.qm` files, which the build does **not** create. After changing texts, run `lrelease`. The files `qt_xx.qm` contain the texts of Qt itself, such as "Cancel". They are copies of `qtbase_xx.qm` from the Qt distribution and should be replaced after changing to a new major version of Qt. Texts of the algorithms are in the XML file of each algorithm.

## Adding an algorithm

See `modules/algorithms/readme.txt`.
