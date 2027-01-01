# Algorithms of this project

*[Deutsche Fassung](ALGORITHMS.de.md)*

This file explains the calculation methods. The user interface is described in the [PDF documentation](Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf).

## 1. What the entropy algorithms have in common

*Human Tuner* (section 2) and *Entropy minimizer* (section 3) prepare the data in the same way and use the same initial curve.

The basic principle, searching for the tuning with the smallest entropy of the superimposed spectra of all keys, is described in the original article: Haye Hinrichsen, [Entropy-based Tuning of Musical Instruments](https://arxiv.org/abs/1203.5101), arXiv:1203.5101, Revista Brasileira de Ensino de Física 34 (2), 2012.

### 1.1 Preparing the recordings

The data are checked first. The calculation stops with a message if there are no data, if keys are missing or if values are implausible (frequency outside 20 to 20,000 Hz or *B* outside 0 to 1). The spectra are then normalised, cleaned, cut at low frequencies and weighted with a sound level filter (SPLA). Missing or uncertain inharmonicity values are filled in from the other keys.

### 1.2 Initial curve

`ComputeInitialTuningCurve` computes a curve from the inharmonicity:

- **A3 to A5:** linear
- **Treble:** mixture of the octave types 4:2 (30 %) and 2:1 (70 %)
- **Bass:** mixture of the octave types 6:3 and 10:5

"4:2" means that the 4th partial of the lower key is compared with the 2nd partial of the upper key. A4 stays fixed in every calculation.

### 1.3 Permitted range

Two limits apply at the same time, so that no key can settle in a wrong side minimum, for example a semitone away. Between the keys listed, the range follows a cubic curve.

| Limit | A0 | A2 | A4 | A6 | A7 |
|---|---|---|---|---|---|
| Distance from equal temperament, always | ±65 ct | ±40 ct | ±25 ct | ±40 ct | ±65 ct |
| Distance from initial curve: *Strict* | ±30 ct | ±15 ct | ±5 ct | ±15 ct | ±30 ct |
| Distance from initial curve: *Human Tuner* | ±35 ct | ±20 ct | ±12 ct | ±20 ct | ±35 ct |
| Distance from initial curve: *Wide* | ±45 ct | ±30 ct | ±20 ct | ±30 ct | ±45 ct |
| Human Tuner in addition, from A6 upwards in all three models | – | – | – | ±15 ct | ±15 ct |

The *Entropy minimizer* always uses the values of the *Strict* row, also above A6. In *Human Tuner* the model can be selected, and from A6 upwards the limit of ±15 cents applies in addition. Entropy values can therefore be compared directly only if the limits are the same: wider limits allow lower values from the outset.

#### Why is the permitted range narrower at the very top?

Up to version 2.5.0 the range of the Human Tuner became wider and wider towards the top, with the *Human Tuner* model from ±20 cents at A6 to ±35 cents at A7. In the highest octaves, however, only few partials can be measured, and at the very top only the fundamental enters the calculation. With a difficult recording the calculation can then pull single keys far away from their neighbours. Therefore a distance of at most ±15 cents from the initial curve is permitted from A6 upwards.

![Why is the permitted range narrower at the very top?](images/treble-limit-en.png)

*Computed tuning curve with the previous and the new limit. For the first piano almost nothing changes. For the second one, G#7 and A7 used to be about 58 cents apart (+49 and −9 cents), with the new limit about 13 cents.*

Conditions: Human Tuner, cooling *Medium*, start temperature 0.10, tolerance model *Human Tuner*, calculated under Linux. Each point is the mean of 20 calculations with different seeds. The two recordings have 88 and 85 keys. These are calculated values, not a listening test.

### 1.4 Why the calculation has become faster

Both algorithms test a very large number of tuning curves and compute the entropy of each one. The following steps make this faster. Run times are given in section 6.

**1. Computing only the changed part.** Changing one key affects only part of the common spectrum. The entropy needs two sums over all values *a* of the common spectrum:

- *S* = sum of all *a*
- *T* = sum of all *a* · log(*a*)
- Entropy *H* = log(*S*) − *T*/*S*

When a key changes, only the affected part of both sums is replaced. The Human Tuner has worked this way since version 2.1.0, now the Entropy minimizer does so too. Every 10,000 steps the common spectrum is rebuilt so that rounding errors cannot accumulate.

**2. Smoothing with a table of weights.** During the preparation every spectrum is smoothed: each value is replaced by a weighted mean of its neighbours. The weight at distance *d* is exp(−*d*²/*b*²), where the width *b* depends on the frequency. Previously the exponential function was computed again for every neighbour. But adjacent positions mostly have the same width and therefore the same weights. Now the weights are computed again only when the width changes. In the test calculation the number of calls dropped from 94 to 6 million, with a bit-identical result.

**3. Own logarithm.** One calculation needs more than 200 million logarithms for *a* · log(*a*). The function of the Windows environment used (MinGW) was about seven times slower in the measurement than the one under Linux. The program therefore splits the number itself into three factors whose logarithms are easy to get:

*a* = 2ᵏ · *c* · (1+*r*), hence log(*a*) = *k* · log(2) + log(*c*) + log(1+*r*)

- **2ᵏ:** The power of two can be read directly from the stored number.
- ***c*:** The rest lies between 1 and 2. This range is divided into 128 equal intervals, and *c* is the centre of the matching interval. The 128 values log(*c*) are computed once when the program starts.
- **1+*r*:** *r* is at most 1/256. Six terms of the series *r* − *r*²/2 + *r*³/3 − … are sufficient.

Example *a* = 10: 10 = 2³ · 1.25, and with *c* = 1.25390625 the result is 2.0794415 + 0.2262638 − 0.0031201 = 2.3025852 = log(10).

The error of the truncated series is below the numerical precision. The last digits can still differ because of rounding, so the entropy is not bit-identical. In 60 comparison runs (both algorithms, four data sets, two of them artificial) the result was **the same tuning curve** every time, and the entropy differed by at most 0.000 000 000 000 02. The detailed derivation is given as a comment in `modules/core/calculation/entropyalgorithm.cpp`.

**4. No more pauses.** Previously the program waited briefly after each key while drawing the initial curve, a good 2 seconds in total. These pauses have been removed. The curve still moves visibly during the search; the display is updated at most ten times per second.

## 2. Human Tuner: simulated annealing

Name in the program: *Human Tuner, with simulated annealing*. Source code: `modules/algorithms/humantunersa`.

**Basic idea.** A method that accepts only improvements can get stuck in a local minimum. Simulated annealing therefore sometimes accepts a worse state at the beginning. How often it does so is determined by the *temperature*. It falls during the calculation until practically only improvements are accepted.

### 2.1 Procedure

| Shown as *Current Stage* | What happens |
|---|---|
| Ready | No calculation yet, or the last one was stopped |
| Preparing recorded spectra | Checking and preparing the recordings (1.1) |
| Computing initial tuning curve | Computing the initial curve (1.2) |
| 1. Annealing (all keys) | Cooling over all keys |
| 2. Systematic final search (all keys) | Systematic search to finish |
| Completed | Done |

**Step 1, finding the scale.** Before cooling, the program tries random changes of single keys (four times as many as there are adjustable keys, at least 120, each 1 to 8 cents). The mean of all entropy increases becomes the scale for the temperature. The method thus adapts to the piano at hand.

**Step 2, cooling.** The temperature falls exponentially from *start temperature × scale* to *0.008 × scale*. At the same time the largest permitted change per step falls evenly from 8 to 1 cent. Every change concerns one key. An increase of ΔH is accepted with probability exp(−ΔH/T). The best curve found so far is kept.

**Step 3, systematic search.** Starting from the best curve, all permitted pitches are tested for every key, from A4 outwards. This is repeated until nothing changes any more (50 passes at most).

**What was removed compared with the older version:** the separate "centre first" stage, the joint shifts of whole key ranges and the two reheating phases. In the measurements, the new version was no worse without these steps (section 6).

### 2.2 Settings

| Setting | Values | Effect |
|---|---|---|
| **Cooling speed** | Fast (coarse), **Medium (balanced)**, Slow (thorough) | 400, 1,200 or 4,800 steps per adjustable key. More steps take longer and search more thoroughly |
| **Start temperature** | 0.1 to 0.5, default **0.1**, arrow step 0.05 | See 2.3 |
| **Tolerance model** | Strict, **Human Tuner**, Wide | Permitted distance from the initial curve, see 1.3 |
| **Seed** | 0 to 999999, default **0** | 0: a new random sequence for every calculation. Any other number: repeatable result for the same data and settings |

Defaults are printed in bold.

### 2.3 Which start temperature?

- **Cool (0.1):** the calculation stays close to the initial curve. The result is more even, and repeated calculations differ less.
- **Warm (0.4 to 0.5):** the calculation searches further. The entropy can become slightly lower, but the curve is less even.

For orientation: at the beginning, an average increase in entropy is accepted with a probability of about 0.005 % at 0.1, and about 13.5 % at 0.5.

### 2.4 Why it is faster

The time saved compared with the older staged version comes mainly from recomputing only the affected part of the entropy after each change. This and further steps now apply to both algorithms and are explained in section 1.4.

## 3. Entropy minimizer

The original algorithm of the program. Source code: `modules/algorithms/entropyminimizer`. It has three modes of operation.

### 3.1 Classic (default)

The program randomly changes single keys by up to ±10 cents or shifts a whole range of keys by ±1 cent. Only changes that lower the entropy are kept. The calculation ends when no improvement has been found for long enough.

### 3.2 Staged tuning (temperament first)

The random search runs in three stages:

1. **Temperament:** only B3 to G5 (A4 ± 10 keys), using only the spectra of these keys and no range shifts
2. **Bass and treble:** all spectra count, the centre is locked
3. **Fine tuning:** all keys are free again

### 3.3 Systematic search (without random numbers)

The program starts next to A4 and proceeds outwards, alternating between both sides. For every key it tests all permitted pitches in steps of one cent and keeps the best one. This is repeated until a whole pass brings no change, but 50 times at most. With the test file (section 6) it took four passes.

The same recording always gives the same result. *Calculation accuracy*, *Seed* and *Staged tuning* have no effect in this mode and are greyed out in the dialog. The number of passes is not known in advance, so the bar only shows that the calculation is running.

### 3.4 Settings

| Setting | Values | Effect |
|---|---|---|
| **Calculation accuracy** | Low, **Standard**, High, Infinite | How long the search continues without an improvement (threshold 50, 100, 150). *Infinite* runs until it is stopped |
| **Seed** | 0 to 999999, default **0** | As for Human Tuner |
| **Staged tuning** | **off** / on | See 3.2 |
| **Systematic search** | **off** / on | See 3.3 |

## 4. Other algorithms

**Standard tunings** computes classical tunings directly from the measured inharmonicity, without searching for the smallest entropy and without random numbers. The same recording with the same settings always gives the same curve. Two settings define it:

| **Stretch** | Which partials coincide without beats |
|---|---|
| **By register (6:3, 4:2, 2:1)**, default | 6:3 octaves in the bass (lower key up to A2), 4:2 in the middle (around A3 to A4), 2:1 in the treble (from A5), blended in between |
| **2:1 octaves** | 2:1 everywhere, little stretch |
| **4:2 octaves** | 4:2 everywhere, strong stretch in the treble |
| **Pure twelfths (3:1)** | An octave plus a fifth is pure, slightly more stretch than 2:1 |

- **A stays fixed:** The temperament does not change the note A. As with the other algorithms, the concert pitch is applied only while tuning.
- **Not all keys are needed:** From the measured keys the program estimates the inharmonicity of all keys. The table below shows what happens with few or no recordings.
- **Keys with measured inharmonicity** and **Keys with estimated inharmonicity** together give the number of keys of the piano, for example 77 and 8 in the test recording with 85 keys. For notes above 2250 Hz, that is from D7 on, the program never measures the inharmonicity, even if the keys were recorded. If the first field is 0 after a calculation, the curve belongs to a typical piano, not to the recorded one.
- **Figures:** Fifths, octaves and roughness (section 5) describe only the stretch here. The intended differences of the temperament are subtracted first.
- **Files:** An `.ept` file saved with this algorithm selected cannot be loaded by version 2.2.0 and earlier versions.

#### Standard tunings with few or no recordings

| Recordings | What the program uses for the inharmonicity |
|---|---|
| **None** | The built-in curve of a typical piano, unchanged |
| **A few** | The typical curve, shifted up or down so that it fits to the measured keys |
| **Enough** | A curve of its own from the measurements. This requires at least six measured keys which together span at least twelve keys |

This applies to the bass bridge and the treble bridge separately. The temperament is exact even without a recording, because it does not need the inharmonicity. Only the stretch is an average value in this case. This is suitable for a rough first tuning; for the final tuning the piano should be recorded.

> **Preferably record all keys, also for the standard tunings.** The more keys are measured, the better the program knows the inharmonicity of this piano, and the better the stretch fits it. Single wrong measurements then do hardly any harm, because the program uses medians over many keys. With only a few measured keys, however, a wrong measurement carries much weight and can shift the curve. From D7 on the program never measures the inharmonicity; there it is always estimated from the lower keys.

#### Entropy of the selected tuning

After the calculation the field **Entropy** shows the entropy of the recorded notes with this tuning. The spectra and the formula are the same as in the two entropy algorithms. For **the same recording** the values can therefore be compared directly:

| Algorithm | Piano A | Piano B (85 keys) |
|---|---|---|
| Human Tuner | 6.428 | 6.571 |
| Entropy minimizer, systematic search | 6.438 | 6.591 |
| Standard tunings, By register, Equal | 6.540 | 6.695 |
| Standard tunings, By register, Vallotti | 6.547 | 6.708 |
| Standard tunings, By register, Meantone (1/4 comma) | 6.567 | 6.691 |
| Piano as recorded | 6.619 | 6.774 |

(Two piano recordings, computed under Linux with a version before the narrower limit from A6 upwards.)

- **Lower does not automatically mean better sounding.** The entropy algorithms search for the smallest value, which is why they are the lowest here.
- **Only with a complete recording:** if a key is missing or its data cannot be used, the field stays at 0. This means "not computed". A value from fewer keys would not be comparable. The tuning curve is computed nevertheless.
- **Display only:** the entropy does not change the tuning curve. It appears a little later than the other results.
- **Not comparable** are values from different recordings, that is from different pianos or with different microphones.

#### Which temperament with which stretch?

The two settings can be combined freely. The program computes them separately and adds them for each key. The temperament repeats in every octave, so the octaves stay as defined by the stretch.

The column "Major thirds" shows by how many cents the major third above the given root is wider than the pure third (5:4). The smaller the number, the calmer the major triad sounds. In equal temperament it is 14 cents everywhere.

| **Temperament** | Major thirds | Suitable for | Recommended stretch |
|---|---|---|---|
| **Equal**, default | 14 everywhere | Everything, all keys sound alike, usual today | *By register*. *3:1* fits as well, only here are all twelfths pure |
| **Victorian (Moore, 1885)** | C, G: 10 <br>at most 16 | All keys, only slight differences. The smallest step away from equal | *By register*. *3:1* works too: at most 1.5 cents deviation |
| **Young I (1799)** | C: 5 <br>F sharp: 22 | All keys, those with few accidentals are calmer. Kyle Gann keeps his own grand piano in this tuning ¹ | *By register* or *2:1* |
| **Vallotti** | F, C, G: 6 <br>B, F sharp, C sharp: 22 | All keys, F, C and G equally calm | *By register* or *2:1* |
| **Kirnberger III** | C: pure <br>C sharp, G sharp: 22 | All keys, C major especially calm | *By register* or *2:1* |
| **Werckmeister III (1691)** | F, C: 4 <br>F sharp, C sharp, G sharp: 22 | All keys. According to Gann the kind of temperament Bach needed ¹ | *By register* or *2:1* |
| **Tempérament ordinaire (d'Alembert, 1752)** | C: pure <br>G sharp: 29 | France, 18th century. Playable in all keys, remote ones very sharp | *By register* or *2:1* |
| **Meantone (1/6 comma)** | E flat to E: 7 <br>B, F sharp, C sharp, G sharp: 27 | Pieces with few accidentals. According to Gann favoured by Mozart ¹ | *By register* or *2:1*, not *3:1* |
| **Meantone (1/4 comma)** | E flat to E: pure <br>B, F sharp, C sharp, G sharp: 41 | Older music with few accidentals, widely used from the late 15th to the early 18th century ¹ | *By register* or *2:1*, not *3:1* |
| **Pythagorean** | E flat to E: 22 <br>B, F sharp, C sharp, G sharp: −2 | Music in which fifths and fourths dominate, 13th and 14th centuries ¹ | *By register* or *2:1*, not *3:1* |

"E flat to E" means the eight roots E flat, B flat, F, C, G, D, A and E. ¹ Source: Kyle Gann, [An Introduction to Historical Tunings](https://www.kylegann.com/histune.html). The cent values are calculated from the fifths in the source code, for ideal strings without stretch, and rounded.

- **Unusable fifth:** In the two meantone tunings and the Pythagorean one there is a badly mistuned fifth between G sharp and E flat. It is too wide by 36 cents (1/4 comma) and 16 cents (1/6 comma), and too narrow by 23 cents in the Pythagorean tuning. Pieces that need it should not be played in these tunings.
- **Why 3:1 fits completely only with equal:** A twelfth is an octave plus a fifth. Unequal temperaments change the fifths, so not all twelfths are pure any more. From Young to Tempérament ordinaire this amounts to 2 to 4 cents, at the unusable fifth to 18 to 38 cents.
- **4:2 octaves** stretch the treble strongly. They are there for trying out and are not recommended for any temperament in the table.

> **A recommendation, not a rule.** The stretch column is advice for this program and not a historically documented practice. If in doubt, use the defaults *By register* and *Equal*.

#### Why the curve is jagged for historical tunings

Example: Computed tuning curve (dark green) with stretch By register and temperament Meantone (1/4 comma). The manual (PDF) shows a picture of it in section 6.

The jagged shape is not an error, it **is** the selected temperament. The zero line stands for equal temperament, and the meantone tuning deviates from it differently for each note:

| Note | A | B flat | B | C | C sharp | D | E flat | E | F | F sharp | G | G sharp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Cents | 0 | +17.1 | −6.8 | +10.3 | −13.7 | +3.4 | +20.5 | −3.4 | +13.7 | −10.3 | +6.8 | −17.1 |

This pattern repeats in every octave. The slight rise from bass to treble is the stretch. Each fifth is 5.4 cents narrower than pure here, so that eight major thirds become completely pure, for example C–E, F–A and G–B. With *Equal* there are no jags, and with *Victorian* no note is more than 3 cents away from equal temperament.

**Why is the curve roughness small nevertheless?** For this curve the dialog showed only 0.6 cents, the same as for the equal temperament of the same piano. The picture shows stretch **and** temperament, but the figure covers only the stretch, which is smooth. The intended jags are subtracted first, because the figure is meant to show unintended jumps. Without this, the jags of the meantone tuning alone would give about 37 cents. For this algorithm the field is therefore called *Curve roughness without temperament*. The fifths are compared accordingly with the fifth of the selected temperament. A temperament does not change the octaves.

#### Pitch raise and reset

**Pitch Raise** produces an approximate tuning curve, as needed to raise a badly out-of-tune piano roughly at first. The inharmonicity in bass and treble is approximated separately by one straight line each (on a logarithmic scale). At least two recorded keys in each of the two sections are enough. There are no settings. Here, too, the target is not set by the algorithm but by the concert pitch in the piano data sheet. How far single keys have to be overpulled is shown in *Tune* mode, whichever algorithm was used, as soon as the piano deviates from the target by more than 5 cents on average. Enough keys have to be measured there, with no more than seven missing keys in a row.

**Reset to recording** uses the recorded pitches as the tuning curve, converted to A4 = 440 Hz. Nothing is improved: the curve shows the state of the piano at the time of the recording. The entropy and the figures of the recording are shown as well, see section 5. There are no settings. Up to version 2.2.0 the entry was misleadingly called *Example algorithm*.

## 5. Result fields and figures

After a calculation the algorithm dialog shows results. These fields cannot be edited and look different from the settings. A value of 0 means that there is no result yet. The entropy of the standard tunings can also stay at 0 after the calculation if not all keys have been recorded. The three figures at the end of the list therefore stay at 0 during the calculation and are filled in only when it has finished.

| Field | Meaning | In |
|---|---|---|
| **Entropy** | Current value of the entropy with five decimal places, updated continuously. For the standard tunings computed only at the end, see section 4 | all three |
| **Temperature** | Current temperature of the cooling | Human Tuner |
| **Current Stage** | See 2.1 | Human Tuner |
| **Keys with measured inharmonicity** | Keys whose measured value was used, see section 4 | Standard tunings |
| **Keys with estimated inharmonicity** | All other keys | Standard tunings |
| **Run time (s)** | Computing time in seconds, rounded to 0.1 s | both |
| **Fifths: deviation (cents)** | Average deviation of the fifths from the **equal-tempered** fifth. The 3rd partial of the lower key is compared with the 2nd partial of the upper key. Smaller means more even fifths. For the standard tunings the comparison is with the fifth of the selected temperament | all three |
| **Octaves: deviation (cents)** | Average deviation of the octaves from the **beatless** octave (2nd partial of the lower key equals 1st partial of the upper key) | all three |
| **Curve roughness (cents)** | How much the curve jumps from key to key. Smaller means smoother. For the standard tunings the field is called *Curve roughness without temperament (cents)*, the steps of the temperament are subtracted | all three |

"Average" means the root mean square. The three figures cover lower keys from A2 to A5 and are rounded to 0.1 cent.

> **Not a quality rating.** These figures describe the curve, they do not rate the sound. They are computed from the tuning curve and the measured inharmonicity, so they are uncertain for poor recordings. A perfectly equal-tempered curve would have a roughness of 0 without fitting the piano any better.

### Comparing calculation and recording

For the Human Tuner, the Entropy minimizer and the Standard tunings, the entropy and the three figures are shown twice side by side: on the left **Calculated** for the new tuning curve, on the right **Recording** for the state in which the piano was recorded. Both columns appear in the algorithm dialog and in the message at the end of the calculation. The message also shows the recorded pitch of A4 in hertz, because both curves are converted to A4 = 440 Hz for the comparison.

*Reset to recording* computes the same values for the recording only. This shows, for example, the state of a freshly tuned piano without calculating a new tuning. The existing tuning curve is replaced.

Example (Human Tuner, cooling *Medium*, start temperature 0.10, seed 91, recording with 88 keys, under Windows):

| | Calculated | Recording |
|---|---|---|
| Entropy | 6.42849 | 6.61942 |
| Fifths: deviation (cents) | 5.1 | 4.7 |
| Octaves: deviation (cents) | 4.6 | 4.8 |
| Curve roughness (cents) | 12.4 | 8.1 |

Please note when comparing:

- **Measurement errors:** The values of the recording include the measurement errors of the single keys. In a trial computation, random errors of 2 cents per key raised the deviation of the fifths of a smooth curve from 0.7 to 2.9 cents. The figures do not show whether a deviation comes from the piano or from the measurement.
- **Entropy:** The two entropy algorithms search for a small value for exactly this recording. A lower value of the calculation is therefore to be expected and does not prove that it sounds better than the work of a piano tuner.
- **Different recordings:** The entropies of two recordings, for example before and after tuning, cannot be compared. Fifths, octaves and roughness can then be compared only roughly.
- **Different algorithms:** The Standard tunings smooth the measured inharmonicity. Their *Recording* column can therefore differ slightly from that of the other algorithms.
- **Historical temperament:** For the Standard tunings, fifths and roughness in both columns refer to the selected temperament. A piano tuned in equal temperament gets larger values there without being badly tuned.
- **Missing keys:** If not all keys have been recorded, there is no entropy for the recording.

## 6. Measurements

**Conditions:** a single piano recording with 85 keys. Unless stated otherwise, only the computing part of the program was run, compiled under Linux with optimisation switched on. Other pianos and computers will give other values. The calculation was measured, not the sound.

**Human Tuner, old and new version** (Medium, tolerance model Human Tuner, new version with start temperature 0.1; mean of 16 seeds):

| Version | Entropy | Curve roughness | Time, computing part only |
|---|---|---|---|
| old, several stages with reheating | 6.5723 | 16.8 ct | 46 s |
| new, one cooling run and systematic search | 6.5686 | 8.4 ct | 2.6 s |

**Influence of the start temperature** (Medium, Human Tuner; mean of 40 seeds):

| Start temperature | Entropy | Curve roughness |
|---|---|---|
| 0.1 | 6.5691 | 8.4 ct |
| 0.2 | 6.5664 | 12.2 ct |
| 0.4 | 6.5656 | 15.4 ct |
| 0.5 | 6.5667 | 15.9 ct |

**Entropy minimizer** (narrow limits, so not directly comparable with the values above):

| Mode | Entropy |
|---|---|
| classic, accuracy *Low*, mean of 16 seeds | 6.620 |
| systematic search, always the same | 6.591 |

**In the complete program, version 2.1.0** (before the acceleration; Windows, release build, the same recording with 85 keys, one calculation each; the run time covers the whole calculation including preparation):

| Algorithm | Entropy | Run time | Fifths | Octaves | Roughness |
|---|---|---|---|---|---|
| Human Tuner, default settings | 6.5702 | 24 s | 4.4 ct | 4.4 ct | 6.8 ct |
| Entropy minimizer, systematic search | 6.5915 | 17.1 s | 2.7 ct | 3.4 ct | 4.9 ct |

The run time in the program is thus much longer than the time of the computing part alone. The old version was not measured in the complete program for comparison.

**Run time after the acceleration** (Windows, complete program, laptop, recording of a different piano; Human Tuner, cooling speed Medium, tolerance model Human Tuner, seed 91, still without the narrower limit from A6 upwards; one calculation each, read from the *Run time* field):

| State | Start temperature 0.1 | Start temperature 0.5 |
|---|---|---|
| before the changes | 26.3 s | 25.9 s |
| without pauses, smoothing with a table of weights | 14.7 s | 15.4 s |
| own logarithm in addition | **6.4 s** | **6.5 s** |
| Entropy, the same in all three states | 6.42802 | 6.40600 |

The steps are explained in section 1.4.

**Entropy minimizer, measured under Linux only** (recording with 85 keys, time according to the *Run time* field, before the own logarithm was added; the tuning curves stayed the same):

| Mode | before | changed part only | without pauses in addition |
|---|---|---|---|
| Systematic search | 3.5 s | 3.0 s | 0.8 s |
| classic, accuracy *Standard* | 4.9 s | 3.7 s | 1.5 s |
| classic, accuracy *High* | 5.1 s | 3.8 s | 1.6 s |
| staged, accuracy *High* | 4.4 s | 3.4 s | 1.2 s |

In these measurements a lower entropy did **not** mean that fifths and octaves became more accurate in computation.

## 7. Known limitations

- *Measure pitch* has been tested on a real piano with A4 at about 429 Hz, which is about 44 cents below 440 Hz. Larger deviations have only been checked with artificial piano tones so far.
- While recording, the program compares flat strings with the neighbouring keys already recorded. This has been checked with piano recordings from the internet that were detuned artificially, but not on a real piano yet.
- The noise filter for tuning has been checked with piano recordings and noises from the internet, on a real piano only briefly so far.
- `.ept` files saved with the algorithm *Standard tunings* cannot be opened in version 2.2.0 and earlier versions.
- The *Quality* bar and the hint "2 pitches" in recording mode have been checked with a few recordings. The detection of disturbing noises, the comparison with the neighbouring keys and the rejection of recordings without clear partials have been checked with stored recordings and mixtures of tones and noises, and with version 2.6.1 on a phone at a real piano, where not all keys were recorded.
- The new translations have not been checked by native speakers yet.
- The spectrum is stored only up to about 10.5 kHz. Therefore only a few overtones of the highest keys are visible after the recording. That the live curve extends beyond this has not been checked with a real recording yet.
- The extensions were built and used in the complete program under **Windows**. For Linux and macOS there is no confirmed build of this state yet. The Android app has been tried on a Samsung Galaxy A52 with Android 14, see [ANDROID.md](ANDROID.md).

