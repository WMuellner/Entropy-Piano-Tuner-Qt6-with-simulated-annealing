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


ALGORITHM_CPP_START(humantunersa)

/// Lowest temperature of the simulated annealing, relative to the mean
/// entropy increase of a random change of the initial tuning curve
static const double TemperatureEnd = 0.008;

//-----------------------------------------------------------------------------
//                             Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor
/// \param piano : The complete piano structure will be copied from here
///////////////////////////////////////////////////////////////////////////////

HumanTunerSA::HumanTunerSA(const Piano &piano,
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

void HumanTunerSA::algorithmWorkerFunction()
{
    mParameters->setStringParameter("phase", "preparing");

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
        mParameters->setStringParameter("phase", "initial_curve");
        ComputeInitialTuningCurve();

        msleep(500);

        MessageHandler::send<MessageCaluclationProgress>
                (MessageCaluclationProgress::CALCULATION_ENTROPY_REDUCTION_STARTED);

        LogI("Start entropy minimization");
        minimizeEntropy();
        updateTuningMetrics();

        LogI("CalculationManager: Stop calculation");
    }

    // Stopped before the end: do not keep showing the last stage
    if (mParameters->getStringParameter("phase") != "done")
    {
        mParameters->setStringParameter("phase", "ready");
        mParameters->setDoubleParameter("temperature", 0.0);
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

void HumanTunerSA::handleMessage(MessagePtr m)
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

bool HumanTunerSA::performAuditoryPreprocessing()
{
#if CONFIG_ENABLE_XMGRACE
    for (int k=0; k < mNumberOfKeys; ++k) writeSpectrum(k,"before");
#endif // CONFIG_ENABLE_XMGRACE

    LogI("HumanTunerSA: start auditory preprocessing");
    AuditoryPreprocessing AP(mPiano);

    if (not AP.checkDataConsistency()) return false;

    LogI("HumanTunerSA: Normalize spectra ");
    for (auto &key : mKeys)
    {
        AP.normalizeSpectrum(key);
        showCalculationProgress(key,0,0.25);
        if (cancelThread()) return false;
    }

    LogI("HumanTunerSA: Clean spectra ");
    for (auto &key : mKeys)
    {
        AP.cleanSpectrum(key);
        showCalculationProgress(key,0.25,0.25);
        if (cancelThread()) return false;
    }

    LogI("HumanTunerSA: Cut low frequencies ");
    for (auto &key : mKeys)
    {
        AP.cutLowFrequencies(key);
        showCalculationProgress(key,0.5,0.25);
        if (cancelThread()) return false;
    }

    LogI("HumanTunerSA: Apply SPLA filter");
    AP.initializeSPLAFilter();
    for (auto &key : mKeys)
    {
        SpectrumType &spectrum = key.getSpectrum();
        AP.convertToSPLA(spectrum);
        showCalculationProgress(key,0.75,0.25);
        if (cancelThread()) return false;
    }

    LogI("HumanTunerSA: Extrapolate missing inharmonicity values");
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

    LogI("HumanTunerSA: Amend high-frequency spectral lines");
    AP.improveHighFrequencyPeaks();

    LogI("HumanTunerSA: Mollify spectral lines");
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
    LogI("HumanTunerSA: Stop auditory preprocessing");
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

void HumanTunerSA::updateTuningcurve (int keynumber)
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

void HumanTunerSA::updateTuningcurve ()
{
    for (int keynumber = 0; keynumber < mNumberOfKeys; ++keynumber)
        updateTuningcurve(keynumber);
}


//-----------------------------------------------------------------------------
//       Clear the accumulator as well as the intensities and pitches
//-----------------------------------------------------------------------------

void HumanTunerSA:: clear()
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

double HumanTunerSA::getElement (SpectrumType &spectrum, int m)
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

void HumanTunerSA::addToAccumulator (SpectrumType &spectrum,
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

void HumanTunerSA::modifySpectralComponent (int keynumber,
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

bool HumanTunerSA::applyManualChanges(const std::function<bool(int)> &isKeyEditable)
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

void HumanTunerSA::setAllSpectralComponents ()
{
    mAccumulator.assign(NumberOfBins,0);
    for (int k=0; k<mNumberOfKeys; ++k)
    {
        Key &key = mKeys[k];
//        SpectrumType spectrum = key.getSpectrum();
		SpectrumType &spectrum = key.getSpectrum();		// claude.ai
        int  recorded_pitch  = getRecordedPitchET440AsInt(k);
        int pitchdiff = mPitch[k] - recorded_pitch;

        addToAccumulator(spectrum,pitchdiff,1);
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

void HumanTunerSA::ComputeInitialTuningCurve ()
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

int HumanTunerSA::getTolerance (int keynumber)
{
    double toleranceA0 = 35;
    double toleranceA2 = 20;
    double toleranceA4 = 12;
    double toleranceA6 = 20;
    double toleranceA7 = 35;

    std::string model = mParameters->getStringParameter("tuningModel");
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

    auto f = [toleranceA4] (double a, double b, double k)
    { return toleranceA4 + a*k*k + b*k*k*k; };

    const double a1 = (-toleranceA0+8*toleranceA2-7*toleranceA4)/2304.0;
    const double b1 = (-toleranceA0+4*toleranceA2-3*toleranceA4)/55296.0;
    const double a2 = (-19*toleranceA4+27*toleranceA6-8*toleranceA7)/5184.0;
    const double b2 = (5*toleranceA4-9*toleranceA6+4*toleranceA7)/62208.0;

    int dkey = keynumber - mKeyNumberOfA4;
    return MathTools::roundToInteger(dkey<0 ? f(a1,b1,dkey) : f(a2,b2,dkey));

//	Suggestion by claude.ai to prevent high notes from "breaking away"
//	int dkey = keynumber - mKeyNumberOfA4;      // already there
//	int tol = MathTools::roundToInteger(dkey<0 ? f(a1,b1,dkey) : f(a2,b2,dkey));
//	if (dkey >= 24) tol = std::min(tol, 10);    // from A6 upwards at most ±10 cents
//	return tol;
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

double HumanTunerSA::getMaxDeviationFromET(int keynumber)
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

bool HumanTunerSA::isPitchWithinBounds(int keynumber, int pitch)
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
//
// double HumanTunerSA::computeEntropy()
// {
//     SpectrumType copy(mAccumulator);            // get a local copy of the accumulator
//     MathTools::normalize(copy);                 // normalize it
//     return MathTools::computeEntropy(copy);     // return Shannon entropy
// }
// 
// Before: copy the accumulator, normalize the copy (divide each value by the sum S: p = a/S), then compute H = −Σ p·ln p.
// Now: insert p = a/S into the formula and rearrange it:
// H = −Σ (a/S)·ln(a/S) = ln S − (Σ a·ln a) / S
// This only needs the two sums S and T = Σ a·ln a, which are obtained in a single pass. Copy and normalization are no longer needed.

// ========== NEW: (claude.ai)

double HumanTunerSA::computeEntropy()
{
    double S = 0, T = 0;    // S = sum of a, T = sum of a*ln(a)
    for (double a : mAccumulator)
        if (a > 0) { S += a; T += a * std::log(a); }
    EptAssert(S > 0, "Accumulator is empty");
    return std::log(S) - T / S;
}


//-----------------------------------------------------------------------------
//          Entropy of a changed key, computed only where the sum changes
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Find the non-vanishing sections of all preprocessed spectra
///
/// Most of the bins are zero after the preprocessing. Sections separated by
/// short gaps are merged.
///////////////////////////////////////////////////////////////////////////////

void HumanTunerSA::findSpectralSections()
{
    const int maxGap = 24;
    mSections.assign(mNumberOfKeys, std::vector<Section>());
    for (int k = 0; k < mNumberOfKeys; ++k)
    {
        SpectrumType &spectrum = mKeys[k].getSpectrum();
        std::vector<Section> &sections = mSections[k];
        for (int m = 0; m < NumberOfBins; ++m)
        {
            if (getElement(spectrum, m) <= 0) continue;
            if (not sections.empty() and m - sections.back().end < maxGap) sections.back().end = m + 1;
            else sections.push_back({m, m + 1});
        }
    }
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Compute accumulator and entropy from scratch
///
/// Called regularly, so that rounding errors cannot accumulate.
/// \return Entropy
///////////////////////////////////////////////////////////////////////////////

double HumanTunerSA::resetEntropy()
{
    setAllSpectralComponents();
    mEntropyTerms.assign(NumberOfBins, 0);
    mIntensitySum = 0;
    mEntropyTermSum = 0;
    for (int m = 0; m < NumberOfBins; ++m)
    {
        const double a = mAccumulator[m];
        if (a <= 0) continue;
        mEntropyTerms[m] = a * std::log(a);
        mIntensitySum += a;
        mEntropyTermSum += mEntropyTerms[m];
    }
    EptAssert(mIntensitySum > 0, "Accumulator is empty");
    return std::log(mIntensitySum) - mEntropyTermSum / mIntensitySum;
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the entropy as if a key had another pitch
///
/// Only the bins affected by the change are computed. Nothing is changed
/// until acceptTrial() is called.
/// \param keynumber : Number of the key
/// \param pitch : Pitch to be tested
/// \return Entropy with this pitch
///////////////////////////////////////////////////////////////////////////////

double HumanTunerSA::computeTrialEntropy(int keynumber, int pitch)
{
    const SpectrumType &spectrum = mKeys[keynumber].getSpectrum();
    const int recorded = getRecordedPitchET440AsInt(keynumber);
    const int oldshift = mPitch[keynumber] - recorded;
    const int newshift = pitch - recorded;
    const int minshift = std::min(oldshift, newshift);
    const int maxshift = std::max(oldshift, newshift);

    auto element = [&spectrum, this](int m)
    { return (m > mLowerCutoff and m < mUpperCutoff ? spectrum[m] : 0.0); };

    mTrialKey = keynumber;
    mTrialPitch = pitch;
    mTrialIntensitySum = mIntensitySum;
    mTrialTermSum = mEntropyTermSum;
    mTrialSections.clear();
    mTrialIntensities.clear();
    mTrialTerms.clear();

    int done = 0;       // shifted sections may overlap: count every bin only once
    for (const Section &section : mSections[keynumber])
    {
        const int begin = std::max(done, section.begin + minshift);
        const int end = std::min(NumberOfBins, section.end + maxshift);
        if (begin >= end) continue;
        done = end;
        mTrialSections.push_back({begin, end});
        for (int m = begin; m < end; ++m)
        {
            double a = mAccumulator[m] - element(m - oldshift) + element(m - newshift);
            if (a < 1E-18) a = 0;       // rounding error of an empty bin
            const double term = (a > 0 ? a * std::log(a) : 0);
            mTrialIntensitySum += a - mAccumulator[m];
            mTrialTermSum += term - mEntropyTerms[m];
            mTrialIntensities.push_back(a);
            mTrialTerms.push_back(term);
        }
    }
    return std::log(mTrialIntensitySum) - mTrialTermSum / mTrialIntensitySum;
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Take over the pitch tested by the last call of computeTrialEntropy()
///////////////////////////////////////////////////////////////////////////////

void HumanTunerSA::acceptTrial()
{
    size_t i = 0;
    for (const Section &section : mTrialSections)
    {
        for (int m = section.begin; m < section.end; ++m, ++i)
        {
            mAccumulator[m] = mTrialIntensities[i];
            mEntropyTerms[m] = mTrialTerms[i];
        }
    }
    mIntensitySum = mTrialIntensitySum;
    mEntropyTermSum = mTrialTermSum;
    mPitch[mTrialKey] = mTrialPitch;
}


//-----------------------------------------------------------------------------
//                       Information shown during the calculation
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Check whether a key may be changed: A4 is fixed
///////////////////////////////////////////////////////////////////////////////

bool HumanTunerSA::isKeyEditable(int k)
{
    return k != mKeyNumberOfA4 and mKeys[k].isRecorded();
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Show tuning curve and entropy, at most ten times per second
///
/// The annealing changes the curve much faster than it can be drawn.
/// \param H : Current entropy
/// \param force : Show the values in any case
///////////////////////////////////////////////////////////////////////////////

void HumanTunerSA::showCurrentState(double H, bool force)
{
    const auto now = std::chrono::steady_clock::now();
    if (not force and now - mLastDisplay < std::chrono::milliseconds(100)) return;
    mLastDisplay = now;
    updateTuningcurve();
    mParameters->setDoubleParameter("entropy", H);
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
    const std::string accuracy = mParameters->getStringParameter("accuracy");
    const int stepsPerKey = (accuracy == "low" ? 400 : accuracy == "high" ? 4800 : 1200);
    const int steps = stepsPerKey * static_cast<int>(keys.size());

    const double temperatureStart = std::max(0.1, std::min(0.5,
                mParameters->getDoubleParameter("startTemperature")));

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
//                       Systematic search as final step
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Test all allowed pitches of each key until nothing changes any more
///
/// The keys are processed from A4 outwards. Afterwards no change of a single
/// key can decrease the entropy.
///////////////////////////////////////////////////////////////////////////////

void HumanTunerSA::runFinalSearch()
{
    const int maxPasses = 50;           // safety limit, a few passes are typical
    const double minImprovement = 1e-9; // ignore differences caused by rounding

    std::vector<int> order;
    for (int distance = 1; distance < mNumberOfKeys; ++distance)
    {
        for (int k : {mKeyNumberOfA4 + distance, mKeyNumberOfA4 - distance})
            if (k >= 0 and k < mNumberOfKeys and isKeyEditable(k)) order.push_back(k);
    }

    double H = resetEntropy();
    bool changed = true;
    for (int pass = 1; pass <= maxPasses and changed and not terminateThread(); ++pass)
    {
        changed = false;
        H = resetEntropy();
        for (int keynumber : order)
        {
            if (terminateThread()) break;
            updateRunTime();
            if (applyManualChanges([this](int k) { return isKeyEditable(k); }))
            {
                H = resetEntropy();
                changed = true;
            }

            const int center = MathTools::roundToInteger(mInitialPitch[keynumber]);
            const int range = getTolerance(keynumber) + 1;
            int bestpitch = mPitch[keynumber];
            double bestH = H;
            for (int pitch = center - range; pitch <= center + range; ++pitch)
            {
                if (pitch == mPitch[keynumber] or not isPitchWithinBounds(keynumber, pitch)) continue;
                const double Hnew = computeTrialEntropy(keynumber, pitch);
                if (Hnew < bestH - minImprovement)
                {
                    bestH = Hnew;
                    bestpitch = pitch;
                }
            }
            if (bestpitch != mPitch[keynumber])
            {
                H = computeTrialEntropy(keynumber, bestpitch);
                acceptTrial();
                changed = true;
            }
            showCurrentState(H);
        }
        LogI("Final search: pass %d finished, H=%lf", pass, H);
    }
    showCurrentState(resetEntropy(), true);
}


//-----------------------------------------------------------------------------
//               Entropy minimization (the very center of the EPT)
//-----------------------------------------------------------------------------

void HumanTunerSA::minimizeEntropy()
{
    std::random_device rd;
    int user_seed = mParameters->getIntParameter("seed");
    std::mt19937 generator((user_seed == 0) ? rd() : user_seed);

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

    findSpectralSections();

    mParameters->setStringParameter("phase", "annealing");
    runAnnealing(generator);
    if (terminateThread()) return;

    mParameters->setStringParameter("phase", "final_search");
    mParameters->setDoubleParameter("temperature", 0.0);
    runFinalSearch();
    if (terminateThread()) return;

    mParameters->setStringParameter("phase", "done");
}


//-----------------------------------------------------------------------------
//                  compute recorded pitch against ET 440
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// Compute the pitch versus equal temperament 440 in cents.
/// \return Pitch in cents
///////////////////////////////////////////////////////////////////////////////

double HumanTunerSA::getRecordedPitchET440(int keynumber)
{
    double ET440 = 440.0 * pow(2,1.0/12.0*(keynumber-mKeyNumberOfA4));
    double frec = mKeys[keynumber].getRecordedFrequency();
    return 1200*log(frec/ET440)/MathTools::LOG2;
}

int HumanTunerSA::getRecordedPitchET440AsInt(int keynumber)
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

int HumanTunerSA::getPitchET440(int keynumber, double f)
{
    double ET440 = 440.0 * pow(2,1.0/12.0*(keynumber-mKeyNumberOfA4));
    return MathTools::roundToInteger(1200*log(f/ET440)/MathTools::LOG2);
}



//-----------------------------------------------------------------------------
//			Write function for development purposes
//-----------------------------------------------------------------------------

void HumanTunerSA::writeAccumulator(std::string filename)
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

void HumanTunerSA::writeSpectrum (int k,std::string filename, int pitch)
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
