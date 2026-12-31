/*****************************************************************************
 * Copyright 2026 Walter Müllner, based on original by Haye Hinrichsen, Christoph Wick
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

#include "humantunersa.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "core/system/eptexception.h"
#include "core/math/mathtools.h"
#include "core/system/log.h"


ALGORITHM_CPP_START(humantunersa)

/// Lowest temperature of the simulated annealing, relative to the mean
/// entropy increase of a random change of the initial tuning curve
static const double TemperatureEnd = 0.008;

//-----------------------------------------------------------------------------
//                             Constructor
//-----------------------------------------------------------------------------

HumanTunerSA::HumanTunerSA(const Piano &piano, const AlgorithmFactoryDescription &description) :
    EntropyAlgorithm(piano, description)
{
}


//-----------------------------------------------------------------------------
//             Worker function running in an independent thread
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Run the calculation and keep the displayed phase up to date
///////////////////////////////////////////////////////////////////////////////

void HumanTunerSA::algorithmWorkerFunction()
{
    EntropyAlgorithm::algorithmWorkerFunction();

    // Stopped before the end: do not keep showing the last stage
    if (mParameters->getStringParameter("phase") != "done")
    {
        showPhase("ready");
        mParameters->setDoubleParameter("temperature", 0.0);
    }
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Show the current phase in the algorithm dialog
/// \param phase : Name of the phase as defined in humantunersa.xml
///////////////////////////////////////////////////////////////////////////////

void HumanTunerSA::showPhase(const std::string &phase)
{
    mParameters->setStringParameter("phase", phase);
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

int HumanTunerSA::getTolerance (int keynumber)
{
    double toleranceA0 = 35;
    double toleranceA2 = 20;
    double toleranceA4 = 12;
    double toleranceA6 = 20;
    double toleranceA7 = 35;

    std::string model = mSettings.getStringParameter("tuningModel");
    if (model == "strict")
    {
        toleranceA0 = 30; toleranceA2 = 15; toleranceA4 = 5;
        toleranceA6 = 15; toleranceA7 = 30;
    }
    else if (model == "wide")
    {
        toleranceA0 = 45; toleranceA2 = 30; toleranceA4 = 20;
        toleranceA6 = 30; toleranceA7 = 45;
    }

    const int tolerance = MathTools::roundToInteger(
                cubicEnvelope(keynumber, toleranceA0, toleranceA2,
                              toleranceA4, toleranceA6, toleranceA7));

    // From A6 upwards at most +/-15 cents in all models. Only few partials can
    // be measured there, at the very top only the fundamental is left. With a
    // wider range single keys can "break away" from their neighbours.
    const int maxToleranceTreble = 15;
    if (keynumber >= mKeyNumberOfA4 + 24) return std::min(tolerance, maxToleranceTreble);
    return tolerance;
}


//-----------------------------------------------------------------------------
//                           Simulated annealing
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Simulated annealing of all keys with a single cooling run
///
/// Changes of single keys are accepted if the entropy decreases, or with the
/// probability exp(-dH/T) if it increases by dH. The temperature T decreases
/// exponentially, the maximal step size linearly from 8 cents to 1 cent.
/// The scale of T is the mean entropy increase measured at the beginning,
/// so it adapts itself to the piano. A higher start temperature would destroy
/// the initial curve. The start temperature relative to this scale is a
/// parameter: higher values can lower the entropy slightly, but the
/// curve becomes less even.
/// \param generator : Random number generator
///////////////////////////////////////////////////////////////////////////////

void HumanTunerSA::runAnnealing(std::mt19937 &generator)
{
    const int maxStep = 8;              // in cents
    const int stepsUntilReset = 10000;  // avoids the accumulation of rounding errors

    std::vector<int> keys;
    for (int k = 0; k < mNumberOfKeys; ++k)
        if (isKeyEditable(k)) keys.push_back(k);
    if (keys.empty()) return;

    std::uniform_int_distribution<size_t> keydist(0, keys.size() - 1);
    std::uniform_real_distribution<double> probdist(0.0, 1.0);
    auto randomStep = [&generator, &probdist](int maximum)
    {
        const int step = std::uniform_int_distribution<int>(1, maximum)(generator);
        return probdist(generator) < 0.5 ? -step : step;
    };

    // Number of steps depending on the accuracy
    const std::string accuracy = mSettings.getStringParameter("accuracy");
    const int stepsPerKey = (accuracy == "low" ? 400 : accuracy == "high" ? 4800 : 1200);
    const int steps = stepsPerKey * static_cast<int>(keys.size());

    const double temperatureStart = std::max(0.1, std::min(0.5,
                mSettings.getDoubleParameter("startTemperature")));

    double H = resetEntropy();

    // Measure the mean entropy increase of a random change
    double increase = 0;
    int increases = 0;
    const int trials = std::max(120, 4 * static_cast<int>(keys.size()));
    for (int trial = 0; trial < trials; ++trial)
    {
        const int keynumber = keys[keydist(generator)];
        const int pitch = mPitch[keynumber] + randomStep(maxStep);
        if (not isPitchWithinBounds(keynumber, pitch)) continue;
        const double deltaH = computeTrialEntropy(keynumber, pitch) - H;
        if (deltaH <= 0) continue;
        increase += deltaH;
        ++increases;
    }
    const double scale = (increases > 0 ? increase / increases : 1e-3);
    const double cooling = std::pow(TemperatureEnd / temperatureStart, 1.0 / steps);
    double T = temperatureStart * scale;
    LogI("Annealing: H=%lf, T=%e ... %e, %d steps", H, T, TemperatureEnd * scale, steps);

    std::vector<int> bestPitch = mPitch;
    double bestH = H;
    int shownPermille = -1;

    for (int step = 0; step < steps and not terminateThread(); ++step, T *= cooling)
    {
        const int permille = static_cast<int>(1000.0 * step / steps);
        if (permille != shownPermille)
        {
            shownPermille = permille;
            showCalculationProgress(permille / 1000.0);
            mParameters->setDoubleParameter("temperature", T);
        }
        showCurrentState(H);

        if (applyManualChanges([this](int k) { return isKeyEditable(k); }))
        {
            H = bestH = resetEntropy();
            bestPitch = mPitch;
        }
        else if (step % stepsUntilReset == 0) H = resetEntropy();

        const int keynumber = keys[keydist(generator)];
        const int stepsize = std::max(1, MathTools::roundToInteger(
                                          1 + (maxStep - 1) * (1 - static_cast<double>(step) / steps)));
        const int pitch = mPitch[keynumber] + randomStep(stepsize);
        if (not isPitchWithinBounds(keynumber, pitch)) continue;

        const double Hnew = computeTrialEntropy(keynumber, pitch);
        if (Hnew < H or probdist(generator) < std::exp((H - Hnew) / T))
        {
            acceptTrial();
            H = Hnew;
            if (H < bestH)
            {
                bestH = H;
                bestPitch = mPitch;
            }
        }
    }

    // Continue with the best curve found
    mPitch = bestPitch;
    showCurrentState(resetEntropy(), true);
}


//-----------------------------------------------------------------------------
//               Entropy minimization (the very center of the EPT)
//-----------------------------------------------------------------------------

void HumanTunerSA::minimizeEntropy()
{
    std::random_device rd;
    int user_seed = mSettings.getIntParameter("seed");
    std::mt19937 generator((user_seed == 0) ? rd() : user_seed);

    setPitchesToInitialCurve();

    findSpectralSections();

    showPhase("annealing");
    runAnnealing(generator);
    if (terminateThread()) return;

    showPhase("final_search");
    mParameters->setDoubleParameter("temperature", 0.0);
    runSystematicSearch();
    if (terminateThread()) return;

    showPhase("done");
}

ALGORITHM_CPP_END
