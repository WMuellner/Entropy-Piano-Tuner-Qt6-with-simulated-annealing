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

#include "algorithm.h"
#include <cmath>
#include "../messages/messagehandler.h"
#include "../messages/messagekeyselectionchanged.h"
#include "../messages/messagechangetuningcurve.h"
#include "../messages/messagecaluclationprogress.h"

//-----------------------------------------------------------------------------
//                              Constructor
//-----------------------------------------------------------------------------

////////////////////////////////////////////////////////////////////////////////
/// \brief Constructor of a tuning Algorithm
/// \param piano : Reference to the piano of wich a copy will be create
/// \param description : Description of type AlgorithmFactoryDescription
////////////////////////////////////////////////////////////////////////////////

Algorithm::Algorithm(const Piano &piano, const AlgorithmFactoryDescription &description) :
    mPiano(piano),
    mFactoryDescription(description),
    mParameters(piano.getAlgorithmParameters().getPreparedParameters(description.getAlgorithmName())),
    mSettings(*mParameters),
    mKeyboard(mPiano.getKeyboard()),
    mKeys(mKeyboard.getKeys()),
    mNumberOfKeys(mKeyboard.getNumberOfKeys()),
    mKeyNumberOfA4(mKeyboard.getKeyNumberOfA4())
{
}


//-----------------------------------------------------------------------------
//                   Thread worker function of the algorithm
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Thread worker function of the Algorithm
///////////////////////////////////////////////////////////////////////////////

void Algorithm::workerFunction_impl()
{
    setThreadName("Algorithm");
    LogI("Start calculation.");
    MessageHandler::send<MessageCaluclationProgress>
            (MessageCaluclationProgress::CALCULATION_STARTED);

    mStartTime = std::chrono::steady_clock::now();
    updateRunTime();

    // Do not keep showing the metrics of the previous calculation
    for (const char *id : {"fifthDeviation", "octaveDeviation", "curveRoughness",
                           "entropyRecorded", "fifthDeviationRecorded",
                           "octaveDeviationRecorded", "curveRoughnessRecorded"})
        setResultParameter(id, 0);

    // Call the worker function of the algorithm from here
    algorithmWorkerFunction();
    updateRunTime();

    // After completion of the algorithm, deselect all keys.
    MessageHandler::send<MessageKeySelectionChanged>(-1,nullptr);

    MessageHandler::send<MessageCaluclationProgress>
            (MessageCaluclationProgress::CALCULATION_ENDED);
    LogI("End of calculation");
}


//-----------------------------------------------------------------------------
//                         Update the tuning curve
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Update the tuning curve
/// \param keynumber : Number of the key where the update takes place
/// \param frequency : Frequency to which the tuning curve is set
///////////////////////////////////////////////////////////////////////////////

void Algorithm::updateTuningCurve(int keynumber, double frequency)
{
    EptAssert (keynumber>=0 and keynumber<mNumberOfKeys,"Range of keynumber");
    mKeyboard[keynumber].setComputedFrequency(frequency);
    MessageHandler::send<MessageChangeTuningCurve>(keynumber,frequency);
}


//-----------------------------------------------------------------------------
//                         Show calculation progress
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Transmit the current percentage of progress to the messaging system
///
/// \param percentage : value in [0,1], corresponding to 0% and 100%
///////////////////////////////////////////////////////////////////////////////

void Algorithm::showCalculationProgress (double fraction)
{
    updateRunTime();
    MessageHandler::send<MessageCaluclationProgress>
            (MessageCaluclationProgress::CALCULATION_PROGRESSED,fraction);
}


//-----------------------------------------------------------------------------
//                         Show calculation progress
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Transmit the current percentage of progress to the messaging system
///
/// \param key : reference to the key that is being processed, converted
/// to a percentage. The progress value is reconstructed from the measured
/// frequency.
/// \param start : The starting value of the progress value
/// \param range : The range of the progress value (start ... start+range)
///////////////////////////////////////////////////////////////////////////////

void Algorithm::showCalculationProgress (const Key &key,
                                                  double start, double range)
{
    double k = mKeyNumberOfA4 + 12 * std::log(key.getRecordedFrequency()/440.0)/log(2);
    showCalculationProgress(start+range*k/mNumberOfKeys);
}


//-----------------------------------------------------------------------------
//                   Show that the duration is not predictable
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Tell the user interface that the remaining work cannot be computed.
///
/// The progress bar then shows activity instead of a percentage. The next call
/// of showCalculationProgress switches back to a percentage.
///////////////////////////////////////////////////////////////////////////////

void Algorithm::showUnknownDuration ()
{
    updateRunTime();
    MessageHandler::send<MessageCaluclationProgress>
            (MessageCaluclationProgress::CALCULATION_DURATION_UNKNOWN);
}


//-----------------------------------------------------------------------------
//                              Update the run time
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Write the elapsed time in seconds to the parameter "runtime"
///
/// The value is rounded to 0.1 s. Algorithms without this parameter are not
/// affected. The function is cheap and may be called in every step.
///////////////////////////////////////////////////////////////////////////////

void Algorithm::updateRunTime ()
{
    const std::chrono::duration<double> elapsed =
            std::chrono::steady_clock::now() - mStartTime;
    const double runTime = std::floor(elapsed.count() * 10) / 10;
    if (runTime == mRunTime) return;
    mRunTime = runTime;
    if (mParameters->hasDoubleParameter("runtime"))
        mParameters->setDoubleParameter("runtime", runTime);
}


//-----------------------------------------------------------------------------
//                    Compute metrics of the tuning curve
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Write a result rounded to 0.1 to the parameters, if it exists there
///////////////////////////////////////////////////////////////////////////////

void Algorithm::setResultParameter (const std::string &id, double value)
{
    if (mParameters->hasDoubleParameter(id))
        mParameters->setDoubleParameter(id, std::floor(value * 10 + 0.5) / 10);
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Compute metrics of a tuning (root mean square, in cents)
///
/// - fifthDeviation: 3rd partial of the lower key against the 2nd partial of
///   the upper key, compared with the equally tempered fifth.
/// - octaveDeviation: 2nd partial of the lower key against the 1st partial of
///   the upper key, compared with the beatless octave.
/// - curveRoughness: deviation of a key from the straight line through its
///   neighbours (second difference).
///
/// The lower key runs from A2 to A5. The partials are computed from the
/// inharmonicity, so this function has to be called after the missing
/// inharmonicity values have been extrapolated. Intervals without a valid
/// inharmonicity are skipped. Algorithms without these parameters are not
/// affected.
///
/// The fifths and the roughness only make sense for equal temperament. If an
/// algorithm uses another temperament on purpose, its deviation from equal
/// temperament is subtracted first, so that the metrics describe the stretch.
/// \param frequencies : Frequency of each key, 0 if it is unknown. A common factor
/// (concert pitch) has no influence, because only intervals are evaluated.
/// \param temperament : Deviation of each key from equal temperament in cents.
/// Leave it empty for equal temperament.
/// \param suffix : Appended to the names of the parameters
///////////////////////////////////////////////////////////////////////////////

void Algorithm::computeTuningMetrics (const std::vector<double> &frequencies,
                                      const std::vector<double> &temperament,
                                      const std::string &suffix)
{
    auto cents = [] (double ratio) { return 1200.0 * std::log(ratio) / std::log(2.0); };

    // Deviation of the pitch from the temperament
    auto pitch = [this,cents,&frequencies,&temperament] (int k)
    {
        const double offset = temperament.empty() ? 0.0 : temperament.at(k);
        return cents(frequencies.at(k) / 440.0)
               - 100.0*(k-mKeyNumberOfA4) - offset;
    };

    // Stretch of the n-th partial caused by the inharmonicity
    auto stretch = [this,cents] (int k, int n)
    {
        const double B = mKeyboard[k].getMeasuredInharmonicity();
        return 0.5 * cents((1+n*n*B)/(1+B));
    };

    auto isValid = [this,&frequencies] (int k)
    {
        return k >= 0 and k < mNumberOfKeys
               and frequencies.at(k) > 0
               and mKeyboard[k].getMeasuredInharmonicity() > 0;
    };

    double fifths = 0, octaves = 0, roughness = 0;
    int numberOfFifths = 0, numberOfOctaves = 0, numberOfTriples = 0;

    for (int k = mKeyNumberOfA4-24; k <= mKeyNumberOfA4+12; ++k)
    {
        if (not isValid(k)) continue;
        if (isValid(k+7))
        {
            const double d = pitch(k+7) + stretch(k+7,2) - pitch(k) - stretch(k,3);
            fifths += d*d;
            ++numberOfFifths;
        }
        if (isValid(k+12))
        {
            const double d = pitch(k+12) - pitch(k) - stretch(k,2);
            octaves += d*d;
            ++numberOfOctaves;
        }
        if (isValid(k-1) and isValid(k+1))
        {
            const double d = pitch(k-1) - 2*pitch(k) + pitch(k+1);
            roughness += d*d;
            ++numberOfTriples;
        }
    }

    auto rms = [] (double sum, int n) { return n > 0 ? std::sqrt(sum/n) : 0.0; };
    fifths = rms(fifths, numberOfFifths);
    octaves = rms(octaves, numberOfOctaves);
    roughness = rms(roughness, numberOfTriples);

    setResultParameter("fifthDeviation" + suffix, fifths);
    setResultParameter("octaveDeviation" + suffix, octaves);
    setResultParameter("curveRoughness" + suffix, roughness);
    LogI("%s: fifths %lf, octaves %lf, roughness %lf cents (rms)",
         suffix.empty() ? "Tuning curve" : "Recording", fifths, octaves, roughness);
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the metrics of the final tuning curve and of the recording
///
/// The recorded state of the piano is evaluated in the same way as the tuning
/// curve, with the same inharmonicity and the same temperament. Otherwise the
/// values could not be compared.
/// \param temperament : see computeTuningMetrics()
///////////////////////////////////////////////////////////////////////////////

void Algorithm::updateTuningMetrics (const std::vector<double> &temperament)
{
    std::vector<double> computed, recorded;
    for (const Key &key : mKeys)
    {
        computed.push_back(key.getComputedFrequency());
        recorded.push_back(key.isRecorded() ? key.getRecordedFrequency() : 0);
    }
    computeTuningMetrics(computed, temperament, "");
    computeTuningMetrics(recorded, temperament, "Recorded");
}
