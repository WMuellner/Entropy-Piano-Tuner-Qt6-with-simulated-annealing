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
    mInitialPitch(mNumberOfKeys),
    mRecalculateEntropy(false),
    mRecalculateKey(-1),
    mRecalculateFrequency(0)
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
            if (keynumber>=0) if (f != mKeyboard[keynumber].getComputedFrequency())
            {
                LogI ("Manual change of tuning curve during computation");
                mRecalculateEntropy = true;
                mRecalculateFrequency = f;
                mRecalculateKey = keynumber;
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
//                          Set all spectral components
//-----------------------------------------------------------------------------

void HumanTunerSA::setAllSpectralComponents ()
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

double HumanTunerSA::computeEntropy()
{
    SpectrumType copy(mAccumulator);            // get a local copy of the accumulator
    MathTools::normalize(copy);                 // normalize it
    return MathTools::computeEntropy(copy);     // return Shannon entropy
}

//-----------------------------------------------------------------------------
//               Entropy minimization (the very center of the EPT)
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Entropy minimizer
///
/// This function is probably the most important one in the EPT. Here the
/// Monte Carlo process is carried out in order to minize the entropy of
/// the superposed spectra.
///
/// We have here a so-called zero-temperature Monte Carlo algorithm. This means
/// that a move is accepted if the entropy goes down and rejected otherwise.
/// The fluctuations are in principle arbitrary. Here we consider two types of
/// fluctuations. (a) select a key and vary its pitch randomly, and (b)
/// select a key and vary all pitches either to the left or to the right
/// randomly by the same amount. These two 'methods' are stochastically mixed
/// with a 'methodRatio' which varies slowly as time proceeds. It turns out
/// that this greatly reduces the computation time.
///////////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------
//             Set spectral components for a specific key range
//-----------------------------------------------------------------------------

void HumanTunerSA::setActiveSpectralComponents(int minKey, int maxKey)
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
//       Single optimization stage: Simulated Annealing + Zero-T Polishing
//-----------------------------------------------------------------------------

void HumanTunerSA::runOptimizationStage(int minActiveKey,
                                        int maxActiveKey,
                                        int lockMinKey,
                                        int lockMaxKey,
                                        bool fullAccumulator,
                                        std::mt19937 &generator,
                                        bool reheatOnly,
                                        bool doPolishing)
{
    std::uniform_int_distribution<int> keydist(minActiveKey, maxActiveKey);
    std::uniform_real_distribution<double> probdist(0.0, 1.0);

    // Helper to reload accumulator consistently for this stage
    auto reloadAccumulator = [&]()
    {
        if (fullAccumulator) setAllSpectralComponents();
        else setActiveSpectralComponents(minActiveKey, maxActiveKey);
    };

    // Helper to check whether a key is editable
    auto isKeyEditable = [&](int k) -> bool
    {
        if (k == mKeyNumberOfA4) return false;
        if (k < minActiveKey || k > maxActiveKey) return false;
        if (lockMinKey >= 0 && k >= lockMinKey && k <= lockMaxKey) return false;
        if (!mKeys[k].isRecorded()) return false;
        if (mKeys[k].getRecognitionQuality() < 0.15) return false;
        return true;
    };

    // Count editable keys in this stage
    int editableKeys = 0;
    for (int k = minActiveKey; k <= maxActiveKey; ++k)
    {
        if (isKeyEditable(k)) ++editableKeys;
    }
    if (editableKeys == 0) return;

    reloadAccumulator();
    double H = computeEntropy();
    LogI("STAGE START: keys [%d..%d], locked [%d..%d], editable=%d, H=%lf",
         minActiveKey, maxActiveKey, lockMinKey, lockMaxKey, editableKeys, H);

    // ------------------------------------------------------------------------
    // Step 1: Dynamic calibration of initial temperature T_start
    // ------------------------------------------------------------------------
    const int stepMaxInitial = fullAccumulator ? 8 : 3;
    std::uniform_int_distribution<int> calStepDist(-stepMaxInitial, stepMaxInitial);

    double sumPosDeltaH = 0.0;
    int countPosDeltaH = 0;
    int calTrials = std::max(120, editableKeys * 4);
    for (int trial = 0; trial < calTrials; ++trial)
    {
        int k;
        do { k = keydist(generator); } while (!isKeyEditable(k));

        int oldpitch = mPitch[k];
        int step = calStepDist(generator);
        if (step == 0) step = (generator() % 2 == 0) ? 1 : -1;
        int newpitch = oldpitch + step;

        if (!isPitchWithinBounds(k, newpitch)) continue;

        modifySpectralComponent(k, newpitch);
        double Htrial = computeEntropy();
        double dH = Htrial - H;
        if (dH > 0.0)
        {
            sumPosDeltaH += dH;
            ++countPosDeltaH;
        }
        modifySpectralComponent(k, oldpitch); // restore immediately
    }

    // Target ~35-40% initial acceptance probability for uphill moves
    double T_start = (countPosDeltaH > 0)
                     ? -(sumPosDeltaH / countPosDeltaH) / std::log(0.38)
                     : 1e-4;
    double T_min = T_start * 1e-4;

    double alpha = 0.90;
    int stepsMultiplier = 25;

    std::string cooling = mParameters->getStringParameter("accuracy");
    if (cooling == "low")
    {
        alpha = 0.80;
        stepsMultiplier = 15;
    }
    else if (cooling == "standard")
    {
        alpha = 0.90;
        stepsMultiplier = 25;
    }
    else if (cooling == "high")
    {
        alpha = 0.95;
        stepsMultiplier = 40;
    }

    int stepsPerTemp = stepsMultiplier * editableKeys;

    LogI("SA Calibration: T_start=%e, T_min=%e, stepsPerTemp=%d",
         T_start, T_min, stepsPerTemp);

    // ------------------------------------------------------------------------
    // Step 2: Outer temperature loop (Simulated Annealing + Reheating)
    // ------------------------------------------------------------------------
    std::vector<int> bestPitch = mPitch;
    double bestH = H;

    struct Phase {
        std::string label;
        double tempFactor;
        int stepMax;
        double stepsScale;
        double initialMethodRatio;
    };

   std::vector<Phase> phases;
    if (!fullAccumulator)
    {
        phases = {
			{"temp_sa",     1.00, 3, 1.2, 0.0},
		//	{"temp_reheat", 0.25, 2, 0.6, 0.0}
        };
    }
    else if (reheatOnly)
    {
        // Stufe 3: Mitte freigegeben -> echtes gemeinsames SA + Reheating für alle 88 Tasten
        phases = {
            {"global_reheat1", 0.85, 6, 1.0, 0.45},
            {"global_reheat2", 0.25, 3, 0.6, 0.15}
        };
    }
    else
    {
        // Stufe 2: Bass & Diskant gegen gesperrte Mitte optimieren
        phases = {
            {"global_sa",            1.00, 8, 1.0, 0.45},
        //    {"global_locked_reheat", 0.25, 3, 0.5, 0.15}
        };
    }


    const int stepMin = 1;

    for (size_t p = 0; p < phases.size() && not terminateThread(); ++p)
    {
        mParameters->setStringParameter("phase", phases[p].label);
        mPitch = bestPitch;
        reloadAccumulator();
        H = computeEntropy();
        bestH = H;

        double T_phaseStart = T_start * phases[p].tempFactor;
        int phaseStepsPerTemp = std::max(editableKeys, static_cast<int>(stepsPerTemp * phases[p].stepsScale));
        double methodRatio = phases[p].initialMethodRatio;

        for (double T = T_phaseStart; T > T_min && not terminateThread(); T *= alpha)
        {
            mParameters->setDoubleParameter("temperature", T);

            // Schrittweite dynamisch an Temperatur koppeln (stepMax -> 1 Cent)
            double ratio = (T_phaseStart > 0.0) ? (T / T_phaseStart) : 0.0;
            int currentMaxStep = std::max(
                stepMin,
                static_cast<int>(std::round(stepMin + (phases[p].stepMax - stepMin) * ratio))
            );
            std::uniform_int_distribution<int> stepDist(-currentMaxStep, currentMaxStep);

            for (int step = 0; step < phaseStepsPerTemp && not terminateThread(); ++step)
            {
                if (mRecalculateEntropy)
                {
                    if (isKeyEditable(mRecalculateKey))
                    {
                        int manualpitch = getPitchET440(mRecalculateKey, mRecalculateFrequency);
                        modifySpectralComponent(mRecalculateKey, manualpitch);
                        H = computeEntropy();
                        bestPitch = mPitch;
                        bestH = H;
                    }
                    mRecalculateEntropy = false;
                    mRecalculateKey = -1;
                    mRecalculateFrequency = 0;
                }

                int keynumber;
                do { keynumber = keydist(generator); } while (!isKeyEditable(keynumber));

                if (probdist(generator) >= methodRatio)
                {
                    // (a) Single key move mit temperaturgekoppelter Schrittweite
                    // (a) Single key move mit temperaturgekoppelter Schrittweite
                    int oldpitch = mPitch[keynumber];
                    int delta = stepDist(generator);
                    if (delta == 0) delta = (generator() % 2 == 0) ? 1 : -1;
                    int newpitch = oldpitch + delta;

                    if (!isPitchWithinBounds(keynumber, newpitch)) continue;

                    modifySpectralComponent(keynumber, newpitch);
                    double Hnew = computeEntropy();
                    double deltaH = Hnew - H;

                    if (deltaH < 0.0 || probdist(generator) < std::exp(-deltaH / T))
                    {
                        H = Hnew;
                        updateTuningcurve(keynumber);
                        mParameters->setDoubleParameter("entropy", H);

                        if (H < bestH)
                        {
                            bestH = H;
                            bestPitch = mPitch;
                        }
                    }
                    else
                    {
                        modifySpectralComponent(keynumber, oldpitch);
                    }
                }
                else
                {
                    // (b) Section shift (+/- 1 cent) respecting stage bounds & locks
                    std::vector<int> savePitch(mPitch);
                    int sign = (probdist(generator) < 0.5 ? 1 : -1);

                    if (keynumber < mKeyNumberOfA4)
                    {
                        int upperBound = (lockMinKey >= 0 && keynumber < lockMinKey)
                                         ? std::min(keynumber, lockMinKey - 1)
                                         : keynumber;
                        for (int k = minActiveKey; k <= upperBound; ++k)
                            if (isKeyEditable(k) && isPitchWithinBounds(k, mPitch[k] + sign))
                                mPitch[k] += sign;
                    }
                    else
                    {
                        int lowerBound = (lockMaxKey >= 0 && keynumber > lockMaxKey)
                                         ? std::max(keynumber, lockMaxKey + 1)
                                         : keynumber;
                        for (int k = lowerBound; k <= maxActiveKey; ++k)
                            if (isKeyEditable(k) && isPitchWithinBounds(k, mPitch[k] + sign))
                                mPitch[k] += sign;
                    }

                    reloadAccumulator();
                    double Hnew = computeEntropy();
                    double deltaH = Hnew - H;

                    if (deltaH < 0.0 || probdist(generator) < std::exp(-deltaH / T))
                    {
                        H = Hnew;
                        updateTuningcurve();
                        mParameters->setDoubleParameter("entropy", H);
                        methodRatio *= 0.995;

                        if (H < bestH)
                        {
                            bestH = H;
                            bestPitch = mPitch;
                        }
                    }
                    else
                    {
                        mPitch = savePitch;
                        reloadAccumulator();
                    }
                }
            }
        }
    }

    // Besten gefundenen Zustand aus dem SA exakt wiederherstellen
    mPitch = bestPitch;
    reloadAccumulator();
    H = computeEntropy();
    updateTuningcurve();
    mParameters->setDoubleParameter("entropy", H);

    // ------------------------------------------------------------------------
    // Step 3: Zero-Temperature Polishing (1-Cent Feinschliff)
    // ------------------------------------------------------------------------
    if (doPolishing)
    {
        mParameters->setDoubleParameter("temperature", 0.0);
        mParameters->setStringParameter("phase", fullAccumulator ? "global_polish" : "temp_polish");
        LogI("Stage Polishing (T=0) started at H=%lf", H);
        uint64_t updatesSinceLastChange = 0;

        int stepsToFinish = 150;
        double lastProgress = 0.0;
        double pbAcc = 0.0;
        double pbVel = 0.0;

        std::uniform_int_distribution<int> polishDist(0, 1);

        while (not terminateThread())
        {
            ++updatesSinceLastChange;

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

            int keynumber;
            do { keynumber = keydist(generator); } while (!isKeyEditable(keynumber));

            int oldpitch = mPitch[keynumber];
            int delta = (polishDist(generator) == 0) ? -1 : 1;
            int newpitch = oldpitch + delta;

            if (!isPitchWithinBounds(keynumber, newpitch)) continue;

            modifySpectralComponent(keynumber, newpitch);
            double Hnew = computeEntropy();
            if (Hnew < H)
            {
                H = Hnew;
                updateTuningcurve(keynumber);
                mParameters->setDoubleParameter("entropy", H);
                updatesSinceLastChange /= 2;
            }
            else
            {
                modifySpectralComponent(keynumber, oldpitch);
            }
        }
    }
}


//-----------------------------------------------------------------------------
//     Entropy minimization (Warmstart Temperament -> Free Global SA)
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

    // Kernbereich um A4 definieren (D4 bis E5: je 1 Quinte unter/über A4 = 15 Tasten)
    int tempMin = std::max(0, mKeyNumberOfA4 - 7);
    int tempMax = std::min(mNumberOfKeys - 1, mKeyNumberOfA4 + 7);

    // Phase 1: Temperament-Warmstart (nur D4 bis E5 im Akkumulator & editierbar, A4 fix)
    runOptimizationStage(tempMin, tempMax, -1, -1, false, generator, false, true);
    if (terminateThread()) return;

    // Phase 2: Globales SA über alle 88 Tasten, D4-E5 bleibt als Anker gesperrt (ohne Zwischen-Polishing)
    runOptimizationStage(0, mNumberOfKeys - 1, tempMin, tempMax, true, generator, false, false);
    if (terminateThread()) return;

    // Phase 3: D4-E5 freigeben -> freies globales Reheating + finales T=0 Polishing
    runOptimizationStage(0, mNumberOfKeys - 1, -1, -1, true, generator, true, true);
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
