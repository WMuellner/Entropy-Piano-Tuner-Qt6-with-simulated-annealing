# Entropy Tuner auf Android

*[English version](ANDROID.md)*

Diese Kurzanleitung beschreibt nur, was auf dem Handy anders ist als am PC. Wie man ein Klavier aufnimmt, berechnet und stimmt, was die Stimmverfahren tun und was die Anzeigen bedeuten, steht im [Handbuch (PDF)](Entropy_Piano_Tuner_Qt6_Dokumentation-DE.pdf).

## 1. Voraussetzungen und Installation

- **Android 9 bis 17.** Ausprobiert ist die App bisher auf einem Samsung Galaxy A52 mit Android 14.
- Die angebotene APK-Datei ist für Geräte mit **64-Bit-ARM-Prozessor** (arm64-v8a).
- Die App läuft nur im **Querformat**.

So installiert man die App:

1. Die Datei `EntropyTuner-Qt6-v…-Android-arm64.apk` von der Seite [Releases](https://github.com/WMuellner/Entropy-Piano-Tuner-Qt6-with-simulated-annealing/releases) am Handy herunterladen oder vom PC auf das Handy kopieren. Dann die Datei antippen.
2. Weil sie nicht aus einem App-Store kommt, fragt Android einmal, ob Apps aus dieser Quelle installiert werden dürfen. Das muss man erlauben.
3. Die App *Entropy Tuner* starten. Wenn sie nach dem **Mikrofon** fragt, die Berechtigung erteilen. Ohne sie kann die App weder aufnehmen noch beim Stimmen messen.

Google führt ab Januar 2027 [schrittweise](https://developer.android.com/blog/posts/android-developer-verification-2027) eine Prüfung der Entwickler-Registrierung für alle Bezugsquellen von Apps ein. Android kann dann für nicht registrierte Apps zusätzliche Schritte bei der Installation verlangen.

Die Lizenzen der enthaltenen Bestandteile stehen auf der Seite Releases in einer eigenen Datei, `EntropyTuner-Qt6-v…-Android-Licenses.zip`.

## 2. Der Bildschirm

| Wo | Was |
|---|---|
| **Oben** | Symbole wie am PC, eine Diskette für *Speichern*, eine Diskette mit Stift für *Speichern als*. Daneben steht der Name der offenen Datei mit einem Zeichen für ungespeicherte Änderungen. Ganz rechts ist das Menü (drei Striche) mit *Datei*, *Werkzeuge*, *Hilfe* und *Beenden* |
| **Links** | Betriebsarten *Inaktiv*, *Aufnahme*, *Berechnen*, *Stimmen* |
| **Mitte** | Pegelanzeige mit den Knöpfen für Mikrofon und Lautsprecher, darunter Stimmkurve und Klaviatur |

Die **Zurück-Taste** von Android schließt Dialoge und Menüs.

## 3. Dateien öffnen und speichern

Klavierdateien haben wie am PC die Endung `.ept`, man kann sie in beide Richtungen austauschen. Die App zeigt sie in einer eigenen Liste.

**Einmal am Anfang: den Ordner erlauben.** Android gibt einer App den Zugriff auf einen Ordner erst, wenn man ihn einmal bestätigt.

1. Auf *Öffnen* tippen, dann auf **Ordner wählen...**
2. Android schlägt den Ordner **EntropyTuner** im Ordner *Documents* vor. Diesen Ordner bestätigen.
3. Danach stehen die Dateien aus diesem Ordner in der Liste. Die Erlaubnis bleibt bestehen, bis man die App deinstalliert.

**Dateien vom PC auf das Handy bringen:** Handy mit dem USB-Kabel verbinden, am Handy die Dateiübertragung erlauben und die `.ept`-Dateien in den Ordner **Documents/EntropyTuner** kopieren.

| Was | Wie |
|---|---|
| **Öffnen** | Datei antippen, dann *Öffnen*. Doppelt tippen geht auch |
| **Speichern** | Bei einer vorhandenen Datei fragt die App, ob sie überschrieben werden soll. Ein neues Klavier fragt nach dem Namen |
| **Speichern als** | Namen eingeben oder eine vorhandene Datei antippen, um ihren Namen zu übernehmen |
| **Löschen** | Auf das Symbol rechts neben der Datei tippen und die Rückfrage bestätigen |
| **Anderer Ort...** | Öffnet das Auswahlfenster von Android, zum Beispiel für Dateien in *Downloads* |

Öffnen und Speichern brauchen bei großen Dateien einen Moment. Beim Speichern erscheint *Datei wird gespeichert...* und danach kurz *Datei gespeichert*.

## 4. Eine Taste auswählen

Auf der kleinen Klaviatur sind die Tasten zu schmal für den Finger. Deshalb öffnet ein Tipp darauf eine **große Ansicht** mit etwa zehn beschrifteten Tasten.

| Bewegung | Wirkung |
|---|---|
| Wischen | Ausschnitt verschieben |
| Einmal tippen | Taste auswählen |
| Dieselbe Taste noch einmal tippen | Taste fest wählen (dunkelrot), falls das Programm sie falsch erkennt |
| Ein drittes Mal tippen | Auswahl aufheben |
| X | Große Ansicht schließen |

Ein rotes Kreuz auf der Taste heißt wie am PC: noch nicht aufgenommen. Nimmt man alle Tasten der Reihe nach auf, wandert die Auswahl von selbst mit, und man braucht die große Ansicht nicht.

## 5. Zahlen eingeben

Ein Tipp auf ein Zahlenfeld, zum Beispiel den Kammerton im Klavierdatenblatt, öffnet einen **Ziffernblock**. Die erste Ziffer ersetzt die alte Zahl. Unter dem Eingabefeld steht der erlaubte Bereich. Mit *OK* wird die Zahl übernommen.

## 6. Aufnehmen

- Mit dem **Mikrofonknopf** unter der Pegelanzeige schaltet man das Mikrofon aus und ein. Durchgestrichen heißt aus, in der Pegelanzeige steht dann *Mikrofon aus*. Eine laufende Aufnahme wird dabei verworfen.
- Das Handy so hinlegen, dass sein Mikrofon frei ist, möglichst nah an den Saiten.
- Das eingebaute Mikrofon reicht zum Ausprobieren. Warum ein Messmikrofon besser ist, steht im Handbuch in Abschnitt 8.6.
- Reihenfolge der Tasten, Dauer einer Aufnahme und die roten Meldungen: Handbuch, Abschnitt 8.2.

## 7. Berechnen

Die Berechnung läuft wie am PC. Zwei Dinge sind anders:

- Die Stimmkurve wird während der Berechnung höchstens alle zwei Sekunden neu gezeichnet, weil das Zeichnen auf dem Handy viel Zeit kostet. Das Ergebnis hängt davon nicht ab.
- **Info** öffnet den Algorithmus-Dialog über den ganzen Bildschirm. Solange er offen ist, wird die Kurve nicht gezeichnet, die Werte im Dialog laufen weiter.

Am Ende zeigt eine Meldung die Kennzahlen für *Berechnet* und *Aufnahme* nebeneinander. Was sie bedeuten, steht im Handbuch in Abschnitt 7.

## 8. Stimmen

Beim Stimmen zeigt das Handy **keine Stimmkurve**, damit die Anzeige groß genug ist. Links stehen dafür zwei Schalter:

| Schalter | Anzeige |
|---|---|
| **Spektrum** | Lage des Tones neben dem Ziel, 50 Cent nach jeder Seite |
| **Stroboskop** | Wandernde Streifen. Stehen sie still, stimmt der Ton |

Man kann beide zusammen oder nur eine Anzeige benutzen. Eine bleibt immer an. Taste, Pfeil und Abweichung in Cent und Hz sind immer zu sehen. Wie man die Anzeigen liest, steht im Handbuch in Abschnitt 8.4.

## 9. Was noch nicht geprüft ist

- Das Stimmen eines ganzen Klaviers mit dem Handy
- Dateien über *Teilen* weitergeben
- Klaviaturen und Geräte über USB-MIDI
- Andere Handys und Tablets als das Galaxy A52, andere Versionen als Android 14

## Lizenz

Der Entropy Tuner steht unter der **GNU General Public License, Version 3 oder später**, ohne jede Gewährleistung. Der [Quellcode](https://github.com/WMuellner/Entropy-Piano-Tuner-Qt6-with-simulated-annealing) ist frei zugänglich. Herkunft und Autoren stehen in der [README](../README.de.md#herkunft-und-lizenz).

Klavierstimmen erfordert Übung, und falsches Vorgehen kann Saiten und Instrument beschädigen. Die Benutzung geschieht auf eigene Gefahr.
