# Third-party components / Bestandteile Dritter

| Component | Used for / Zweck | Source / Quelle | In this repository / im Repository | Licence / Lizenz |
|---|---|---|---|---|
| Qt 6 | User interface, audio / Oberfläche, Audio | https://www.qt.io | no / nein | see qt.io / siehe qt.io |
| FFTW 3.3.11 | Fourier transform / Fourier-Transformation | https://www.fftw.org | **yes / ja** (`thirdparty/fftw3`) | GPL, version 2 or later |
| Qwt 6.2.0 | Diagrams / Diagramme | https://github.com/opencor/qwt | only the adapted / nur die angepasste `qwt-lib.pro` | Qwt License 1.0 (LGPL with exceptions / mit Ausnahmen) |
| libuv 1.10.0 | Dynamic loading / dynamisches Laden | https://github.com/libuv/libuv | no / nein | MIT and others, see its LICENSE file / siehe LICENSE-Datei |
| dirent 1.21 | Listing the algorithms folder, Windows only / Algorithmen-Ordner auflisten, nur Windows | https://github.com/tronkko/dirent | **yes / ja** (`thirdparty/dirent`) | MIT |
| USB-MIDI-Driver | MIDI, Android only / nur Android | https://github.com/kshoji/USB-MIDI-Driver | no, part of qtmidi / nein, Teil von qtmidi | Apache License 2.0 |
| qtmidi | MIDI | https://gitlab.com/tp3/qtmidi | no / nein | GPLv3 |
| getMemorySize (D. R. Nadeau, modified / geändert) | Size of main memory / Größe des Arbeitsspeichers | http://NadeauSoftware.com/ | **yes / ja** (`modules/core/3rdparty/getmemorysize`) | CC BY 3.0 |

Components marked "no" are fetched from their source by the setup scripts; Qt is installed separately. / Mit „nein“ markierte Bestandteile holen die Setup-Skripte aus ihrer Quelle; Qt wird getrennt installiert.

The Windows ZIP of a release contains further files, such as the libraries of Qt, FFmpeg and the compiler. Their licences are in the folder `licenses` of the ZIP. / Das Windows-ZIP eines Release enthält weitere Dateien, etwa die Bibliotheken von Qt, FFmpeg und des Compilers. Deren Lizenzen liegen im Ordner `licenses` des ZIP.
