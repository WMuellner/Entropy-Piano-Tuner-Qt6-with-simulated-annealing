# Die Algorithmen dieses Projekts

*[English version](ALGORITHMS.md)*

Diese Datei erklärt die Rechenverfahren. Die Bedienoberfläche beschreibt die [PDF-Dokumentation](Entropy_Piano_Tuner_Qt6_Dokumentation-DE.pdf).

## 1. Gemeinsame Grundlagen der Entropie-Algorithmen

Der *Klavierstimmer-Modus* (Human Tuner, Abschnitt 2) und der *Entropieminimierer* (Entropy minimizer, Abschnitt 3) bereiten die Daten gleich vor und benutzen dieselbe Startkurve.

Das Grundprinzip, die Stimmung mit der kleinsten Entropie der überlagerten Spektren aller Tasten zu suchen, beschreibt der Originalartikel: Haye Hinrichsen, [Entropy-based Tuning of Musical Instruments](https://arxiv.org/abs/1203.5101), arXiv:1203.5101, Revista Brasileira de Ensino de Física 34 (2), 2012 (englisch).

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
| Klavierstimmer-Modus zusätzlich, ab A6 in allen drei Modellen | – | – | – | ±15 ct | ±15 ct |

Der *Entropieminimierer* verwendet immer die Werte der Zeile *Streng*, auch oberhalb von A6. Beim *Klavierstimmer-Modus* ist das Modell wählbar, ab A6 gilt zusätzlich die Grenze von ±15 Cent. Entropiewerte lassen sich deshalb nur bei gleichen Grenzen direkt vergleichen: Weitere Grenzen erlauben von vornherein kleinere Werte.

#### Warum ist der erlaubte Bereich ganz oben enger?

Bis Version 2.5.0 wurde der Bereich im Klavierstimmer-Modus nach oben hin immer weiter, beim Modell *Klavierstimmer* von ±20 Cent bei A6 auf ±35 Cent bei A7. In den höchsten Oktaven sind aber nur noch wenige Teiltöne messbar, ganz oben geht nur noch der Grundton in die Rechnung ein. Bei einer schwierigen Aufnahme kann die Rechnung dann einzelne Tasten weit von ihren Nachbarn wegziehen. Deshalb sind ab A6 höchstens ±15 Cent Abstand zur Startkurve erlaubt.

![Warum ist der erlaubte Bereich ganz oben enger?](images/treble-limit-de.png)

*Berechnete Stimmkurve mit bisheriger und neuer Grenze. Beim ersten Klavier ändert sich fast nichts. Beim zweiten lagen G#7 und A7 bisher rund 58 Cent auseinander (+49 und −9 Cent), mit der neuen Grenze noch rund 13 Cent.*

Bedingungen: Klavierstimmer-Modus, Abkühlung *Mittel*, Starttemperatur 0,10, Toleranz-Modell *Klavierstimmer*, unter Linux gerechnet. Jeder Punkt ist der Mittelwert aus 20 Berechnungen mit verschiedenen Startwerten. Die beiden Aufnahmen haben 88 und 85 Tasten. Das sind Rechenwerte, kein Hörvergleich.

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

Name im Programm: *Klavierstimmer-Modus, mit simulierter Abkühlung*, englisch „Human Tuner, with simulated annealing“. Quelltext: `modules/algorithms/humantunersa`.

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

**Was gegenüber der älteren Fassung entfallen ist:** die getrennte Stufe „Mitte zuerst“, die gemeinsamen Verschiebungen ganzer Tastenbereiche und das zweimalige Wiedererwärmen. In den Messungen war die neue Fassung auch ohne diese Schritte nicht schlechter (Abschnitt 6).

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

**Standard-Stimmungen (Standard tunings)** berechnet klassische Stimmungen direkt aus der gemessenen Inharmonizität, ohne Suche nach der kleinsten Entropie und ohne Zufall. Dieselbe Aufnahme mit denselben Einstellungen ergibt immer dieselbe Kurve. Zwei Einstellungen legen sie fest:

| **Streckung** (Stretch) | Welche Teiltöne schwebungsfrei zusammenfallen |
|---|---|
| **Nach Lage (6:3, 4:2, 2:1)** <br>By register, Vorgabe | 6:3-Oktaven im Bass (untere Taste bis A2), 4:2 in der Mitte (um A3 bis A4), 2:1 im Diskant (ab A5), dazwischen fließend |
| **2:1-Oktaven** <br>2:1 octaves | Überall 2:1, geringe Streckung |
| **4:2-Oktaven** <br>4:2 octaves | Überall 4:2, starke Streckung im Diskant |
| **Reine Duodezimen (3:1)** <br>Pure twelfths | Oktave plus Quinte ist rein, etwas mehr Streckung als 2:1 |

- **A bleibt fest:** Die Temperierung ändert den Ton A nicht. Den Kammerton rechnet das Programm wie bei den anderen Algorithmen erst beim Stimmen ein.
- **Nicht alle Tasten nötig:** Aus den gemessenen Tasten schätzt das Programm die Inharmonizität aller Tasten. Was bei wenigen oder fehlenden Aufnahmen geschieht, zeigt die Tabelle weiter unten.
- **Tasten mit gemessener Inharmonizität** und **Tasten mit geschätzter Inharmonizität** (Keys with measured / estimated inharmonicity) ergeben zusammen die Tastenzahl des Klaviers, in der Testaufnahme mit 85 Tasten zum Beispiel 77 und 8. Bei Tönen über 2250 Hz, also ab D7, misst das Programm die Inharmonizität nie, auch wenn die Tasten aufgenommen sind. Steht das erste Feld nach einer Berechnung auf 0, gehört die Kurve zu einem typischen Klavier, nicht zum aufgenommenen.
- **Kennzahlen:** Quinten, Oktaven und Unruhe (Abschnitt 5) beschreiben hier nur die Streckung. Die gewollten Unterschiede der Temperierung werden vorher abgezogen.
- **Dateien:** Eine `.ept`-Datei, die mit diesem Algorithmus als gewähltem gespeichert wurde, können Version 2.2.0 und frühere nicht laden.

#### Standard-Stimmungen ohne oder mit wenigen Aufnahmen

| Aufnahmen | Was das Programm für die Inharmonizität nimmt |
|---|---|
| **Keine** | Die eingebaute Kurve eines typischen Klaviers, unverändert |
| **Wenige** | Die typische Kurve, nach oben oder unten verschoben, damit sie zu den gemessenen Tasten passt |
| **Genug** | Eine eigene Kurve aus den Messungen. Nötig sind mindestens sechs gemessene Tasten, die zusammen mindestens zwölf Tasten überspannen |

Das gilt für Bass- und Diskantsteg getrennt. Die Temperierung ist auch ohne Aufnahme exakt, denn sie braucht die Inharmonizität nicht. Nur die Streckung ist dann ein Durchschnittswert. Das eignet sich zum groben Vorstimmen, für die endgültige Stimmung sollte man das Klavier aufnehmen.

> **Am besten alle Tasten aufnehmen, auch für die Standard-Stimmungen.** Je mehr Tasten gemessen sind, desto genauer kennt das Programm die Inharmonizität dieses Klaviers, und desto besser passt die Streckung zu ihm. Einzelne Fehlmessungen schaden dann kaum, weil das Programm mit Medianen (mittleren Werten) über viele Tasten rechnet. Bei nur wenigen gemessenen Tasten hat eine falsche Messung dagegen viel Gewicht und kann die Kurve verschieben. Ab D7 misst das Programm die Inharmonizität nie, dort wird sie immer aus den tieferen Tasten geschätzt.

#### Entropie der gewählten Stimmung

Nach der Berechnung zeigt das Feld **Entropie** (Entropy), welche Entropie die aufgenommenen Töne mit dieser Stimmung haben. Spektren und Formel sind dieselben wie bei den beiden Entropie-Algorithmen. Bei **derselben Aufnahme** kann man die Werte deshalb direkt vergleichen:

| Algorithmus | Klavier A | Klavier B (85 Tasten) |
|---|---|---|
| Klavierstimmer-Modus | 6,428 | 6,571 |
| Entropieminimierer, systematische Suche | 6,438 | 6,591 |
| Standard-Stimmungen, Nach Lage, gleichstufig | 6,540 | 6,695 |
| Standard-Stimmungen, Nach Lage, Vallotti | 6,547 | 6,708 |
| Standard-Stimmungen, Nach Lage, mitteltönig (1/4 Komma) | 6,567 | 6,691 |
| Klavier, wie aufgenommen | 6,619 | 6,774 |

(Zwei Klavieraufnahmen, gerechnet unter Linux mit einer Version vor der engeren Grenze ab A6.)

- **Niedriger heißt nicht automatisch besser klingend.** Die Entropie-Algorithmen suchen gezielt nach dem kleinsten Wert, deshalb liegen sie hier am niedrigsten.
- **Nur mit vollständiger Aufnahme:** Fehlt eine Taste oder sind ihre Daten unbrauchbar, bleibt das Feld auf 0. Das heißt „nicht berechnet“. Ein Wert aus weniger Tasten wäre nicht vergleichbar. Die Stimmkurve wird trotzdem berechnet.
- **Nur Anzeige:** Die Entropie ändert die Stimmkurve nicht. Sie erscheint etwas später als die übrigen Ergebnisse.
- **Nicht vergleichbar** sind Werte aus verschiedenen Aufnahmen, also von verschiedenen Klavieren oder mit verschiedenen Mikrofonen.

#### Welche Temperierung mit welcher Streckung?

Beide Einstellungen lassen sich beliebig kombinieren. Das Programm berechnet sie getrennt und zählt sie für jede Taste zusammen. Die Temperierung wiederholt sich in jeder Oktave, deshalb bleiben die Oktaven so, wie die Streckung sie vorgibt.

Die Spalte „Große Terzen“ sagt, um wie viel Cent die große Terz über dem jeweiligen Grundton weiter ist als die reine Terz (5:4). Je kleiner die Zahl, desto ruhiger klingt der Durdreiklang. Bei gleichstufiger Stimmung sind es überall 14 Cent.

| **Temperierung** (Temperament) | Große Terzen | Geeignet für | Empfohlene Streckung |
|---|---|---|---|
| **Gleichstufig** <br>Equal, Vorgabe | überall 14 | Alles, alle Tonarten klingen gleich, heute üblich | *Nach Lage*. Auch *3:1* passt, nur hier sind alle Duodezimen rein |
| **Viktorianisch (Moore, 1885)** <br>Victorian | C, G: 10 <br>höchstens 16 | Alle Tonarten, nur leichte Unterschiede. Kleinster Schritt weg von gleichstufig | *Nach Lage*. *3:1* geht auch: höchstens 1,5 Cent Abweichung |
| **Young I (1799)** | C: 5 <br>Fis: 22 | Alle Tonarten, die mit wenigen Vorzeichen sind ruhiger. Kyle Gann stimmt seinen eigenen Flügel so ¹ | *Nach Lage* oder *2:1* |
| **Vallotti** | F, C, G: 6 <br>H, Fis, Cis: 22 | Alle Tonarten, F, C und G gleich ruhig | *Nach Lage* oder *2:1* |
| **Kirnberger III** | C: rein <br>Cis, Gis: 22 | Alle Tonarten, C-Dur besonders ruhig | *Nach Lage* oder *2:1* |
| **Werckmeister III (1691)** | F, C: 4 <br>Fis, Cis, Gis: 22 | Alle Tonarten. Nach Gann die Art von Stimmung, die Bach brauchte ¹ | *Nach Lage* oder *2:1* |
| **Tempérament ordinaire (d'Alembert, 1752)** | C: rein <br>Gis: 29 | Frankreich, 18. Jahrhundert. Spielbar in allen Tonarten, entfernte sehr scharf | *Nach Lage* oder *2:1* |
| **Mitteltönig (1/6 Komma)** <br>Meantone | Es bis E: 7 <br>H, Fis, Cis, Gis: 27 | Stücke mit wenigen Vorzeichen. Nach Gann von Mozart bevorzugt ¹ | *Nach Lage* oder *2:1*, nicht *3:1* |
| **Mitteltönig (1/4 Komma)** <br>Meantone | Es bis E: rein <br>H, Fis, Cis, Gis: 41 | Ältere Musik mit wenigen Vorzeichen, verbreitet vom späten 15. bis zum frühen 18. Jahrhundert ¹ | *Nach Lage* oder *2:1*, nicht *3:1* |
| **Pythagoreisch** <br>Pythagorean | Es bis E: 22 <br>H, Fis, Cis, Gis: −2 | Musik, in der Quinten und Quarten vorherrschen, 13. und 14. Jahrhundert ¹ | *Nach Lage* oder *2:1*, nicht *3:1* |

„Es bis E“ meint die acht Grundtöne Es, B, F, C, G, D, A und E. Das Programm schreibt D# für Es, A# für B und B für H. ¹ Quelle: Kyle Gann, [An Introduction to Historical Tunings](https://www.kylegann.com/histune.html). Die Cent-Werte sind aus den Quinten im Quelltext gerechnet, für ideale Saiten ohne Streckung, und gerundet.

- **Unbrauchbare Quinte:** Bei den beiden mitteltönigen Stimmungen und der pythagoreischen liegt zwischen Gis und Es eine deutlich verstimmte Quinte. Sie ist 36 (1/4 Komma) und 16 Cent (1/6 Komma) zu weit, pythagoreisch 23 Cent zu eng. Stücke, die sie brauchen, sollte man so nicht spielen.
- **Warum 3:1 nur zu gleichstufig ganz passt:** Eine Duodezime ist eine Oktave plus eine Quinte. Ungleiche Temperierungen verändern die Quinten, also sind nicht mehr alle Duodezimen rein. Von Young bis Tempérament ordinaire macht das 2 bis 4 Cent aus, bei der unbrauchbaren Quinte 18 bis 38 Cent.
- **4:2-Oktaven** strecken den Diskant stark. Sie sind zum Ausprobieren da und in der Tabelle für keine Temperierung empfohlen.

> **Empfehlung, keine Regel.** Die Spalte zur Streckung ist ein Rat zu diesem Programm und keine historisch belegte Vorschrift. Wer unsicher ist, nimmt die Vorgaben *Nach Lage* und *Gleichstufig*.

#### Warum die Kurve bei alten Stimmungen gezackt ist

Beispiel: Berechnete Stimmkurve (dunkelgrün) mit Streckung Nach Lage und Temperierung Mitteltönig (1/4 Komma). Ein Bild dazu steht im Handbuch (PDF), Abschnitt 6.

Die Zacken sind kein Fehler, sie **sind** die gewählte Temperierung. Die Nulllinie steht für die gleichstufige Stimmung, und davon weicht die mitteltönige Stimmung bei jedem Ton anders ab:

| Ton | A | B | H | C | Cis | D | Es | E | F | Fis | G | Gis |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Cent | 0 | +17,1 | −6,8 | +10,3 | −13,7 | +3,4 | +20,5 | −3,4 | +13,7 | −10,3 | +6,8 | −17,1 |

Dieses Muster wiederholt sich in jeder Oktave. Der leichte Anstieg vom Bass zum Diskant ist die Streckung. Jede Quinte ist hier 5,4 Cent enger als rein, damit acht große Terzen ganz rein werden, zum Beispiel C–E, F–A und G–H. Bei *Gleichstufig* gibt es keine Zacken, bei *Viktorianisch* liegt kein Ton mehr als 3 Cent neben gleichstufig.

**Warum ist die Kurven-Unruhe trotzdem klein?** Bei dieser Kurve zeigte der Dialog nur 0,6 Cent, genauso viel wie bei der gleichstufigen Stimmung desselben Klaviers. Das Bild zeigt Streckung **und** Temperierung, die Kennzahl aber nur die Streckung, und die ist glatt. Die gewollten Zacken werden vorher abgezogen, denn die Kennzahl soll ungewollte Sprünge zeigen. Ohne diesen Abzug ergäben allein die Zacken der mitteltönigen Stimmung rund 37 Cent. Deshalb heißt das Feld bei diesem Algorithmus *Kurven-Unruhe ohne Temperierung* (Curve roughness without temperament). Die Quinten werden entsprechend mit der Quinte der gewählten Temperierung verglichen. Die Oktaven verändert eine Temperierung nicht.

#### Frequenzanhebung und Auf Aufnahme zurücksetzen

**Frequenzanhebung (Pitch Raise)** erzeugt eine ungefähre Stimmkurve, wie man sie braucht, um ein stark verstimmtes Klavier zunächst grob anzuheben. Dazu wird die Inharmonizität in Bass und Diskant getrennt durch je eine Gerade (im logarithmischen Maßstab) angenähert. Es genügen mindestens zwei aufgenommene Tasten in jedem der beiden Bereiche. Einstellungen gibt es nicht. Den Zielton legt auch hier nicht der Algorithmus fest, sondern der Kammerton im Klavierdatenblatt. Um wie viel man einzelne Tasten überziehen muss, zeigt das Programm unabhängig vom gewählten Algorithmus in der Betriebsart *Stimmen* an, sobald das Klavier im Mittel mehr als 5 Cent vom Ziel abweicht. Dafür müssen dort genügend Tasten gemessen sein, mit höchstens sieben fehlenden Tasten hintereinander.

**Auf Aufnahme zurücksetzen (Reset to recording)** übernimmt die aufgenommenen Tonhöhen als Stimmkurve, umgerechnet auf A4 = 440 Hz. Verbessert wird dabei nichts: Die Kurve zeigt den Zustand des Klaviers bei der Aufnahme. Dazu werden die Entropie und die Kennzahlen der Aufnahme angezeigt, siehe Abschnitt 5. Einstellungen gibt es nicht. Bis Version 2.2.0 hieß der Eintrag irreführend *Beispielalgorithmus* (Example algorithm).

## 5. Ergebnisfelder und Kennzahlen

Der Algorithmus-Dialog zeigt nach einer Berechnung Ergebnisse an. Diese Felder kann man nicht bearbeiten, und sie sind optisch von den Einstellungen abgesetzt. Der Wert 0 heißt: noch kein Ergebnis. Bei der Entropie der Standard-Stimmungen kann er auch nach der Berechnung stehen bleiben, wenn nicht alle Tasten aufgenommen sind. Die drei Kennzahlen am Ende der Liste stehen deshalb während der Berechnung auf 0 und werden erst nach ihrem Ende gefüllt.

| Feld | Bedeutung | Bei |
|---|---|---|
| **Entropie** <br>Entropy | Aktueller Wert der Entropie mit fünf Nachkommastellen, wird laufend angezeigt. Bei den Standard-Stimmungen erst am Ende berechnet, siehe Abschnitt 4 | allen drei |
| **Temperatur (SA)** <br>Temperature | Aktuelle Temperatur der Abkühlung | Klavierstimmer-Modus |
| **Aktuelle Phase** <br>Current Stage | Siehe 2.1 | Klavierstimmer-Modus |
| **Tasten mit gemessener Inharmonizität** <br>Keys with measured inharmonicity | Tasten, deren Messwert in die Rechnung einging, siehe Abschnitt 4 | Standard-Stimmungen |
| **Tasten mit geschätzter Inharmonizität** <br>Keys with estimated inharmonicity | Alle übrigen Tasten | Standard-Stimmungen |
| **Laufzeit (s)** <br>Run time (s) | Rechenzeit in Sekunden, auf 0,1 s gerundet | beiden |
| **Quinten-Abweichung (Cent)** <br>Fifths: deviation (cents) | Mittlere Abweichung der Quinten von der **gleichstufigen** Quinte. Verglichen wird der 3. Teilton der unteren mit dem 2. Teilton der oberen Taste. Kleiner heißt gleichmäßigere Quinten. Bei den Standard-Stimmungen wird mit der Quinte der gewählten Temperierung verglichen | allen drei |
| **Oktaven-Abweichung (Cent)** <br>Octaves: deviation (cents) | Mittlere Abweichung der Oktaven von der **schwebungsfreien** Oktave (2. Teilton der unteren gleich 1. Teilton der oberen Taste) | allen drei |
| **Kurven-Unruhe (Cent)** <br>Curve roughness (cents) | Wie stark die Kurve von Taste zu Taste springt. Kleiner heißt glatter. Bei den Standard-Stimmungen heißt das Feld *Kurven-Unruhe ohne Temperierung (Cent)*, die Stufen der Temperierung sind abgezogen | allen drei |

„Mittel“ ist hier das quadratische Mittel. Die drei Kennzahlen gelten für untere Tasten von A2 bis A5 und sind auf 0,1 Cent gerundet.

> **Kein Gütemaß.** Die Kennzahlen beschreiben die Kurve, sie bewerten nicht den Klang. Sie werden aus der Stimmkurve und der gemessenen Inharmonizität berechnet und sind bei einer schlechten Aufnahme unsicher. Eine völlig gleichstufige Kurve hätte die Unruhe 0, ohne deshalb besser zum Klavier zu passen.

### Berechnung und Aufnahme vergleichen

Beim Klavierstimmer-Modus, beim Entropieminimierer und bei den Standard-Stimmungen gibt es die Entropie und die drei Kennzahlen zweimal nebeneinander: links **Berechnet** (Calculated) für die neue Stimmkurve, rechts **Aufnahme** (Recording) für den Zustand, in dem das Klavier aufgenommen wurde. Beide Spalten stehen im Algorithmus-Dialog und in der Meldung am Ende der Berechnung. Die Meldung nennt außerdem die aufgenommene Tonhöhe von A4 in Hertz, denn für den Vergleich werden beide Kurven auf A4 = 440 Hz umgerechnet.

*Auf Aufnahme zurücksetzen* rechnet dieselben Werte nur für die Aufnahme aus. Damit sieht man zum Beispiel den Zustand eines frisch gestimmten Klaviers, ohne eine neue Stimmung zu berechnen. Die bisherige Stimmkurve wird dabei ersetzt.

Beispiel (Klavierstimmer-Modus, Abkühlung *Mittel*, Starttemperatur 0,10, Seed 91, Aufnahme mit 88 Tasten, unter Windows):

| | Berechnet | Aufnahme |
|---|---|---|
| Entropie | 6,42849 | 6,61942 |
| Quinten-Abweichung (Cent) | 5,1 | 4,7 |
| Oktaven-Abweichung (Cent) | 4,6 | 4,8 |
| Kurven-Unruhe (Cent) | 12,4 | 8,1 |

Beim Vergleichen ist zu beachten:

- **Messfehler:** Die Werte der Aufnahme enthalten die Messfehler der einzelnen Tasten. In einer Proberechnung hoben zufällige Fehler von 2 Cent je Taste die Quinten-Abweichung einer glatten Kurve von 0,7 auf 2,9 Cent. Ob eine Abweichung vom Klavier oder von der Messung kommt, zeigen die Zahlen nicht.
- **Entropie:** Die beiden Entropie-Algorithmen suchen gezielt nach einem kleinen Wert für genau diese Aufnahme. Dass die Berechnung hier niedriger liegt, ist also zu erwarten und beweist nicht, dass sie besser klingt als die Arbeit eines Klavierstimmers.
- **Verschiedene Aufnahmen:** Die Entropien zweier Aufnahmen, etwa vor und nach dem Stimmen, sind nicht vergleichbar. Quinten, Oktaven und Unruhe lassen sich dann nur grob vergleichen.
- **Verschiedene Algorithmen:** Die Standard-Stimmungen glätten die gemessene Inharmonizität. Ihre Spalte *Aufnahme* kann deshalb etwas anders ausfallen als bei den anderen Algorithmen.
- **Historische Temperierung:** Bei den Standard-Stimmungen gelten Quinten und Unruhe in beiden Spalten gegenüber der gewählten Temperierung. Ein gleichstufig gestimmtes Klavier bekommt dort größere Werte, ohne schlecht gestimmt zu sein.
- **Fehlende Tasten:** Sind nicht alle Tasten aufgenommen, gibt es für die Aufnahme keine Entropie.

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

**Laufzeit nach der Beschleunigung** (Windows, vollständiges Programm, Laptop, Aufnahme eines anderen Klaviers; Klavierstimmer-Modus, Abkühlungsgeschwindigkeit Mittel, Toleranz-Modell Klavierstimmer, Startwert 91, noch ohne die engere Grenze ab A6; je eine Berechnung, abgelesen im Feld *Laufzeit*):

| Stand | Starttemperatur 0,1 | Starttemperatur 0,5 |
|---|---|---|
| vor den Änderungen | 26,3 s | 25,9 s |
| ohne Pausen, Glätten mit Gewichtstabelle | 14,7 s | 15,4 s |
| zusätzlich mit eigenem Logarithmus | **6,4 s** | **6,5 s** |
| Entropie, bei allen drei Ständen gleich | 6,42802 | 6,40600 |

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

- *Tonhöhe messen* ist an einem echten Klavier mit A4 bei etwa 429 Hz getestet, das sind rund 44 Cent unter 440 Hz. Größere Abweichungen sind bisher nur mit künstlichen Klaviertönen geprüft.
- Beim Aufnehmen vergleicht das Programm zu tiefe Saiten mit den schon aufgenommenen Nachbartasten. Das ist mit Klavieraufnahmen aus dem Internet geprüft, die künstlich verstimmt wurden, aber noch nicht an einem echten Klavier.
- Der Geräusch-Filter beim Stimmen ist mit Klavieraufnahmen und Geräuschen aus dem Internet geprüft, an einem echten Klavier bisher nur kurz.
- `.ept`-Dateien, die mit dem Algorithmus *Standard-Stimmungen* gespeichert sind, lassen sich in Version 2.2.0 und früheren nicht öffnen.
- Der Balken *Qualität* und der Hinweis „2 Tonhöhen“ beim Aufnehmen sind an wenigen Aufnahmen geprüft. Das Erkennen von Störgeräuschen, der Vergleich mit den Nachbartasten und das Verwerfen von Aufnahmen ohne deutliche Teiltöne sind mit gespeicherten Aufnahmen und Mischungen aus Tönen und Geräuschen geprüft, außerdem mit Version 2.6.1 am Handy an einem echten Klavier, dort aber nicht mit allen Tasten.
- Die neuen Übersetzungen hat noch kein Muttersprachler geprüft.
- Gespeichert wird das Spektrum nur bis rund 10,5 kHz. In den höchsten Tasten sind deshalb nach der Aufnahme nur wenige Obertöne zu sehen. Dass die laufende Kurve darüber hinausgeht, ist noch nicht mit einer echten Aufnahme geprüft.
- Die Erweiterungen wurden im vollständigen Programm unter **Windows** gebaut und benutzt. Für Linux und macOS gibt es noch keinen bestätigten Bau dieses Standes. Die Android-App ist auf einem Samsung Galaxy A52 mit Android 14 ausprobiert, siehe [ANDROID.de.md](ANDROID.de.md).

