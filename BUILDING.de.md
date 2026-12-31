# Bauanleitung

*[English version](BUILDING.md)*

## Voraussetzungen

- Qt 6.10 oder neuer (verwendet: 6.12.0 und 6.12.1) mit den Modulen Core, Gui, Widgets, Multimedia und Concurrent; SVG ist optional
- Ein C++-Compiler; unter Windows verwendet: MinGW-w64 15.1 aus der Qt-Installation
- Git

## Windows, Qt Creator

1. **Umgebungsvariable `QTDIR`** auf das Qt-Kit setzen, z. B. `C:\Qt\6.12.1\mingw_64`. Der Bau kopiert eine Qt-Bibliothek aus `%QTDIR%\bin`.
2. **Bibliotheken holen:** diese zwei Skripte im Projektordner ausführen. Jedes Skript löscht zuerst den vorhandenen Ordner seiner Bibliothek.

   | Skript | Bibliothek | Quelle | Zielordner |
   |---|---|---|---|
   | `setup_opencor_qwt.bat` | Qwt 6.2.0 | github.com/opencor/qwt | `thirdparty/qwt-lib` |
   | `setup_tp3_qtmidi.bat` | qtmidi | gitlab.com/tp3/qtmidi | `qtmidi` |

   FFTW 3.3.11 liegt schon bei. Qwt braucht die Projektdatei `qwt-lib.pro`, die das Skript aus `thirdparty/qwt-lib-pro` kopiert.
3. **Zuerst die MIDI-Unterstützung bauen und installieren:** `qtmidi/qtmidi.pro` öffnen, bauen und den Schritt `install` ausführen.
4. **Das Programm bauen:** `entropypianotuner.pro` öffnen, *qmake* ausführen und bauen.

Nach Änderungen am Kern oder an einem Algorithmus *qmake* erneut ausführen und alles neu erstellen. Die Algorithmen sind eigene Bibliotheken, die vom Kern abhängen.

`build_project.bat` und `build_qtmidi.bat` sind für Visual Studio 2022 mit Qt 6.10.2 gedacht und enthalten feste Pfade, die man anpassen muss.

## Android, Qt Creator unter Windows

Bestätigt ist der Bau der Version 2.5.0 mit Qt 6.12.1 für Android (arm64-v8a) und JDK 21 unter Windows. Die App startet auf einem Samsung Galaxy A52 mit Android 14. Andere Prozessor-Varianten sind nicht geprüft.

1. **Bibliotheken holen** wie oben in Schritt 2. qtmidi und Qwt werden für Android zusammen mit der App gebaut, der getrennte Schritt 3 entfällt.
2. `entropypianotuner.pro` öffnen, das Kit **Android arm64-v8a** und die Konfiguration **Release** wählen. Jedes Kit hat seinen eigenen Bauordner, der Windows-Bau bleibt erhalten.
3. **Signatur einrichten**, denn Android installiert keine unsignierte Release-App: *Projekte → Erstellen → Android-APK erstellen → Details*, dort einen Keystore angeben oder anlegen und das Signieren ankreuzen. Den Keystore außerhalb des Projektordners aufheben und nie veröffentlichen. Nur mit demselben Keystore lässt sich eine neue Fassung über die alte installieren.
4. *qmake* ausführen und bauen. Der erste Bau dauert länger, weil FFTW und Qwt mitgebaut werden.
5. Das Handy mit eingeschaltetem USB-Debugging anschließen und das Programm starten. Oder die fertige Datei auf das Handy kopieren und dort öffnen. Sie liegt im Bauordner unter `app/android-build/build/outputs/apk/release/android-build-release-signed.apk`.

- Bricht der Bau mit „duplicate class: QAndroidMidiInterface“ ab, den alten Android-Bauordner löschen und neu bauen.
- Der Pfad zum Projektordner sollte kurz sein. Beim Bau entstehen lange Dateinamen, und Windows erlaubt normalerweise höchstens 260 Zeichen.

Was in der App anders ist als am PC, steht in [docs/ANDROID.de.md](docs/ANDROID.de.md).

## Andere Plattformen

Die `.bat`-Dateien laufen nur unter Windows. Unter Linux und macOS holt `sh setup_dependencies.sh` dieselben Bibliotheken.

Für Linux und macOS gibt es noch keinen bestätigten Bau dieses Projekts. Bekannte Hindernisse:

- Unter Linux und macOS sucht der Bau Qwt im Bauordner unter `thirdparty/qwt-lib`, Qwt 6.2.0 legt seine Bibliothek aber im Unterordner `lib` ab.
- Unter Linux werden Qwt und FFTW aus dem System benutzt, wenn sie dort gefunden werden.
- Unter macOS und iOS bricht der Bau von qtmidi mit „Midi not supported“ ab. Der geholte Stand (3ac5ac2) bindet MIDI nur für Windows, Linux und Android ein.

## Übersetzungen

Die Texte der Oberfläche stehen in `translations/*.ts`. Das Programm lädt die fertigen `.qm`-Dateien, die der Bau **nicht** erzeugt. Nach Textänderungen also `lrelease` ausführen. Die Dateien `qt_xx.qm` enthalten die Texte von Qt selbst, etwa „Abbrechen“. Sie sind Kopien von `qtbase_xx.qm` aus der Qt-Distribution und sollten nach dem Wechsel auf eine neue Hauptversion von Qt ersetzt werden. Die Texte der Algorithmen stehen in der XML-Datei des jeweiligen Algorithmus.

## Einen Algorithmus ergänzen

Siehe `modules/algorithms/readme.txt` (englisch).
