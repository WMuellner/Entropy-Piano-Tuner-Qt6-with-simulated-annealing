/*****************************************************************************
 * Copyright 2016 Haye Hinrichsen, Christoph Wick
 *
 * This file is part of Entropy Piano Tuner.
 *
 * Entropy Piano Tuner is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or (at your
 * option) any later version.
 *
 * Entropy Piano Tuner is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * Entropy Piano Tuner. If not, see http://www.gnu.org/licenses/.
 *****************************************************************************/

//=============================================================================
//                       Iterative entropy minimization
//=============================================================================

#include "entropyminimizer.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "core/system/eptexception.h"
#include "core/math/mathtools.h"
#include "core/system/log.h"


ALGORITHM_CPP_START(entropyminimizer)

//-----------------------------------------------------------------------------
//                             Constructor
//-----------------------------------------------------------------------------

EntropyMinimizer::EntropyMinimizer(const Piano &piano, const AlgorithmFactoryDescription &description) :
    EntropyAlgorithm(piano, description)
{
}


//-----------------------------------------------------------------------------
//             Set spectral components for a specific key range
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Load only the spectra of a specific key range into the accumulator
///
/// Used during the initial temperament stage (e.g., D4-E5) so that entropy
/// minimization operates exclusively on the central octave without interference
/// from un-tuned bass or treble partials.
/// \param minKey : Index of the lowest active key
/// \param maxKey : Index of the highest active key
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::setActiveSpectralComponents(int minKey, int maxKey)
{
    mAccumulator.assign(NumberOfBins, 0);
    for (int k = minKey; k <= maxKey; ++k)
    {
        Key &key = mKeys[k];
        SpectrumType &spectrum = key.getSpectrum();
        int recorded_pitch = getRecordedPitchET440AsInt(k);
        int pitchdiff = mPitch[k] - recorded_pitch;

        addToAccumulator(spectrum, pitchdiff, 1);
    }
}


//-----------------------------------------------------------------------------
//           Single zero-temperature Monte Carlo optimization stage
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Execute one zero-temperature Monte Carlo minimization stage
///
/// Runs the iterative zero-temperature Monte Carlo loop on a specified range
/// of keys while optionally keeping an inner temperament block locked.
/// Both single-key fluctuations and section shifts respect the active range,
/// the locked anchor region, and the bounding envelopes around equal
/// temperament and the initial tuning curve.
/// \param minActiveKey : Lowest key index included in optimization
/// \param maxActiveKey : Highest key index included in optimization
/// \param lockMinKey : Lowest key index of locked anchor (-1 if none)
/// \param lockMaxKey : Highest key index of locked anchor (-1 if none)
/// \param fullAccumulator : True to sum all piano keys, false for active range only
/// \param generator : Reference to the Mersenne Twister RNG
/// \param stepsToFinish : Step threshold for termination (-1 for infinite)
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::runZeroTempStage(int minActiveKey,
                                        int maxActiveKey,
                                        int lockMinKey,
                                        int lockMaxKey,
                                        bool fullAccumulator,
                                        std::mt19937 &generator,
                                        int stepsToFinish,
                                        double initialMethodRatio)
{
    const int cents = 20;
    const int stepsUntilReset = 10000;
    std::binomial_distribution<int> binomial(cents);
    std::uniform_int_distribution<int> keydist(minActiveKey, maxActiveKey);
    std::uniform_real_distribution<double> probdist(0.0, 1.0);

    // Reload accumulator consistently depending on whether stage is isolated or global
    auto reloadAccumulator = [&]()
    {
        if (fullAccumulator) setAllSpectralComponents();
        else setActiveSpectralComponents(minActiveKey, maxActiveKey);
    };

    // Check if key is within active bounds, unlocked, recorded, and not reference A4
    auto isKeyEditable = [&](int k) -> bool
    {
        if (k == mKeyNumberOfA4) return false;
        if (k < minActiveKey || k > maxActiveKey) return false;
        if (lockMinKey >= 0 && k >= lockMinKey && k <= lockMaxKey) return false;
        if (!mKeys[k].isRecorded()) return false;
        return true;
    };

    // Abort stage early if no editable keys exist in the selected range
    int editableKeys = 0;
    for (int k = minActiveKey; k <= maxActiveKey; ++k)
        if (isKeyEditable(k)) ++editableKeys;
    if (editableKeys == 0) return;

    reloadAccumulator();
    double H = recomputeEntropy();
    LogI("STAGE START [%d..%d], locked [%d..%d], H=%lf.",
         minActiveKey, maxActiveKey, lockMinKey, lockMaxKey, H);

    uint64_t attemptsCounter = 0;
    uint64_t updatesSinceLastChange = 0;

    // Accept move and decay stagnation counter
    auto acceptUpdate = [&H, &updatesSinceLastChange](double Hnew)
    {
        H = Hnew;
        LogI("ENTROPY H=%lf.", H);
        updatesSinceLastChange /= 2;
    };

    // Disable section shifts during isolated temperament stage (only single-key moves)
//    double methodRatio = fullAccumulator ? 1.0 : 0.0;
	double methodRatio = fullAccumulator ? initialMethodRatio : 0.0;   // claude.ai

    double lastProgress = 0.0;
    double pbAcc = 0.0;
    double pbVel = 0.0;
    int shownPermille = -1;

    if (stepsToFinish < 0) showUnknownDuration();

    // Main zero-temperature Monte Carlo loop
    while (not terminateThread())
    {
        updateRunTime();
        showCurrentState(H);
        ++attemptsCounter;
        ++updatesSinceLastChange;

        // Update progress bar and check convergence criterion
        if (stepsToFinish > 0)
        {
            double progress = static_cast<double>(updatesSinceLastChange) / stepsToFinish;
            progress = std::max(progress, lastProgress);
            pbAcc = std::max(-1.0, std::min(1.0, (progress - lastProgress)));
            pbVel += pbAcc * 1.0;
            pbVel = std::max(0.0, pbVel);
            progress = pbVel * 0.001;
            lastProgress = progress;
            // Send only visible changes, not a message for every step
            const int permille = static_cast<int>(1000 * progress);
            if (permille != shownPermille)
            {
                shownPermille = permille;
                showCalculationProgress(progress);
            }
            if (progress > 1.0) break;
        }

        // Apply manual user adjustments to the tuning curve if key is editable
        if (applyManualChanges(isKeyEditable)) H = recomputeEntropy();

        // Avoid the accumulation of rounding errors
        if (attemptsCounter % stepsUntilReset == 0)
        {
            reloadAccumulator();
            H = recomputeEntropy();
        }

        // Select a random editable key for the next trial move
        int keynumber;
        do { keynumber = keydist(generator); } while (!isKeyEditable(keynumber));

        if (probdist(generator) >= methodRatio)
        {
            // (a) Single-key fluctuation within allowed cubic envelopes
            int oldpitch = mPitch[keynumber];
            int newpitch;
            int guard = 0;
            do {
                newpitch = oldpitch + binomial(generator) - cents / 2;
                ++guard;
            } while ((!isPitchWithinBounds(keynumber, newpitch) || newpitch == oldpitch) &&
                     guard < 50 &&
                     not terminateThread());

            if (!isPitchWithinBounds(keynumber, newpitch) || newpitch == oldpitch) continue;

            double Hnew = computeTrialEntropy(keynumber, newpitch);
            if (Hnew < H)
            {
                acceptTrial();
                acceptUpdate(Hnew);
            }
        }
        else
        {
            // (b) Collective section shift (+/- 1 cent) bounded by locked center & envelopes
            const std::vector<int> savePitch(mPitch);
            const SpectrumType saveAccumulator(mAccumulator);
            const std::vector<double> saveTerms(mEntropyTerms);
            const double saveTermSum = mEntropyTermSum;
            const double saveIntensitySum = mIntensitySum;

            double Hnew = H;
            auto shiftKey = [&](int k, int cent)
            {
                if (not isKeyEditable(k) or not isPitchWithinBounds(k, mPitch[k] + cent)) return;
                Hnew = computeTrialEntropy(k, mPitch[k] + cent);
                acceptTrial();
            };

            int sign = (probdist(generator) < 0.5 ? 1 : -1);
            if (keynumber < mKeyNumberOfA4)
            {
                int upperBound = (lockMinKey >= 0 && keynumber < lockMinKey)
                                 ? std::min(keynumber, lockMinKey - 1)
                                 : keynumber;
                for (int k = minActiveKey; k <= upperBound; ++k)
                    shiftKey(k, sign);
            }
            else
            {
                int lowerBound = (lockMaxKey >= 0 && keynumber > lockMaxKey)
                                 ? std::max(keynumber, lockMaxKey + 1)
                                 : keynumber;
                for (int k = lowerBound; k <= maxActiveKey; ++k)
                    shiftKey(k, sign);
            }
            if (Hnew < H)
            {
                acceptUpdate(Hnew);
                methodRatio *= 0.995;
            }
            else
            {
                mPitch = savePitch;
                mAccumulator = saveAccumulator;
                mEntropyTerms = saveTerms;
                mEntropyTermSum = saveTermSum;
                mIntensitySum = saveIntensitySum;
            }
        }
    }

    // The last changes may not have been shown yet
    showCurrentState(H, true);
}


//-----------------------------------------------------------------------------
//   Define a heuristic function for the allowed tolerance during Monte Carlo
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Allowed tolerance of the tuning curve during the Monte Carlo process
///
/// In order to avoid false minima, we further restrict the allowed range of
/// the tuning curve. This function returns the allowed tolerance in cents
/// around the initial condition defined above. It is defined heuristically.
/// \param keynumber : Number of the key
///////////////////////////////////////////////////////////////////////////////

int EntropyMinimizer::getTolerance (int keynumber)
{
    return MathTools::roundToInteger(cubicEnvelope(keynumber, 30, 15, 5, 15, 30));
}


//-----------------------------------------------------------------------------
//               Entropy minimization (the very center of the EPT)
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
//               Entropy minimization (the very center of the EPT)
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Entropy minimizer
///
/// Orchestrates the zero-temperature Monte Carlo optimization. Depending on
/// the "stagedTuning" parameter, it either optimizes all keys simultaneously
/// in a single global pass (classic EPT behavior) or executes a three-stage
/// human-tuner workflow: first establishing the central temperament (D4-E5),
/// then tuning bass and treble against the locked center, and finally
/// releasing all keys for a global fine-tuning pass.
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::minimizeEntropy()
{
    // Create random device for probabilistic seeding
    std::random_device rd;
    int user_seed = mSettings.getIntParameter("seed");
    std::mt19937 generator((user_seed == 0) ? rd() : user_seed);

    setPitchesToInitialCurve();

    findSpectralSections();

    // Map accuracy setting to convergence step threshold
    int stepsToFinish = 100;
    std::string accuracy = mSettings.getStringParameter("accuracy");
    if (accuracy == "low") { stepsToFinish = 50; }
    else if (accuracy == "standard") { stepsToFinish = 100; }
    else if (accuracy == "high") { stepsToFinish = 150; }
    else if (accuracy == "infinite") { stepsToFinish = -1; }
    else { LogE("Accuracy %s is not supported, using standard.", accuracy.c_str()); }

    LogV("Accuracy is %s, using %d as max steps.", accuracy.c_str(), stepsToFinish);

    // Deterministic alternative to the random search, independent of accuracy, seed and stages
    if (mSettings.getBoolParameter("systematicSearch"))
    {
        showUnknownDuration();      // the number of passes is not known in advance
        runSystematicSearch();
        return;
    }

    bool stagedTuning = mSettings.getBoolParameter("stagedTuning");

    if (!stagedTuning)
    {
        // Classic EPT mode: optimize all keys simultaneously without locks
        runZeroTempStage(0, mNumberOfKeys - 1, -1, -1, true, generator, stepsToFinish, 1.0);
    }
    else
    {
        // Staged mode: define central temperament range (B3/H3 to G5 around A4)
        int tempMin = std::max(0, mKeyNumberOfA4 - 10);
        int tempMax = std::min(mNumberOfKeys - 1, mKeyNumberOfA4 + 10);

        // Stage 1: Isolated temperament optimization (D4-E5) with A4 fixed
        int stage1Steps = (stepsToFinish > 0) ? stepsToFinish * 5 : 500;
        runZeroTempStage(tempMin, tempMax, -1, -1, false, generator, stage1Steps, 0.0);
        if (terminateThread()) return;

        // Stage 2: Global optimization of bass and treble against locked D4-E5 anchor
        int stage2Steps = (stepsToFinish > 0) ? stepsToFinish : 100;
        runZeroTempStage(0, mNumberOfKeys - 1, tempMin, tempMax, true, generator, stage2Steps, 0.45);
        if (terminateThread()) return;

        // Stage 3: Unlock D4-E5 for final unconstrained global balancing
        runZeroTempStage(0, mNumberOfKeys - 1, -1, -1, true, generator, stepsToFinish, 0.15);
    }
}

ALGORITHM_CPP_END
