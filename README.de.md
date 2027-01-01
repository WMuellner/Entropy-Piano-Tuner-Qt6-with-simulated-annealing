# Entropy Tuner (Qt 6)

*[English version](README.md)*

Der Entropy Tuner ist eine freie Software zum Klavierstimmen. Bis Version 2.4.0 hieß er Entropy Piano Tuner. Für die Entropie-Stimmung nimmt er jede Taste eines Klaviers auf und berechnet daraus eine Stimmung, die zu genau diesem Instrument passt. Dazu macht er die Entropie des gemeinsamen Spektrums aller Tasten möglichst klein. Die Standard-Stimmungen gehen auch mit wenigen oder ganz ohne Aufnahmen. Je mehr Tasten aufgenommen sind, desto genauer richtet sich die Streckung nach dem eigenen Klavier. Danach führt das Programm Taste für Taste durch das Stimmen.

Dieses Projekt entwickelt den Entropy Piano Tuner von Haye Hinrichsen und Christoph Wick eigenständig weiter. Grundlage ist die Qt-6-Portierung [smcoppola/Entropy-Piano-Tuner-Qt6](https://github.com/smcoppola/Entropy-Piano-Tuner-Qt6). Neu sind Rechenverfahren, eine überarbeitete Bedienoberfläche und Fehlerbehebungen.

![Hauptfenster in der Betriebsart Stimmen](docs/images/main-window.png)

## Was dieses Projekt ergänzt

**Berechnung**
- **Klavierstimmer-Modus** (Human Tuner, simulierte Abkühlung): eine Abkühlung über alle Tasten und danach eine systematische Suche, mit einstellbarer Abkühlungsgeschwindigkeit, Starttemperatur und Toleranz
- **Entropieminimierer** (Entropy minimizer): zwei zusätzliche Betriebsweisen, *Mehrstufiges Stimmen* (Staged tuning, zuerst die Temperierung) und *Systematische Suche* (Systematic search, ohne Zufall, immer dasselbe Ergebnis)
- **Standard-Stimmungen** (Standard tunings): klassische Stimmungen ohne Entropiesuche, mit wählbarer Streckung (6:3, 4:2, 2:1, 3:1) und zehn Temperierungen; die Entropie wird zum Vergleich angezeigt
- **Stark verstimmte Klaviere:** *Tonhöhe messen* (Measure pitch) bestimmt mit A4, wie weit das Klavier danebenliegt. Danach kann man ein Ziel wählen und ohne Aufnahmen grob stimmen
- Grenzen um die Startkurve, damit keine Taste einen Halbton daneben einrastet
- Deutlich kürzere Rechenzeit bei beiden Algorithmen: Die Entropie wird nur im geänderten Teil berechnet, eigener schneller Logarithmus, keine künstlichen Pausen. Beispiele stehen unter [Rechenzeit](#rechenzeit)
- Laufzeit und drei Kennzahlen der Stimmkurve: Quinten, Oktaven, Unruhe, zum Vergleich auch für den aufgenommenen Zustand

**Bedienoberfläche**
- Der Algorithmus-Dialog bleibt während der Berechnung offen (*Anwenden*, englisch Apply) und zeigt Entropie, Temperatur und aktuelle Phase
- Fortschrittsbalken und Phasenanzeige für die simulierte Abkühlung
- Erklärungen zu den Parametern werden auf mehrere Zeilen umbrochen
- Cent-Skala auf beiden Seiten der Stimmkurve, Bereich ±60, ±75 oder ±100 Cent
- Mikrofon beim Start stumm, eingeschaltet zum Aufnehmen und Stimmen
- Ein Klick auf eine Taste zeigt ihr aufgenommenes Spektrum (blau) und dasselbe Spektrum, auf die berechnete Tonhöhe verschoben (rot)
- Wählbare Obertöne-Ansicht des Spektrums: Grundton der Taste links, nummerierte Linien bei seinen Vielfachen. So werden Obertöne hoher Tasten und die Inharmonizität sichtbar
- Große Stimmanzeige: Taste, Richtung, Abweichung in Cent und Hz, dazu Spektralanzeige und Stroboskop gleichzeitig
- Beim Stimmen ändern Geräusche wie Husten oder Klopfen den Messwert meist nicht mehr
- Balken *Qualität* beim Aufnehmen in Grün, Gelb und Rot, Hinweise auf Störgeräusche, auffällige Tonhöhen und verschieden hohe Saiten einer Taste
- Fenster *Graphen* (Graphs) mit denselben Farben wie im Hauptfenster
- Protokollanzeige, die auch die Meldungen der Algorithmen enthält
- Zehn Sprachen: de, en, es, fr, it (neu), ko, pl, pt, ru, zh

**Technik**
- Qt 6, FFTW 3.3.11, `qmake`
- Eingabegerät und Abtastrate sind wieder auswählbar, der Start der Audioausgabe ist korrigiert
- Die Pegelanzeige geht auf null zurück, wenn das Mikrofon ausgeschaltet wird
- Die Marke *Off* der Pegelanzeige steht fest, und eine Aufnahme dauert mindestens 3 und höchstens 20 Sekunden
- Eine rote Meldung sagt, wenn und warum eine Aufnahme nicht gespeichert wurde
- Schutz vor falschen Aufnahmen: Husten oder Klopfen wird meist verworfen, und zu tiefe Tasten werden mit den schon aufgenommenen Nachbartasten verglichen

Alle Änderungen stehen im [CHANGELOG](CHANGELOG) (englisch).

## Rechenzeit

Gemessen im Klavierstimmer-Modus (Human Tuner) auf einem Windows-Laptop:

| Stand | Starttemperatur 0,1 | Starttemperatur 0,5 |
|---|---|---|
| vor den Änderungen | 26,3 s | 25,9 s |
| ohne Pausen, Glätten mit Gewichtstabelle | 14,7 s | 15,4 s |
| zusätzlich mit eigenem Logarithmus (Version 2.2.0) | **6,4 s** | **6,5 s** |
| Entropie, bei allen drei Ständen gleich | 6,42802 | 6,40600 |

Bedingungen: eine Klavieraufnahme, Abkühlungsgeschwindigkeit Mittel, Startwert 91, noch ohne die engere Grenze ab A6, je eine Berechnung, abgelesen im Feld *Laufzeit*. Auf anderen Rechnern und Klavieren ergeben sich andere Zeiten.

Warum es schneller geht, erklärt [ALGORITHMS.de.md, Abschnitt 1.4](docs/ALGORITHMS.de.md#14-warum-die-berechnung-schneller-geworden-ist). Weitere Messwerte, auch zum Entropieminimierer, stehen dort in [Abschnitt 6](docs/ALGORITHMS.de.md#6-messwerte).

## Dokumentation

| | Deutsch | English |
|---|---|---|
| Anleitung und technische Dokumentation (PDF) | [PDF](docs/Entropy_Piano_Tuner_Qt6_Dokumentation-DE.pdf) | [PDF](docs/Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf) |
| Algorithmen | [ALGORITHMS.de.md](docs/ALGORITHMS.de.md) | [ALGORITHMS.md](docs/ALGORITHMS.md) |
| Android-App, Kurzanleitung | [ANDROID.de.md](docs/ANDROID.de.md) | [ANDROID.md](docs/ANDROID.md) |
| Bauanleitung | [BUILDING.de.md](BUILDING.de.md) | [BUILDING.md](BUILDING.md) |

## Download

Für Windows (64 Bit) gibt es das Programm als ZIP-Datei unter [Releases](https://github.com/WMuellner/Entropy-Piano-Tuner-Qt6-with-simulated-annealing/releases). ZIP vollständig entpacken und `entropypianotuner.exe` starten; Qt muss nicht installiert sein. Für Android-Handys gibt es ab Version 2.6.1 eine APK-Datei, siehe [ANDROID.de.md](docs/ANDROID.de.md). Auf anderen Systemen muss man das Programm selbst bauen.

## Kurzanleitung

1. Tastenzahl, Kammerton und Klaviertyp eintragen (F9).
2. **Nur bei stark verstimmtem Klavier:** zuerst *Werkzeuge → Tonhöhe messen* (Tools → Measure pitch, Knopf mit der Stimmgabel) und A4 anschlagen. Sonst werden die Tasten falsch oder gar nicht erkannt.
3. *Aufnahme* (Record): jede Taste einzeln und der Reihe nach anschlagen (für Standard-Stimmungen genügen weniger), je Ton nur eine Saite klingen lassen. Empfohlen ist ein Mess- oder Kondensatormikrofon mit möglichst linearem Frequenzgang.
4. *Berechnen* (Calculate): Algorithmus wählen und starten.
5. *Stimmen* (Tune): Taste für Taste an die berechnete Tonhöhe heranführen.

Klavierstimmen erfordert Übung, und falsches Vorgehen kann Saiten und Instrument beschädigen. Die Benutzung geschieht auf eigene Gefahr.

## Bauen

Benötigt werden **Qt 6.10 oder neuer** (verwendet: 6.12.0 und 6.12.1) und ein C++-Compiler; unter Windows wurde MinGW-w64 15.1 aus der Qt-Installation verwendet.

Die Bibliotheken Qwt und qtmidi gehören nicht zu diesem Repository. Die Setup-Skripte im Hauptordner holen sie, FFTW liegt bei. Siehe [BUILDING.de.md](BUILDING.de.md).

## Plattformen

Die Erweiterungen dieses Projekts wurden unter **Windows** gebaut und benutzt (Qt 6.12, MinGW-w64). Das ursprüngliche Projekt unterstützt weitere Plattformen, für diese Weiterentwicklung gibt es dort außer für Android aber noch keinen bestätigten Bau. Die Android-App ist bisher auf einem Samsung Galaxy A52 mit Android 14 ausprobiert, siehe [ANDROID.de.md](docs/ANDROID.de.md).

## Bekannte Einschränkungen

Siehe [ALGORITHMS.de.md](docs/ALGORITHMS.de.md#7-bekannte-einschränkungen).

## Herkunft und Lizenz

Copyright 2016 Haye Hinrichsen, Christoph Wick. Erweiterungen dieses Projekts: 2026, Walter Müllner (basierend auf Haye Hinrichsen).

Wissenschaftliche Grundlage des Verfahrens: Haye Hinrichsen, [Entropy-based Tuning of Musical Instruments](https://arxiv.org/abs/1203.5101), arXiv:1203.5101, Revista Brasileira de Ensino de Física 34 (2), 2012 (englisch).

Das Programm steht unter der **GNU General Public License, Version 3 oder später**, siehe [LICENSE](LICENSE) und [COPYRIGHT](COPYRIGHT). Es gibt keine Gewährleistung. Bestandteile Dritter stehen in [THIRD_PARTY.md](THIRD_PARTY.md).
