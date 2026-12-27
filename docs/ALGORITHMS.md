# Entropy Piano Tuner (Qt6 Fork) – Technical Documentation

> **PDF Version:** A formatted PDF version of this document including UI screenshots is available at [Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf](Entropy_Piano_Tuner_Qt6_Documentation_EN.pdf).

- **Author of Enhancements:** Walter Müllner (2026), based on original work by Haye Hinrichsen & Christoph Wick
- **Upstream Base:** [Entropy-Piano-Tuner-Qt6](https://github.com/smcoppola/Entropy-Piano-Tuner-Qt6) (ported to Qt 6.10+ / tested with Qt 6.12.0 & 6.12.1, MinGW-w64 15.1)
- **Spectral Analysis:** [FFTW 3.3.11](https://www.fftw.org/download.html) (`thirdparty/fftw3`) using `qmake`
- **Localization:** Full support across all 9 EPT languages (`de`, `en`, `es`, `fr`, `ko`, `pl`, `pt`, `ru`, `zh`)
- **License:** GNU General Public License v3.0 (GPLv3)

---

## 1. Overview of Algorithmic Enhancements

The **Entropy Piano Tuner (EPT)** computes piano tunings by minimizing the Shannon entropy $H$ of the superposed logarithmic spectra of all keys stored in the accumulator (`mAccumulator`). This fork introduces two complementary optimization approaches:

1. **`HumanTunerSA` (New Algorithm Plugin):** A multi-stage *Simulated Annealing* optimizer that emulates the workflow of a human piano tuner (temperament setting on D4–E5 $ightarrow$ anchored full-keyboard tuning $ightarrow$ free global reheating $ightarrow$ $T=0$ polishing) with automatic initial temperature calibration and temperature-coupled step sizes.
2. **`EntropyMinimizer` (Enhanced Classic Algorithm):** Extends the original zero-temperature Monte Carlo optimizer with a *Staged tuning (temperament first)* mode and a dual cubic bounding envelope to prevent semitone jumps.

---

## 2. New Algorithm: `HumanTunerSA` (Simulated Annealing)

Implemented in `humantunersa.h`, `humantunersa.cpp`, and `humantunersa.xml` under the name **"Human Tuner, with simulated annealing (D4–E5)"**.

### 2.1 Initialization and Dual Cubic Bounding Envelopes

Before stochastic optimization begins, `ComputeInitialTuningCurve()` constructs a physically informed initial stretch curve from the measured (and extrapolated) inharmonicity $B$ (defining a linear section between A3 and A5, then iteratively matching partials 4:2 / 2:1 in the treble and 6:3 / 10:5 in the bass).

To prevent the optimizer from locking onto adjacent semitones ($\pm 100$ cents) even if an inharmonicity measurement is noisy, `isPitchWithinBounds(keynumber, pitch)` enforces two cubic polynomial envelopes on every candidate move:

| Bounding Profile | A0 | A2 | A4 | A6 | A7 |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Hard ET Cap** (`getMaxDeviationFromET`) | ±65 ct | ±40 ct | ±25 ct | ±40 ct | ±65 ct |
| **Tolerance Model: Strict** (Original EPT) | ±30 ct | ±15 ct | ±5 ct | ±15 ct | ±30 ct |
| **Tolerance Model: Human Tuner** (Default) | ±35 ct | ±20 ct | ±12 ct | ±20 ct | ±35 ct |
| **Tolerance Model: Wide** | ±45 ct | ±30 ct | ±20 ct | ±30 ct | ±45 ct |

### 2.2 Automatic Calibration of Initial Temperature ($T_{	ext{start}}$)

At the start of each optimization stage, `runOptimizationStage()` dynamically calibrates $T_{	ext{start}}$ to match the specific spectral characteristics of the recorded piano:

1. It performs `calTrials = max(120, editableKeys * 4)` random single-key trial moves within `[-stepMaxInitial, +stepMaxInitial]` (3 cents for the central temperament, 8 cents globally).
2. For all entropy-increasing moves ($\Delta H > 0$), the average uphill cost $\Delta H_{	ext{avg}} = 	ext{sumPosDeltaH} / 	ext{countPosDeltaH}$ is calculated.
3. The starting temperature is calibrated to yield an initial uphill acceptance probability of approximately **38%** (with stopping threshold $T_{\min} = T_{	ext{start}} 	imes 10^{-4}$):

$$T_{	ext{start}} = -rac{	ext{sumPosDeltaH} / 	ext{countPosDeltaH}}{\ln(0.38)} \quad (	ext{fallback: } 10^{-4} 	ext{ if } 	ext{countPosDeltaH} = 0)$$

### 2.3 Cooling Schedules and Temperature-Coupled Step Size

The user-selectable `accuracy` parameter (*Cooling speed*) controls the geometric cooling factor $lpha$ (`T *= alpha`) and the number of Monte Carlo steps per temperature level (`stepsPerTemp = stepsMultiplier * editableKeys`):

| Setting (`accuracy`) | Cooling Factor $lpha$ | Steps Multiplier | Steps / Temp (87 Keys) |
| :--- | :---: | :---: | :---: |
| **Fast (coarse)** (`low`) | `0.80` | `15` | 1,305 |
| **Medium (balanced)** (`standard`) | `0.90` | `25` | 2,175 |
| **Slow (thorough)** (`high`) | `0.95` | `40` | 3,480 |

During cooling, the maximum mutation step size tapers linearly with the temperature ratio $	ext{ratio} = T / T_{	ext{phaseStart}}$ from `stepMax` down to **1 cent**:

$$	ext{currentMaxStep} = \max\left(1, 	ext{round}\left(1 + (	ext{stepMax} - 1) \cdot rac{T}{T_{	ext{phaseStart}}}ight)ight)$$

A candidate move with $\Delta H = H_{	ext{new}} - H \ge 0$ is accepted via the Metropolis criterion if $	ext{rand}(0, 1) < \exp(-\Delta H / T)$. Both single-key fluctuations (a) and collective $\pm 1$-cent section shifts (b, weighted by `methodRatio` decaying by `0.995` per accepted shift) are combined. Unrecorded keys or keys with `getRecognitionQuality() < 0.15` are automatically skipped.

### 2.4 Three-Stage Workflow and Reheating Architecture

In `HumanTunerSA::minimizeEntropy()`, optimization runs across three sequential stages exposed via the live read-only parameter `phase` (*Current Stage*):

| Stage / Phase ID | Active Keys | Accumulator | Algorithmic Parameters & Purpose |
| :--- | :--- | :--- | :--- |
| **Stage 1: Temperament**<br>`temp_sa` $ightarrow$ `temp_polish` | D4–E5 (15 keys, `A4 ± 7`, A4 fixed) | Isolated (D4–E5 only) | `tempFactor = 1.00`, `stepMax = 3 ct`, single-key moves only (`methodRatio = 0.0`), followed by $T=0$ polishing. Establishes a clean central temperament free from bass/treble interference. |
| **Stage 2: Global SA**<br>`global_sa` | All 88 keys, with **D4–E5 locked** | Full (all 88 keys) | `tempFactor = 1.00`, `stepMax = 8 ct`, `initialMethodRatio = 0.45`, no intermediate polishing. Tunes bass and treble consistently against the anchored center. |
| **Stage 3: Reheating & Polishing**<br>`global_reheat1`<br>`global_reheat2`<br>`global_polish` | All 88 keys (**D4–E5 unlocked**, A4 fixed) | Full (all 88 keys) | Two-step global reheating:<br>• `global_reheat1`: `tempFactor = 0.85`, `stepMax = 6 ct`, `methodRatio = 0.45`<br>• `global_reheat2`: `tempFactor = 0.25`, `stepMax = 3 ct`, `methodRatio = 0.15`<br>• `global_polish`: Deterministic 1-cent fine balancing at $T = 0$. |

---

## 3. Classic Algorithm Enhancement: Staged Tuning

The original zero-temperature optimizer (`entropyminimizer.cpp` / `entropyminimizer.xml`) has been extended with the boolean option `stagedTuning` (**"Staged tuning (temperament first)"**):

- **Classic Mode (`stagedTuning = false`):** Optimizes all keys simultaneously in a single zero-temperature Monte Carlo pass (`runZeroTempStage`).
- **Staged Tuning Mode (`stagedTuning = true`):** Splits the zero-temperature optimization into three sequential phases:
  1. **Phase 1 (Isolated Temperament D4–E5):** Optimizes only the 15 keys around A4 (`mKeyNumberOfA4 - 7` to `+ 7`) using an isolated accumulator (`fullAccumulator = false`), disabled section shifts (`methodRatio = 0.0`), and a $5	imes$ convergence budget (`stage1Steps = stepsToFinish * 5` or `500`).
  2. **Phase 2 (Anchored Full-Keyboard Tuning):** Switches to the full 88-key accumulator while locking D4–E5 (`lockMinKey` to `lockMaxKey`), aligning bass and treble partials with the central temperament.
  3. **Phase 3 (Unconstrained Global Fine-Tuning):** Unlocks D4–E5 and performs a final global zero-temperature pass across all keys.

---

## 4. Localization, System, UI, and Audio Improvements

### 4.1 Complete Multi-Language Support (9 Languages)

All newly added algorithms, parameters, descriptions, stage indicators (*Current Stage*), and UI controls have been translated across all **9 languages supported by Entropy Piano Tuner** (`humantunersa.xml`, `entropyminimizer.xml`, and Qt translation files):

| Code | Language (UI Menu) | `HumanTunerSA` (Algorithm Name) | `Staged Tuning` (Parameter) |
| :--- | :--- | :--- | :--- |
| `en` | English (Default) | Human Tuner, with simulated annealing (D4–E5) | Staged tuning (temperament first) |
| `de` | Deutsch | Klavierstimmer-Modus, mit simulierter Abkühlung (D4–E5) | Mehrstufiges Stimmen (zuerst Temperierung) |
| `es` | Español | Afinador humano, con recocido simulado (D4–E5) | Afinación por etapas (primero el temperamento) |
| `fr` | Français | Accordeur humain, avec recuit simulé (D4–E5) | Accordage par étapes (tempérament d'abord) |
| `ko` | 한국어 | 휴먼 튜너, 담금질 기법 적용 (D4-E5) | 단계별 조율 (음률 우선) |
| `pl` | Polski | Stroiciel ludzki, z symulowanym wyżarzaniem (D4–E5) | Strojenie etapowe (najpierw temperacja) |
| `pt` | Português | Afinador humano, com recozimento simulado (D4–E5) | Afinação por etapas (temperamento primeiro) |
| `ru` | Русский | Настройщик (человек), с имитацией отжига (D4–E5) | Поэтапная настройка (сначала темперация) |
| `zh` | 中文 / 中国 | 人工调音师，模拟退火算法 (D4–E5) | 分阶段调音（优先律制） |

### 4.2 Non-Modal Algorithm Dialog with "Apply" Button & Live Monitoring

The algorithm configuration dialog (*Info of algorithm*) now includes an **Apply** button and can remain open while a calculation is running. Parameter changes can be applied immediately without closing the window, enabling real-time observation of the decreasing **Entropy** (as well as live **Temperature** updates every 200–300 ms and the active **Current Stage** in *Human Tuner SA*).

### 4.3 FFTW 3.3.11 Integration (Qt 6.12 / `qmake`)

The Fast Fourier Transform backend has been updated to **FFTW 3.3.11** and integrated under `thirdparty/fftw3` for the `qmake` build pipeline (tested on Windows with Qt 6.12.0 / 6.12.1 and embedded MinGW-w64 15.1).

### 4.4 Tuning Curve Scaling (±60, ±75, ±100 Cents) and Dual Cent Scale

- Added vertical **cent scales on both left and right axes** of the tuning curve plot.
- Added a **Tuning curve range** option under *Options $ightarrow$ Environment $ightarrow$ General* to scale the vertical axis between **±60 Cent**, **±75 Cent**, and **±100 Cent**.

### 4.5 Audio Settings Fix and Microphone Input Level Meter Reset

- **Audio Settings Restoration:** Fixed Qt6 Audio API initialization issues so that input/output devices and sampling rates (e.g., `44100` Hz) under *Options $ightarrow$ Audio* can be selected and saved reliably again.
- **Microphone Input Level Meter:** Fixed the input level bar in *Volume control* so that it cleanly resets to **0** when the microphone input is deactivated instead of freezing at its last measured value.
