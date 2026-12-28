# Bauanleitung

*[English version](BUILDING.md)*

## Voraussetzungen

- Qt 6.10 oder neuer (verwendet: 6.12.0 und 6.12.1) mit den Modulen Core, Gui, Widgets, Multimedia und Concurrent; SVG ist optional
- Ein C++-Compiler; unter Windows verwendet: MinGW-w64 15.1 aus der Qt-Installation
- Git

## Windows, Qt Creator

1. **Umgebungsvariable `QTDIR`** auf das Qt-Kit setzen, z. B. `C:\Qt\6.12.1\mingw_64`. Der Bau kopiert eine Qt-Bibliothek aus `%QTDIR%\bin`.
2. **Bibliotheken holen:** diese vier Skripte im Projektordner ausführen. Jedes Skript löscht zuerst den vorhandenen Ordner seiner Bibliothek.

   | Skript | Bibliothek | Quelle | Zielordner |
   |---|---|---|---|
   | `setup_libuv_libuv.bat` | libuv 1.10.0 | github.com/libuv/libuv | `thirdparty/libuv/libuv` |
   | `setup_opencor_qwt.bat` | Qwt 6.2.0 | github.com/opencor/qwt | `thirdparty/qwt-lib` |
   | `setup_tp3_tp3log.bat` | tp3log | gitlab.com/tp3/tp3log | `thirdparty/tp3log` |
   | `setup_tp3_qtmidi.bat` | qtmidi | gitlab.com/tp3/qtmidi | `qtmidi` |

   FFTW 3.3.11 liegt schon bei. Qwt braucht die Projektdatei `qwt-lib.pro`, die das Skript aus `thirdparty/qwt-lib-pro` kopiert.
3. **Zuerst die MIDI-Unterstützung bauen und installieren:** `qtmidi/qtmidi.pro` öffnen, bauen und den Schritt `install` ausführen.
4. **Das Programm bauen:** `entropypianotuner.pro` öffnen, *qmake* ausführen und bauen.

Nach Änderungen am Kern oder an einem Algorithmus *qmake* erneut ausführen und alles neu erstellen. Die Algorithmen sind eigene Bibliotheken, die vom Kern abhängen.

`build_project.bat` und `build_qtmidi.bat` sind für Visual Studio 2022 mit Qt 6.10.2 gedacht und enthalten feste Pfade, die man anpassen muss.

## Andere Plattformen

Die `.bat`-Dateien laufen nur unter Windows. Unter Linux und macOS holt `sh setup_dependencies.sh` dieselben Bibliotheken.

Für Linux, macOS und Android gibt es noch keinen bestätigten Bau dieses Forks. Bekannte Hindernisse:

- Außerhalb von Windows sucht der Bau Qwt im Bauordner unter `thirdparty/qwt-lib`, Qwt 6.2.0 legt seine Bibliothek aber im Unterordner `lib` ab.
- Unter Linux werden Qwt, FFTW und libuv aus dem System benutzt, wenn sie dort gefunden werden.
- Unter macOS und iOS bricht der Bau von qtmidi mit „Midi not supported“ ab. Der geholte Stand (3ac5ac2) bindet MIDI nur für Windows, Linux und Android ein.
- Unter Linux zählt die Groß- und Kleinschreibung: In `modules/algorithms/humantunersa` liegt `humanTunerSA.pro`, erwartet wird `humantunersa.pro`.

## Übersetzungen

Die Texte der Oberfläche stehen in `translations/*.ts`. Das Programm lädt die fertigen `.qm`-Dateien, die der Bau **nicht** erzeugt. Nach Textänderungen also `lrelease` ausführen. Die Dateien `qt_xx.qm` enthalten die Texte von Qt selbst, etwa „Abbrechen“. Sie sind Kopien von `qtbase_xx.qm` aus der Qt-Distribution und sollten nach dem Wechsel auf eine neue Hauptversion von Qt ersetzt werden. Die Texte der Algorithmen stehen in der XML-Datei des jeweiligen Algorithmus.

## Einen Algorithmus ergänzen

Siehe `modules/algorithms/readme.txt` (englisch).
