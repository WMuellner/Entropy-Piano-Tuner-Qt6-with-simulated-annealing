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

#include <random>
#include <iostream>
#include <algorithm>
#include <sstream>

#include "core/system/eptexception.h"
#include "core/piano/piano.h"
#include "core/math/mathtools.h"
#include "core/system/timer.h"
#include "core/system/log.h"
#include "core/messages/messagehandler.h"
#include "core/messages/messagechangetuningcurve.h"
#include "core/messages/messagecaluclationprogress.h"

#include "auditorypreprocessing.h"


ALGORITHM_CPP_START(entropyminimizer)

//-----------------------------------------------------------------------------
//                             Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor
/// \param piano : The complete piano structure will be copied from here
///////////////////////////////////////////////////////////////////////////////

EntropyMinimizer::EntropyMinimizer(const Piano &piano,
                                   const AlgorithmFactoryDescription &description) :
    Algorithm(piano, description),
    mAccumulator(NumberOfBins),
    mPitch(mNumberOfKeys),
    mInitialPitch(mNumberOfKeys)
{
    // Define cutoffs for the logarithmic spectra
    // In order to be able to shift them up and down by up to one half tone,
    // there should be a section of 100 cent at each end which is zero.
    double highestfrequency = mPiano.getEqualTempFrequency(mNumberOfKeys-1,0,440)*1.13;
    mLowerCutoff = 100;
    mUpperCutoff = std::min(NumberOfBins-100,
                   MathTools::roundToInteger(ftom(highestfrequency)));
}


//-----------------------------------------------------------------------------
//			   Worker function running in an independent thread
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Main calculation, running in an independent thread.
///
/// This is the main function which carries out the calculation. First it
/// calls the function for auditory preprocessing, then it manages the
/// Monte Carlo iteration.
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::algorithmWorkerFunction()
{
    // show initially a horizontal tuning curve
    for (int k=0; k<mNumberOfKeys; k++)
    {
        double f = mPiano.getEqualTempFrequency(k,0,440);
        mKeyboard[k].setComputedFrequency(f);
        updateTuningCurve(k, f);
    }

    bool success = performAuditoryPreprocessing();

    if (success)
    {
        LogI("Compute initial condition");
        ComputeInitialTuningCurve();

        msleep(500);

        MessageHandler::send<MessageCaluclationProgress>
                (MessageCaluclationProgress::CALCULATION_ENTROPY_REDUCTION_STARTED);

        LogI("Start entropy minimization");
        minimizeEntropy();
        updateTuningMetrics();

        LogI("CalculationManager: Stop calculation");
    }
}



//-----------------------------------------------------------------------------
//			            Message listener and dispatcher
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Message listener and dispatcher for mouse clicks in the tuning curve
///
/// The tuninng curve can be manipulated manually, i.e., individual markers
/// can be moved with the mouse. If the calculation is running this requires
/// to reset the entropy calculation (which is usually higher after the
/// manipulation). This function sets the corresponding flags.
/// \param m : Pointer to the message.
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::handleMessage(MessagePtr m)
{
    EptAssert(m, "Message has to exist!");

    switch (m->getType())
    {
        case Message::MSG_CHANGE_TUNING_CURVE:
        {
            auto message(std::static_pointer_cast<MessageChangeTuningCurve>(m));
            double f = message->getFrequency();
            int keynumber = message->getKeyNumber();
            // The algorithm also receives its own messages. Only react to the user.
            if (message->isManual() and keynumber>=0 and keynumber<mNumberOfKeys)
            {
                LogI ("Manual change of tuning curve during computation");
                {
                    std::lock_guard<std::mutex> lock(mManualChangesMutex);
                    mManualChanges[keynumber] = f;
                }
#if CONFIG_ENABLE_XMGRACE
                writeSpectrum(keynumber,"modified",mPitch[keynumber]-getRecordedPitchET440(keynumber));
#endif // CONFIG_ENABLE_XMGRACE

            }
        }
        break;
    default:
        break;
    }
}


//-----------------------------------------------------------------------------
//                         Auditory preprocessing
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Auditory preprocessing
///
/// A large part of the computation is a sensible preprocessing of the
/// logarithmically binned spectra.
///////////////////////////////////////////////////////////////////////////////

bool EntropyMinimizer::performAuditoryPreprocessing()
{
#if CONFIG_ENABLE_XMGRACE
    for (int k=0; k < mNumberOfKeys; ++k) writeSpectrum(k,"before");
#endif // CONFIG_ENABLE_XMGRACE

    LogI("EntropyMinimizer: start auditory preprocessing");
    AuditoryPreprocessing AP(mPiano);

    if (not AP.checkDataConsistency()) return false;

    LogI("EntropyMinimzer: Normalize spectra ");
    for (auto &key : mKeys)
    {
        AP.normalizeSpectrum(key);
        showCalculationProgress(key,0,0.25);
        if (cancelThread()) return false;
    }

    LogI("EntropyMinimzer: Clean spectra ");
    for (auto &key : mKeys)
    {
        AP.cleanSpectrum(key);
        showCalculationProgress(key,0.25,0.25);
        if (cancelThread()) return false;
    }

    LogI("EntropyMinimizer: Cut low frequencies ");
    for (auto &key : mKeys)
    {
        AP.cutLowFrequencies(key);
        showCalculationProgress(key,0.5,0.25);
        if (cancelThread()) return false;
    }

    LogI("EntropyMinimzer: Apply SPLA filter");
    AP.initializeSPLAFilter();
    for (auto &key : mKeys)
    {
        SpectrumType &spectrum = key.getSpectrum();
        AP.convertToSPLA(spectrum);
        showCalculationProgress(key,0.75,0.25);
        if (cancelThread()) return false;
    }

    LogI("EntropyMinimizer: Extrapolate missing inharmonicity values");
    AP.extrapolateInharmonicity();
    if (cancelThread()) return false;

#if CONFIG_ENABLE_XMGRACE
    std::ofstream os("0-measured-inharmonicity.dat");
    for (int k=0; k < mNumberOfKeys; ++k)
        os << k << " " << mKeys[k].getMeasuredInharmonicity() << std::endl;
    os.close();
    os.open("0-extrapolated-inharmonicity.dat");
    for (int k=0; k < mNumberOfKeys; ++k)
        os << k << " " << mKeys[k].getMeasuredInharmonicity() << std::endl;
    os.close();
#endif // CONFIG_ENABLE_XMGRACE

    LogI("EntropyMinimizer: Amend high-frequency spectral lines");
    AP.improveHighFrequencyPeaks();

    LogI("EntropyMinimizer: Mollify spectral lines");
    for (auto &key : mKeys)
    {
        AP.applyMollifier(key);
        showCalculationProgress(key,0,1);
        if (cancelThread()) return false;
    }


#if CONFIG_ENABLE_XMGRACE
    for (int k=0; k < mNumberOfKeys; ++k) writeSpectrum(k,"final");
#endif // CONFIG_ENABLE_XMGRACE

    showCalculationProgress(0);
    LogI("EntropyMinimizer: Stop auditory preprocessing");
    return true;
}



//-----------------------------------------------------------------------------
//                     Update the displayed tuning curve
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Update the tuning curve for a given key number
///
/// This function translates the actual mPitch value into the corresponding
/// frequency, stores the value in the local piano copy mPiano and sends a
/// message that the tuning curve has to be redrawn.
/// \param keynumber : Number of the key to be updated
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::updateTuningcurve (int keynumber)
{
    EptAssert (keynumber>=0 and keynumber<mNumberOfKeys,"Range of keynumber");
    double f = mPiano.getDefiningTempFrequency(keynumber, mPitch[keynumber],440);
    updateTuningCurve(keynumber, f);
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Update the entire tuning curve
///
/// This function translates the all mPitch values into the corresponding
/// frequencies, stores the values in the local piano copy mPiano and sends a
/// sequence of messages that the tuning curve has to be redrawn.
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::updateTuningcurve ()
{
    for (int keynumber = 0; keynumber < mNumberOfKeys; ++keynumber)
        updateTuningcurve(keynumber);
}


//-----------------------------------------------------------------------------
//       Clear the accumulator as well as the intensities and pitches
//-----------------------------------------------------------------------------

void EntropyMinimizer:: clear()
{
    mAccumulator.assign(NumberOfBins,0);
    mPitch.assign(mNumberOfKeys,0);
    mInitialPitch.assign(mNumberOfKeys,0);
}


//-----------------------------------------------------------------------------
//                   Truncate logspectrum at the cutoffs
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief  Truncate logspectrum at the cutoffs and return an element.
/// \param spectrum : Logarithmically binned spectrum.
/// \param m : Index of the element to be returned.
///////////////////////////////////////////////////////////////////////////////

double EntropyMinimizer::getElement (SpectrumType &spectrum, int m)
{
    return (m>mLowerCutoff and m<mUpperCutoff ? spectrum[m] : 0);
}


//-----------------------------------------------------------------------------
//                     Add spectrum to the accumulator
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Add or subtract a spectrum to the accumulator.
///
/// Since the entropy is computed from the accumulator, the accmulator values
/// have a probability interpretation. Therfore, spectra should be added
/// \param spectrum : Logarithmic spectrum
/// \param shift : number of bins by which the spectrum is shifted
/// \param intensity : weight at wich the spectrum is added (+) or subtracted (-).
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::addToAccumulator (SpectrumType &spectrum,
                                         int shift, double intensity)
{
    for (int m=0; m<NumberOfBins; ++m)
    {
        mAccumulator[m] += getElement(spectrum,m-shift) * intensity;
        // Tiny negative values are possible and will be truncated here:
        if (mAccumulator[m]<0 and mAccumulator[m]>-1E-10) mAccumulator[m] = 0;
        // Larger negative values will lead to an exception
        EptAssert(mAccumulator[m] >= 0,"negative intensities are inconsistent");
    }
}


//-----------------------------------------------------------------------------
//     Modify a spectral component in the accumulator, keeping the norm
//-----------------------------------------------------------------------------

void EntropyMinimizer::modifySpectralComponent (int keynumber,
                                                int pitch)
{
    EptAssert(keynumber>=0 and keynumber<mNumberOfKeys,"Range of parameter key");

    Key &key = mKeys[keynumber];
    SpectrumType &spectrum = key.getSpectrum();
    int  recorded_pitch  = getRecordedPitchET440AsInt(keynumber);
    int    old_pitchdiff = mPitch[keynumber] - recorded_pitch;
    int    new_pitchdiff = pitch             - recorded_pitch;

    addToAccumulator(spectrum,old_pitchdiff,-1);
    addToAccumulator(spectrum,new_pitchdiff,1);
    mPitch[keynumber] = pitch;
}


//-----------------------------------------------------------------------------
//                 Apply pending manual changes made by the user
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Apply pending manual changes of the tuning curve
///
/// Values outside of the allowed bounds are moved to the nearest allowed
/// value. Changes of keys that are not editable at the moment are discarded.
/// In all cases the displayed curve is set to the value actually used.
/// \param isKeyEditable : Function telling whether a key may be changed
/// \return True if at least one pitch was changed
///////////////////////////////////////////////////////////////////////////////

bool EntropyMinimizer::applyManualChanges(const std::function<bool(int)> &isKeyEditable)
{
    std::map<int,double> changes;
    {
        std::lock_guard<std::mutex> lock(mManualChangesMutex);
        changes.swap(mManualChanges);
    }

    bool changed = false;
    for (const auto &change : changes)
    {
        const int keynumber = change.first;
        if (isKeyEditable(keynumber))
        {
            const int oldpitch = mPitch[keynumber];
            int pitch = getPitchET440(keynumber, change.second);
            while (pitch != oldpitch and not isPitchWithinBounds(keynumber, pitch))
                pitch += (pitch < oldpitch ? 1 : -1);
            if (pitch != oldpitch)
            {
                modifySpectralComponent(keynumber, pitch);
                changed = true;
            }
        }
        updateTuningcurve(keynumber);
    }
    return changed;
}


//-----------------------------------------------------------------------------
//                          Set all spectral components
//-----------------------------------------------------------------------------

void EntropyMinimizer::setAllSpectralComponents ()
{
    mAccumulator.assign(NumberOfBins,0);
    for (int k=0; k<mNumberOfKeys; ++k)
    {
        Key &key = mKeys[k];
        SpectrumType spectrum = key.getSpectrum();
        int  recorded_pitch  = getRecordedPitchET440AsInt(k);
        int pitchdiff = mPitch[k] - recorded_pitch;

        addToAccumulator(spectrum,pitchdiff,1);
    }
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
    double H = computeEntropy();
    LogI("STAGE START [%d..%d], locked [%d..%d], H=%lf.",
         minActiveKey, maxActiveKey, lockMinKey, lockMaxKey, H);

    uint64_t attemptsCounter = 0;
    uint64_t updatesSinceLastChange = 0;

    // Accept move, update displayed tuning curve, and decay stagnation counter
    auto acceptUpdate = [&H, &updatesSinceLastChange, this](int keynumber, double Hnew)
    {
        H = Hnew;
        LogI("ENTROPY H=%lf.", H);
        if (keynumber >= 0) updateTuningcurve(keynumber);
        else updateTuningcurve();
        mParameters->setDoubleParameter("entropy", H);
        updatesSinceLastChange /= 2;
    };

    // Disable section shifts during isolated temperament stage (only single-key moves)
//    double methodRatio = fullAccumulator ? 1.0 : 0.0;
	double methodRatio = fullAccumulator ? initialMethodRatio : 0.0;   // claude.ai

    double lastProgress = 0.0;
    double pbAcc = 0.0;
    double pbVel = 0.0;

    if (stepsToFinish < 0) showUnknownDuration();

    // Main zero-temperature Monte Carlo loop
    while (not terminateThread())
    {
        updateRunTime();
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
            showCalculationProgress(progress);
            if (progress > 1.0) break;
        }

        // Apply manual user adjustments to the tuning curve if key is editable
        if (applyManualChanges(isKeyEditable)) H = computeEntropy();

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

            modifySpectralComponent(keynumber, newpitch);
            double Hnew = computeEntropy();
            if (Hnew < H) acceptUpdate(keynumber, Hnew);
            else modifySpectralComponent(keynumber, oldpitch);
        }
        else
        {
            // (b) Collective section shift (+/- 1 cent) bounded by locked center & envelopes
			std::vector<int> savePitch(mPitch);
			SpectrumType saveAcc(mAccumulator);                 // new, claude.ai
            int sign = (probdist(generator) < 0.5 ? 1 : -1);
            if (keynumber < mKeyNumberOfA4)
            {
                int upperBound = (lockMinKey >= 0 && keynumber < lockMinKey)
                                 ? std::min(keynumber, lockMinKey - 1)
                                 : keynumber;
                for (int k = minActiveKey; k <= upperBound; ++k)
                    if (isKeyEditable(k) && isPitchWithinBounds(k, mPitch[k] + sign))
//						mPitch[k] += sign;                                  // old
						modifySpectralComponent(k, mPitch[k] + sign);       // new, claude.ai: also updates the spectrum right away
            }
            else
            {
                int lowerBound = (lockMaxKey >= 0 && keynumber > lockMaxKey)
                                 ? std::max(keynumber, lockMaxKey + 1)
                                 : keynumber;
                for (int k = lowerBound; k <= maxActiveKey; ++k)
                    if (isKeyEditable(k) && isPitchWithinBounds(k, mPitch[k] + sign))
//						mPitch[k] += sign;                                  // old
						modifySpectralComponent(k, mPitch[k] + sign);       // new, claude.ai: also updates the spectrum right away
            }
//            reloadAccumulator();	//old
            double Hnew = computeEntropy();
            if (Hnew < H)
            {
                acceptUpdate(-1, Hnew);
                methodRatio *= 0.995;
            }
            else
            {
				mPitch = savePitch;
				mAccumulator = saveAcc;                             // instead of reloadAccumulator()   // claude.ai
            }
        }
    }
}

//-----------------------------------------------------------------------------
//              Compute initial condition of the tuning curve
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief  Compute initial condition of the tuning curve
///
/// As described in the original publication, the Monte Carlo minimization
/// algorithm could in principle start with a flat (equal temperament) tuning
/// curve. However, starting with a flat curve involves the risk that the
/// algorithm finds false minima (for example, a deviation of -50 cent instead
/// of +50 cent which is of course also a valid solution). To prevent the
/// algorithm from running into false minima, we implemented several additional
/// features. In particular, we start out from an approximate tuning curve
/// which already shows the expected stretch. This curve is computed by first
/// defining a linear section between A3 and A5 and then extending this
/// curve to both sides by matching selected higher partials. The selection
/// of the partials and their weight differs on both sides. Note that
/// possible errors do not play a role at this point because they are
/// elimiated by the subsequent Monte Carlo procedure.
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::ComputeInitialTuningCurve ()
{
    clear();
    double progress = 0;

    // For the computation we need at least two octaves to both sides of A4:
    if (mKeyNumberOfA4<=13 or mNumberOfKeys-mKeyNumberOfA4<=13) return;

    // Return the measured (and extrapolated) inharmonicity B:
    auto B = [this] (int keynumber)
    { return mKeys[keynumber].getMeasuredInharmonicity(); };

    // Compute the expected stretch deviation of the n_th partial of a given key:
    auto cents = [B] (int keynumber, int n)
    { return 600.0  / MathTools::LOG2 * log((1+n*n*B(keynumber))/(1+B(keynumber))); };

    // Helper function to set a new tuning curve value
    auto setValue = [this,&progress](int k, double value)
    {
        msleep(20);
        mInitialPitch[k] = value;
        mPitch[k] = MathTools::roundToInteger(value);
        updateTuningcurve(k);
        progress += 1.0 / mNumberOfKeys;
        showCalculationProgress(progress);
    };

    // Define a linear section of the curve in the middle
    int numberA3 = mKeyNumberOfA4-12;
    int numberA4 = mKeyNumberOfA4;
    int numberA5 = mKeyNumberOfA4+12;
    double pitchA5 = cents(numberA4,2);
    double pitchA3 = cents(numberA4,2)-cents(numberA3,4);
    for (int k=numberA3; k<mKeyNumberOfA4; ++k)    setValue(k,pitchA3*(mKeyNumberOfA4-k)/12.0);
    for (int k=mKeyNumberOfA4+1; k<=numberA5; ++k) setValue(k,pitchA5*(k-mKeyNumberOfA4)/12.0);

    // Extend curve to the right by iteration:
    for (int k=numberA5+1; k<mNumberOfKeys; k++)
    {
        double pitch42 = mInitialPitch[k-12] + cents(k-12,4) -cents(k,2);
        double pitch21 = mInitialPitch[k-12] + cents(k-12,2);
        setValue(k,0.3*pitch42 + 0.7*pitch21);
    }

    // Extend the curve to the left by iteration:
    for (int k=numberA3-1; k>=0; k--)
    {
        double pitch63 = mInitialPitch[k+12] + cents(k+12,3) -cents(k,6);
        double pitch105 = mInitialPitch[k+12] + cents(k+12,5) -cents(k,10);
        double fraction = 1.0*k/numberA3;
        setValue(k,pitch63*fraction+pitch105*(1-fraction));
    }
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
    const double toleranceA0 = 30;
    const double toleranceA2 = 15;
    const double toleranceA4 = 5;
    const double toleranceA6 = 15;
    const double toleranceA7 = 30;

    auto f = [toleranceA4] (double a, double b, double k)
    { return toleranceA4 + a*k*k + b*k*k*k; };

    const double a1 = (-toleranceA0+8*toleranceA2-7*toleranceA4)/2304.0;
    const double b1 = (-toleranceA0+4*toleranceA2-3*toleranceA4)/55296.0;
    const double a2 = (-19*toleranceA4+27*toleranceA6-8*toleranceA7)/5184.0;
    const double b2 = (5*toleranceA4-9*toleranceA6+4*toleranceA7)/62208.0;
    int dkey = keynumber - mKeyNumberOfA4;
    return MathTools::roundToInteger(dkey<0 ? f(a1,b1,dkey) : f(a2,b2,dkey));

}

//-----------------------------------------------------------------------------
//     Hard cubic envelope around equal temperament to prevent semitone jumps
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Maximum allowed deviation from equal temperament (in cents)
///
/// Defines a symmetric cubic bounding envelope centered on the actual A4
/// reference pitch (+/-25 cents at A4, +/-40 cents at A2/A6, +/-65 cents
/// at A0/A7). Even if a faulty inharmonicity measurement shifts the initial
/// curve for a key, this hard cap prevents the optimizer from locking onto
/// an adjacent semitone (+/-100 cents).
/// \param keynumber : Number of the key
/// \return Maximum allowed deviation from equal temperament in cents
///////////////////////////////////////////////////////////////////////////////

double EntropyMinimizer::getMaxDeviationFromET(int keynumber)
{
    const double maxA0 = 65.0;
    const double maxA2 = 40.0;
    const double maxA4 = 25.0;
    const double maxA6 = 40.0;
    const double maxA7 = 65.0;

    auto f = [maxA4](double a, double b, double k)
    { return maxA4 + a * k * k + b * k * k * k; };

    const double a1 = (-maxA0 + 8 * maxA2 - 7 * maxA4) / 2304.0;
    const double b1 = (-maxA0 + 4 * maxA2 - 3 * maxA4) / 55296.0;
    const double a2 = (-19 * maxA4 + 27 * maxA6 - 8 * maxA7) / 5184.0;
    const double b2 = (5 * maxA4 - 9 * maxA6 + 4 * maxA7) / 62208.0;

    int dkey = keynumber - mKeyNumberOfA4;
    return (dkey < 0) ? f(a1, b1, dkey) : f(a2, b2, dkey);
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Verify that a candidate pitch satisfies all bounding constraints
///
/// Combines the global cubic envelope around equal temperament (relative to A4)
/// with the local cubic tolerance band around mInitialPitch. Used across all
/// optimization stages and section shifts to keep every key within realistic
/// piano stretch limits.
/// \param keynumber : Number of the key
/// \param pitch : Candidate pitch in cents relative to ET 440
/// \return True if the pitch lies within both envelopes, false otherwise
///////////////////////////////////////////////////////////////////////////////

bool EntropyMinimizer::isPitchWithinBounds(int keynumber, int pitch)
{
    // 1. Cubic envelope around equal temperament (relative to actual A4)
    int etReference = mPitch[mKeyNumberOfA4];
    double maxETDev = getMaxDeviationFromET(keynumber);
    if (std::fabs(pitch - etReference) > maxETDev) return false;

    // 2. Local cubic tolerance band around the initial curve mInitialPitch
    double initialpitch = mInitialPitch[keynumber];
    double tolerance = getTolerance(keynumber);
    if (std::fabs(pitch - initialpitch) > tolerance) return false;

    return true;
}

//-----------------------------------------------------------------------------
//           Compute the entropy of the current accumulator content
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the entropy of the current normalized accumulator content
/// \return Numerical value of the entropy
///////////////////////////////////////////////////////////////////////////////

double EntropyMinimizer::computeEntropy()
{
    SpectrumType copy(mAccumulator);            // get a local copy of the accumulator
    MathTools::normalize(copy);                 // normalize it
    return MathTools::computeEntropy(copy);     // return Shannon entropy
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
    int user_seed = mParameters->getIntParameter("seed");
    std::mt19937 generator((user_seed == 0) ? rd() : user_seed);

    // Copy initial condition to actual pitch, clamp to safe ET bounds, and update display
    int a4Offset = MathTools::roundToInteger(mInitialPitch[mKeyNumberOfA4]);
    for (int k = 0; k < mNumberOfKeys; k++)
    {
        int p = MathTools::roundToInteger(mInitialPitch[k]);
        if (k != mKeyNumberOfA4)
        {
            int maxDev = MathTools::roundToInteger(getMaxDeviationFromET(k));
            p = std::max(a4Offset - maxDev, std::min(a4Offset + maxDev, p));
        }
        mPitch[k] = p;
    }
    updateTuningcurve();

    // Map accuracy setting to convergence step threshold
    int stepsToFinish = 100;
    std::string accuracy = mParameters->getStringParameter("accuracy");
    if (accuracy == "low") { stepsToFinish = 50; }
    else if (accuracy == "standard") { stepsToFinish = 100; }
    else if (accuracy == "high") { stepsToFinish = 150; }
    else if (accuracy == "infinite") { stepsToFinish = -1; }
    else { LogE("Accuracy %s is not supported, using standard.", accuracy.c_str()); }

    LogV("Accuracy is %s, using %d as max steps.", accuracy.c_str(), stepsToFinish);

    // Deterministic alternative to the random search, independent of accuracy, seed and stages
    if (mParameters->getBoolParameter("systematicSearch"))
    {
        runSystematicSearch();
        return;
    }

    bool stagedTuning = mParameters->getBoolParameter("stagedTuning");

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

//-----------------------------------------------------------------------------
//                  Systematic search for the lowest entropy
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Deterministic search for the lowest entropy, key by key
///
/// Starting next to A4 and proceeding outwards to bass and treble, all allowed
/// pitches of a key are tested while all other keys are kept fixed, and the
/// pitch with the lowest entropy is taken. This is repeated for the whole
/// keyboard until no key changes any more. No random numbers are involved,
/// so the same recording always leads to the same tuning curve.
///////////////////////////////////////////////////////////////////////////////

void EntropyMinimizer::runSystematicSearch()
{
    const int maxPasses = 50;           // safety limit, about 5 passes are typical
    const double minImprovement = 1e-9; // ignore differences caused by rounding

    auto isKeyEditable = [this](int k) -> bool
    {
        return k != mKeyNumberOfA4 and mKeys[k].isRecorded();
    };

    // Order of the keys: from A4 outwards, alternating between treble and bass
    std::vector<int> order;
    for (int distance = 1; distance < mNumberOfKeys; ++distance)
    {
        for (int k : {mKeyNumberOfA4 + distance, mKeyNumberOfA4 - distance})
            if (k >= 0 and k < mNumberOfKeys and isKeyEditable(k)) order.push_back(k);
    }

    // The number of passes is not known in advance: no percentage possible
    showUnknownDuration();

    bool changed = true;
    for (int pass = 1; pass <= maxPasses and changed and not terminateThread(); ++pass)
    {
        changed = false;
        setAllSpectralComponents();     // avoids the accumulation of rounding errors
        double H = computeEntropy();
        mParameters->setDoubleParameter("entropy", H);

        for (int keynumber : order)
        {
            if (terminateThread()) break;
            updateRunTime();

            if (applyManualChanges(isKeyEditable))
            {
                H = computeEntropy();
                changed = true;
            }

            const int oldpitch = mPitch[keynumber];
            const int center = MathTools::roundToInteger(mInitialPitch[keynumber]);
            const int range = getTolerance(keynumber) + 1;
            int bestpitch = oldpitch;
            double bestH = H;

            for (int pitch = center - range; pitch <= center + range and not terminateThread(); ++pitch)
            {
                if (pitch == oldpitch or not isPitchWithinBounds(keynumber, pitch)) continue;
                modifySpectralComponent(keynumber, pitch);
                const double Hnew = computeEntropy();
                if (Hnew < bestH - minImprovement)
                {
                    bestH = Hnew;
                    bestpitch = pitch;
                }
            }

            modifySpectralComponent(keynumber, bestpitch);
            if (bestpitch != oldpitch)
            {
                H = bestH;
                changed = true;
                updateTuningcurve(keynumber);
                mParameters->setDoubleParameter("entropy", H);
            }
        }
        LogI("Systematic search: pass %d finished, H=%lf", pass, H);
    }
}


//-----------------------------------------------------------------------------
//                  compute recorded pitch against ET 440
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// Compute the pitch versus equal temperament 440 in cents.
/// \return Pitch in cents
///////////////////////////////////////////////////////////////////////////////

double EntropyMinimizer::getRecordedPitchET440(int keynumber)
{
    double ET440 = 440.0 * pow(2,1.0/12.0*(keynumber-mKeyNumberOfA4));
    double frec = mKeys[keynumber].getRecordedFrequency();
    return 1200*log(frec/ET440)/MathTools::LOG2;
}

int EntropyMinimizer::getRecordedPitchET440AsInt(int keynumber)
{
    return MathTools::roundToInteger(getRecordedPitchET440(keynumber));
}


//-----------------------------------------------------------------------------
//                     get computed pitch against ET 440
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// Get the computed pitch versus equal temperament 440 in cents.
/// \param f : frequency
/// \return Pitch in cents
///////////////////////////////////////////////////////////////////////////////

int EntropyMinimizer::getPitchET440(int keynumber, double f)
{
    double ET440 = 440.0 * pow(2,1.0/12.0*(keynumber-mKeyNumberOfA4));
    return MathTools::roundToInteger(1200*log(f/ET440)/MathTools::LOG2);
}



//-----------------------------------------------------------------------------
//			Write function for development purposes
//-----------------------------------------------------------------------------

void EntropyMinimizer::writeAccumulator(std::string filename)
{
#if CONFIG_ENABLE_XMGRACE
    std::ofstream os (filename);
    for (int m=0; m<NumberOfBins; ++m)
    {
        os << Key::IndexToFrequency(m) << "\t" << mAccumulator[m] << std::endl;
    }
    os.close();
#else
    (void)filename; // suppress warnings
#endif // CONFIG_ENABLE_XMGRACE
}

//-----------------------------------------------------------------------------
//			Write function for development purposes
//-----------------------------------------------------------------------------

void EntropyMinimizer::writeSpectrum (int k,std::string filename, int pitch)
{
#if CONFIG_ENABLE_XMGRACE
    std::stringstream ss;
    ss << "spectrum/" << k << "-"<< filename << ".dat";
    std::ofstream os(ss.str());
    auto v = mPiano.getKey(k).getSpectrum();
    os << "# pitch= " << pitch << std::endl;
    for (uint m=abs(pitch); m<v.size()-abs(pitch); ++m)
    {
        if (v.size() != static_cast<size_t>(NumberOfBins)) os << m+pitch << "\t" << v[m] << std::endl;
        else os << Key::IndexToFrequency(m+pitch) << "\t" << v[m] << std::endl;
    }
    os.close();
#else
    (void)filename; (void)k; (void)pitch; // suppress warnings
#endif // CONFIG_ENABLE_XMGRACE
}

ALGORITHM_CPP_END
