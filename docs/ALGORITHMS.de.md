# Die Algorithmen dieses Forks

*[English version](ALGORITHMS.md)*

Diese Datei erklärt die Rechenverfahren. Die Bedienoberfläche beschreibt die [PDF-Dokumentation](Entropy_Piano_Tuner_Qt6_Dokumentation-DE.pdf).

## 1. Gemeinsame Grundlagen der Entropie-Algorithmen

Der *Klavierstimmer-Modus* (Human Tuner, Abschnitt 2) und der *Entropieminimierer* (Entropy minimizer, Abschnitt 3) bereiten die Daten gleich vor und benutzen dieselbe Startkurve.

### 1.1 Vorbereitung der Aufnahmen

Zuerst werden die Daten geprüft. Die Berechnung bricht mit einer Meldung ab, wenn keine Daten vorliegen, Tasten fehlen oder Werte unplausibel sind (Frequenz außerhalb von 20 bis 20.000 Hz oder *B* außerhalb von 0 bis 1). Danach werden die Spektren normiert, bereinigt, im Bass beschnitten und mit einer Pegelbewertung (SPLA) gewichtet. Fehlende oder unsichere Inharmonizitätswerte werden aus den übrigen Tasten ergänzt.

### 1.2 Startkurve

`ComputeInitialTuningCurve` berechnet eine Kurve aus der Inharmonizität:

- **A3 bis A5:** linearer Verlauf
- **Diskant:** Mischung aus den Oktavtypen 4:2 (30 %) und 2:1 (70 %)
- **Bass:** Mischung aus den Oktavtypen 6:3 und 10:5

„4:2“ heißt: Der 4. Teilton der unteren Taste wird mit dem 2. Teilton der oberen verglichen. A4 bleibt in jeder Berechnung fest.

### 1.3 Erlaubter Bereich

Damit keine Taste auf einem falschen Nebenminimum einrastet, etwa einen Halbton daneben, gelten zwei Grenzen gleichzeitig. Zwischen den angegebenen Tasten verläuft der Bereich kubisch.

| Grenze | A0 | A2 | A4 | A6 | A7 |
|---|---|---|---|---|---|
| Abstand zur gleichstufigen Stimmung, immer | ±65 ct | ±40 ct | ±25 ct | ±40 ct | ±65 ct |
| Abstand zur Startkurve: *Streng* (Strict) | ±30 ct | ±15 ct | ±5 ct | ±15 ct | ±30 ct |
| Abstand zur Startkurve: *Klavierstimmer* (Human Tuner) | ±35 ct | ±20 ct | ±12 ct | ±20 ct | ±35 ct |
| Abstand zur Startkurve: *Frei* (Wide) | ±45 ct | ±30 ct | ±20 ct | ±30 ct | ±45 ct |

Der *Entropieminimierer* verwendet immer die Werte von *Streng*. Beim *Klavierstimmer-Modus* ist das Modell wählbar. Entropiewerte lassen sich deshalb nur bei gleichen Grenzen direkt vergleichen: Weitere Grenzen erlauben von vornherein kleinere Werte.

### 1.4 Warum die Berechnung schneller geworden ist

Beide Algorithmen prüfen sehr viele Stimmkurven und berechnen für jede die Entropie. Diese Schritte machen das schneller. Laufzeiten stehen in Abschnitt 6.

**1. Nur den geänderten Teil rechnen.** Eine Änderung an einer Taste betrifft nur einen Teil des Gesamtspektrums. Für die Entropie braucht man zwei Summen über alle Werte *a* des Gesamtspektrums:

- *S* = Summe aller *a*
- *T* = Summe aller *a* · log(*a*)
- Entropie *H* = log(*S*) − *T*/*S*

Ändert sich eine Taste, wird in beiden Summen nur der betroffene Teil ausgetauscht. Der Klavierstimmer-Modus rechnet seit Version 2.1.0 so, jetzt auch der Entropieminimierer. Alle 10.000 Schritte wird das Gesamtspektrum neu aufgebaut, damit sich keine Rundungsfehler ansammeln.

**2. Glätten mit Gewichtstabelle.** Bei der Vorbereitung wird jedes Spektrum geglättet: Jeder Wert wird durch einen gewichteten Mittelwert seiner Nachbarn ersetzt. Das Gewicht im Abstand *d* ist exp(−*d*²/*b*²), die Breite *b* hängt von der Frequenz ab. Früher wurde die Exponentialfunktion für jeden Nachbarn neu berechnet. Benachbarte Stellen haben aber meist dieselbe Breite und damit dieselben Gewichte. Jetzt werden die Gewichte nur neu berechnet, wenn sich die Breite ändert. In der Testrechnung sank die Zahl der Aufrufe von 94 auf 6 Millionen, bei bitgleichem Ergebnis.

**3. Eigener Logarithmus.** Für *a* · log(*a*) sind in einer Berechnung über 200 Millionen Logarithmen nötig. Die Funktion der verwendeten Windows-Umgebung (MinGW) war in der Messung rund siebenmal langsamer als die unter Linux. Das Programm zerlegt die Zahl deshalb selbst in drei Faktoren, deren Logarithmen einfach zu bekommen sind:

*a* = 2ᵏ · *c* · (1+*r*), also log(*a*) = *k* · log(2) + log(*c*) + log(1+*r*)

- **2ᵏ:** Die Zweierpotenz lässt sich direkt aus der gespeicherten Zahl ablesen.
- ***c*:** Der Rest liegt zwischen 1 und 2. Dieser Bereich ist in 128 gleiche Abschnitte geteilt, *c* ist die Mitte des passenden Abschnitts. Die 128 Werte log(*c*) werden beim Programmstart einmal berechnet.
- **1+*r*:** *r* ist höchstens 1/256. Dafür genügen sechs Glieder der Reihe *r* − *r*²/2 + *r*³/3 − …

Beispiel *a* = 10: 10 = 2³ · 1,25, und mit *c* = 1,25390625 ergibt sich 2,0794415 + 0,2262638 − 0,0031201 = 2,3025852 = log(10).

Der Fehler der abgebrochenen Reihe liegt unter der Rechengenauigkeit. Die letzten Stellen können sich trotzdem durch Rundung unterscheiden, die Entropie ist also nicht bitgleich. In 60 Vergleichsläufen (beide Algorithmen, vier Datensätze, davon zwei künstliche) kam jedes Mal **dieselbe Stimmkurve** heraus, und die Entropie wich höchstens um 0,000 000 000 000 02 ab. Die ausführliche Herleitung steht als Kommentar in `modules/core/calculation/entropyalgorithm.cpp`.

**4. Keine Pausen mehr.** Früher wartete das Programm beim Zeichnen der Startkurve nach jeder Taste kurz, zusammen gut 2 Sekunden. Diese Pausen sind entfallen. Die Kurve bewegt sich während der Suche weiterhin sichtbar, die Anzeige wird höchstens zehnmal je Sekunde aktualisiert.

## 2. Klavierstimmer-Modus (Human Tuner): simulierte Abkühlung

Name im Programm: *Klavierstimmer-Modus, mit simulierter Abkühlung (B3-G5)*, englisch „Human Tuner, with simulated annealing (B3-G5)“. Quelltext: `modules/algorithms/humantunersa`.

**Grundidee.** Ein Verfahren, das nur Verbesserungen annimmt, kann in einem lokalen Minimum stecken bleiben. Die simulierte Abkühlung (Simulated Annealing) nimmt deshalb anfangs manchmal auch eine Verschlechterung an. Wie oft, bestimmt die *Temperatur*. Sie sinkt während der Berechnung, bis praktisch nur noch Verbesserungen angenommen werden.

### 2.1 Ablauf

| Anzeige unter *Aktuelle Phase* (Current Stage) | Englisch | Was geschieht |
|---|---|---|
| Bereit | Ready | Noch keine Berechnung, oder die letzte wurde abgebrochen |
| Aufgenommene Spektren werden vorbereitet | Preparing recorded spectra | Prüfen und Aufbereiten der Aufnahmen (1.1) |
| Anfängliche Stimmkurve wird berechnet | Computing initial tuning curve | Startkurve berechnen (1.2) |
| 1. Abkühlung (alle Tasten) | 1. Annealing (all keys) | Abkühlung über alle Tasten |
| 2. Systematischer Feinschliff (alle Tasten) | 2. Systematic final search (all keys) | Systematische Suche als Abschluss |
| Abgeschlossen | Completed | Fertig |

**Schritt 1, Maßstab bestimmen.** Vor der Abkühlung probiert das Programm zufällige Änderungen einzelner Tasten aus (viermal so viele wie veränderbare Tasten, mindestens 120, jeweils 1 bis 8 Cent). Aus den Verschlechterungen wird der Mittelwert gebildet. Er ist der Maßstab für die Temperatur. So passt sich das Verfahren an das jeweilige Klavier an.

**Schritt 2, Abkühlen.** Die Temperatur sinkt exponentiell von *Starttemperatur × Maßstab* auf *0,008 × Maßstab*. Die größte erlaubte Änderung je Schritt sinkt dabei gleichmäßig von 8 auf 1 Cent. Jede Änderung betrifft eine Taste. Eine Verschlechterung um ΔH wird mit der Wahrscheinlichkeit exp(−ΔH/T) angenommen. Die beste bisher gefundene Kurve bleibt gespeichert.

**Schritt 3, systematische Suche.** Von der besten Kurve aus werden für jede Taste, von A4 nach außen, alle erlaubten Tonhöhen geprüft. Das wiederholt sich, bis sich nichts mehr ändert (höchstens 50 Durchläufe).

**Was gegenüber der älteren Fassung entfallen ist:** die getrennte Stufe „Mitte zuerst“, die gemeinsamen Verschiebungen ganzer Tastenbereiche und das zweimalige Wiedererwärmen. In den Messungen war die neue Fassung auch ohne diese Schritte nicht schlechter (Abschnitt 6). Der Zusatz „(B3-G5)“ im Namen stammt noch aus der alten Fassung.

### 2.2 Einstellungen

| Einstellung | Werte | Wirkung |
|---|---|---|
| **Abkühlungsgeschwindigkeit** <br>Cooling speed | Schnell (grob), **Mittel (ausgewogen)**, Langsam (gründlich) <br>Fast (coarse), Medium (balanced), Slow (thorough) | 400, 1.200 oder 4.800 Schritte je veränderbarer Taste. Mehr Schritte dauern länger und suchen gründlicher |
| **Starttemperatur** <br>Start temperature | 0,1 bis 0,5, Vorgabe **0,1**, Pfeilschritt 0,05 | Siehe 2.3 |
| **Toleranz-Modell** <br>Tolerance model | Streng, **Klavierstimmer**, Frei <br>Strict, Human Tuner, Wide | Erlaubter Abstand zur Startkurve, siehe 1.3 |
| **Startwert (Seed)** <br>Seed | 0 bis 999999, Vorgabe **0** | 0: jede Berechnung mit neuer Zufallsfolge. Andere Zahl: wiederholbares Ergebnis bei gleichen Daten und Einstellungen |

Die Vorgaben sind fett gedruckt.

### 2.3 Welche Starttemperatur?

- **Kühl (0,1):** Die Rechnung bleibt nahe an der Startkurve. Das Ergebnis ist gleichmäßiger, und mehrere Berechnungen unterscheiden sich weniger.
- **Warm (0,4 bis 0,5):** Die Rechnung sucht weiter. Die Entropie kann etwas kleiner werden, die Kurve wird aber unruhiger.

Zur Einordnung: Eine durchschnittliche Verschlechterung wird zu Beginn bei 0,1 mit etwa 0,005 % Wahrscheinlichkeit angenommen, bei 0,5 mit etwa 13,5 %.

### 2.4 Warum es schneller ist

Der Zeitgewinn gegenüber der älteren, mehrstufigen Fassung kommt vor allem daher, dass nach jeder Änderung nur noch der betroffene Teil der Entropie neu berechnet wird. Dieser und weitere Schritte gelten inzwischen für beide Algorithmen und sind in Abschnitt 1.4 erklärt.

## 3. Entropieminimierer (Entropy minimizer)

Der ursprüngliche Algorithmus des Programms. Quelltext: `modules/algorithms/entropyminimizer`. Er kennt drei Betriebsweisen.

### 3.1 Klassisch (Vorgabe)

Das Programm ändert zufällig einzelne Tasten um bis zu ±10 Cent oder verschiebt einen ganzen Tastenbereich um ±1 Cent. Nur Änderungen, die die Entropie senken, werden behalten. Die Berechnung endet, wenn lange genug keine Verbesserung mehr gefunden wurde.

### 3.2 Mehrstufiges Stimmen (zuerst Temperierung)

Englisch „Staged tuning (temperament first)“. Die Zufallssuche läuft in drei Stufen:

1. **Temperierung:** nur B3 bis G5 (A4 ± 10 Tasten), nur mit den Spektren dieser Tasten und ohne Bereichsverschiebungen
2. **Bass und Diskant:** alle Spektren zählen, die Mitte ist gesperrt
3. **Feinschliff:** alle Tasten sind wieder frei

In der älteren Dokumentation stand hier der Bereich D4 bis E5. Im aktuellen Quelltext ist es B3 bis G5.

### 3.3 Systematische Suche (ohne Zufall)

Englisch „Systematic search (without random numbers)“. Das Programm beginnt neben A4 und geht abwechselnd nach außen. Für jede Taste prüft es alle erlaubten Tonhöhen in Cent-Schritten und behält die beste. Das wiederholt sich, bis sich in einem ganzen Durchlauf nichts mehr ändert, höchstens aber 50-mal. Mit der Testdatei (Abschnitt 6) waren es vier Durchläufe.

Dieselbe Aufnahme ergibt immer dasselbe Ergebnis. *Berechnungsgenauigkeit*, *Startwert (Seed)* und *Mehrstufiges Stimmen* haben in dieser Betriebsweise keine Wirkung und werden im Dialog ausgegraut. Wie viele Durchläufe nötig sind, ist vorher nicht bekannt. Der Balken zeigt deshalb nur, dass gerechnet wird.

### 3.4 Einstellungen

| Einstellung | Werte | Wirkung |
|---|---|---|
| **Berechnungsgenauigkeit** <br>Calculation accuracy | Niedrig, **Standard**, Hoch, Unendlich <br>Low, Standard, High, Infinite | Wie lange ohne Verbesserung weitergesucht wird (Schwelle 50, 100, 150). *Unendlich* rechnet, bis man die Berechnung stoppt |
| **Startwert (Seed)** <br>Seed | 0 bis 999999, Vorgabe **0** | Wie beim Klavierstimmer-Modus |
| **Mehrstufiges Stimmen (zuerst Temperierung)** <br>Staged tuning (temperament first) | **aus** / ein | Siehe 3.2 |
| **Systematische Suche (ohne Zufall)** <br>Systematic search (without random numbers) | **aus** / ein | Siehe 3.3 |

## 4. Weitere Algorithmen

**Frequenzanhebung (Pitch Raise)** erzeugt eine ungefähre Stimmkurve, wie man sie braucht, um ein stark verstimmtes Klavier zunächst grob anzuheben. Dazu wird die Inharmonizität in Bass und Diskant getrennt durch je eine Gerade (im logarithmischen Maßstab) angenähert. Es genügen mindestens zwei aufgenommene Tasten in jedem der beiden Bereiche. Einstellungen gibt es nicht. Den Zielton legt auch hier nicht der Algorithmus fest, sondern der Kammerton im Klavierdatenblatt. Um wie viel man einzelne Tasten überziehen muss, zeigt das Programm unabhängig vom gewählten Algorithmus in der Betriebsart *Stimmen* an, sobald das Klavier im Mittel mehr als 5 Cent vom Ziel abweicht. Dafür müssen dort genügend Tasten gemessen sein, mit höchstens sieben fehlenden Tasten hintereinander.

**Zurücksetzen auf die Aufnahme** (Quelltext: `modules/algorithms/resettorecording`) übernimmt die aufgenommenen Tonhöhen als Stimmkurve, umgerechnet auf A4 = 440 Hz. In der Auswahl erscheint er derzeit irreführend als *Beispielalgorithmus* (Example algorithm). Seine beiden Einstellungen haben keine Wirkung (Abschnitt 7).

## 5. Ergebnisfelder und Kennzahlen

Der Algorithmus-Dialog zeigt nach einer Berechnung Ergebnisse an. Diese Felder kann man nicht bearbeiten, und sie sind optisch von den Einstellungen abgesetzt. Der Wert 0 heißt: noch kein Ergebnis. Die drei Kennzahlen am Ende der Liste stehen deshalb während der Berechnung auf 0 und werden erst nach ihrem Ende gefüllt.

| Feld | Bedeutung | Bei |
|---|---|---|
| **Entropie** <br>Entropy | Aktueller Wert der Entropie, wird laufend angezeigt | beiden |
| **Temperatur (SA)** <br>Temperature | Aktuelle Temperatur der Abkühlung | Klavierstimmer-Modus |
| **Aktuelle Phase** <br>Current Stage | Siehe 2.1 | Klavierstimmer-Modus |
| **Laufzeit (s)** <br>Run time (s) | Rechenzeit in Sekunden, auf 0,1 s gerundet | beiden |
| **Quinten-Abweichung (Cent)** <br>Fifths: deviation (cents) | Mittlere Abweichung der Quinten von der **gleichstufigen** Quinte. Verglichen wird der 3. Teilton der unteren mit dem 2. Teilton der oberen Taste. Kleiner heißt gleichmäßigere Quinten | beiden |
| **Oktaven-Abweichung (Cent)** <br>Octaves: deviation (cents) | Mittlere Abweichung der Oktaven von der **schwebungsfreien** Oktave (2. Teilton der unteren gleich 1. Teilton der oberen Taste) | beiden |
| **Kurven-Unruhe (Cent)** <br>Curve roughness (cents) | Wie stark die Kurve von Taste zu Taste springt. Kleiner heißt glatter | beiden |

„Mittel“ ist hier das quadratische Mittel. Die drei Kennzahlen gelten für untere Tasten von A2 bis A5 und sind auf 0,1 Cent gerundet.

> **Kein Gütemaß.** Die Kennzahlen beschreiben die Kurve, sie bewerten nicht den Klang. Sie werden aus der Stimmkurve und der gemessenen Inharmonizität berechnet und sind bei einer schlechten Aufnahme unsicher. Eine völlig gleichstufige Kurve hätte die Unruhe 0, ohne deshalb besser zum Klavier zu passen.

## 6. Messwerte

**Bedingungen:** eine einzige Klavieraufnahme mit 85 Tasten. Wo nichts anderes steht, lief nur der Rechenteil des Programms, unter Linux übersetzt und mit eingeschalteter Optimierung. Andere Klaviere und Rechner ergeben andere Werte. Gemessen wurde die Rechnung, nicht der Klang.

**Klavierstimmer-Modus, alte und neue Fassung** (Abkühlungsgeschwindigkeit Mittel, Toleranz-Modell Klavierstimmer, neue Fassung mit Starttemperatur 0,1; Mittel aus 16 Startwerten):

| Fassung | Entropie | Kurven-Unruhe | Zeit, nur Rechenteil |
|---|---|---|---|
| alt, mehrstufig mit Wiedererwärmung | 6,5723 | 16,8 ct | 46 s |
| neu, eine Abkühlung und systematische Suche | 6,5686 | 8,4 ct | 2,6 s |

**Einfluss der Starttemperatur** (Mittel, Klavierstimmer; Mittel aus 40 Startwerten):

| Starttemperatur | Entropie | Kurven-Unruhe |
|---|---|---|
| 0,1 | 6,5691 | 8,4 ct |
| 0,2 | 6,5664 | 12,2 ct |
| 0,4 | 6,5656 | 15,4 ct |
| 0,5 | 6,5667 | 15,9 ct |

**Entropieminimierer** (enge Grenzen, deshalb nicht direkt mit den Werten oben vergleichbar):

| Betriebsweise | Entropie |
|---|---|
| klassisch, Genauigkeit *Niedrig*, Mittel aus 16 Startwerten | 6,620 |
| systematische Suche, immer gleich | 6,591 |

**Im vollständigen Programm, Version 2.1.0** (vor der Beschleunigung; Windows, Release, dieselbe Aufnahme mit 85 Tasten, je eine Berechnung; die Laufzeit umfasst die ganze Berechnung mit Vorbereitung):

| Algorithmus | Entropie | Laufzeit | Quinten | Oktaven | Unruhe |
|---|---|---|---|---|---|
| Klavierstimmer-Modus, Vorgabewerte | 6,5702 | 24 s | 4,4 ct | 4,4 ct | 6,8 ct |
| Entropieminimierer, systematische Suche | 6,5915 | 17,1 s | 2,7 ct | 3,4 ct | 4,9 ct |

Die Laufzeit im Programm ist also deutlich länger als die Zeit des Rechenteils allein. Eine Vergleichsmessung der alten Fassung im vollständigen Programm gibt es nicht.

**Laufzeit nach der Beschleunigung** (Windows, vollständiges Programm, Laptop, Aufnahme eines anderen Klaviers; Klavierstimmer-Modus, Abkühlungsgeschwindigkeit Mittel, Toleranz-Modell Klavierstimmer, Startwert 91; je eine Berechnung, abgelesen im Feld *Laufzeit*):

| Stand | Starttemperatur 0,1 | Starttemperatur 0,5 |
|---|---|---|
| vor den Änderungen | 26,3 s | 25,9 s |
| ohne Pausen, Glätten mit Gewichtstabelle | 14,7 s | 15,4 s |
| zusätzlich mit eigenem Logarithmus | **6,4 s** | **6,5 s** |
| Entropie, bei allen drei Ständen gleich | 6,42802025 | 6,406003454 |

Die Schritte sind in Abschnitt 1.4 erklärt.

**Entropieminimierer, nur unter Linux gemessen** (Aufnahme mit 85 Tasten, Zeit laut Feld *Laufzeit*, vor dem eigenen Logarithmus; die Stimmkurven blieben gleich):

| Betriebsweise | vorher | nur geänderter Teil | zusätzlich ohne Pausen |
|---|---|---|---|
| Systematische Suche | 3,5 s | 3,0 s | 0,8 s |
| klassisch, Genauigkeit *Standard* | 4,9 s | 3,7 s | 1,5 s |
| klassisch, Genauigkeit *Hoch* | 5,1 s | 3,8 s | 1,6 s |
| mehrstufig, Genauigkeit *Hoch* | 4,4 s | 3,4 s | 1,2 s |

Eine kleinere Entropie bedeutete in diesen Messungen **nicht**, dass Quinten und Oktaven rechnerisch genauer wurden.

## 7. Bekannte Einschränkungen

- Der Name des *Klavierstimmer-Modus* enthält noch „(B3-G5)“, und die Beschreibung der Abkühlungsgeschwindigkeit nennt noch „Schritte pro Temperaturstufe“. Beides passt nicht mehr zum heutigen Verfahren.
- Der Algorithmus zum Zurücksetzen auf die Aufnahme erscheint als *Beispielalgorithmus* mit falscher Beschreibung und zwei wirkungslosen Einstellungen.
- Die chinesische Beschriftung von *Mehrstufiges Stimmen* ist falsch.
- Der Hinweis „Knopfdruck zum Starten der Berechnung“ (Press the button to start the calculation) erscheint nie.
- Im CSV-Export ist die berechnete Frequenz immer auf A4 = 440 Hz bezogen, die gestimmte steht so darin, wie sie gemessen wurde. Bei einem anderen Kammerton lassen sich die beiden Hertz-Werte deshalb nicht direkt vergleichen.
- Die neuen Übersetzungen hat noch kein Muttersprachler geprüft.
- Gespeichert wird das Spektrum nur bis rund 10,5 kHz. In den höchsten Tasten sind deshalb nach der Aufnahme nur wenige Obertöne zu sehen. Dass die laufende Kurve darüber hinausgeht, ist noch nicht mit einer echten Aufnahme geprüft.
- Auf sehr kleinen Anzeigeflächen können sich die Zahlen der Cent-Skala überlappen.
- Das eingebaute Tutorial beschreibt noch einen älteren Programmstand. Die Aktualisierungsprüfung hat keine Adresse eingetragen und meldet deshalb keine neuen Versionen.
- Die Erweiterungen wurden im vollständigen Programm unter **Windows** gebaut und benutzt. Für Linux, macOS und Android gibt es noch keinen bestätigten Bau dieses Standes.

