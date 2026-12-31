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
//              Common base of the entropy minimizing algorithms
//=============================================================================

#include "entropyalgorithm.h"

#include <atomic>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>

#include "../system/eptexception.h"
#include "../system/log.h"
#include "../math/mathtools.h"
#include "../messages/messagehandler.h"
#include "../messages/messagechangetuningcurve.h"
#include "../messages/messagecaluclationprogress.h"

#include "auditorypreprocessing.h"

//-----------------------------------------------------------------------------
//                      Fast computation of a*log(a)
//-----------------------------------------------------------------------------

namespace
{

///////////////////////////////////////////////////////////////////////////////
/// \brief Fast natural logarithm for the terms a*log(a) of the entropy
///
/// Why: The search for the best tuning curve needs hundreds of millions of
/// logarithms. The function log() of some compilers is slow (with MinGW about
/// seven times slower than with Linux) and took most of the computing time.
///
/// How: The logarithm turns a product into a sum. Every positive number is
/// therefore split into three factors whose logarithms are easy to get:
///
///     a = 2^k * c * (1+r)     =>    log(a) = k*log(2) + log(c) + log(1+r)
///
/// 1. Power of two: a = 2^k * z with 1 <= z < 2. This is the way in which the
///    computer stores the number anyway, so k and z only have to be read.
/// 2. Table: The range 1 <= z < 2 is divided into 128 intervals of equal
///    size. c is the centre of the interval containing z. The values of
///    log(c) are computed only once when the program starts.
/// 3. Power series: The remaining factor z/c = 1+r is very close to 1, since
///    z differs from c by at most half an interval: |r| <= 1/256. Then
///    log(1+r) = r - r^2/2 + r^3/3 - r^4/4 + r^5/5 - r^6/6 + ...
///
/// Example: a = 10
///    1. 10 = 2^3 * 1.25                    3*log(2)       =  2.0794415
///    2. 1.25 is in interval number 32,
///       c = 1 + 32.5/128 = 1.25390625      log(c)         =  0.2262638
///    3. r = 1.25/1.25390625 - 1
///         = -0.0031153                     log(1+r)       = -0.0031201
///                                          sum = log(10)  =  2.3025852
///
/// Accuracy: The first omitted term of the series, r^7/7, is smaller than
/// 1E-17 and thus below the resolution of a double. What remains are the
/// rounding errors of the additions and multiplications. Hence the last
/// digits can differ from log(), the results are not identical bit by bit.
///
/// Requirement: The number format IEEE 754 with 64 bits, which is used by all
/// supported platforms. This is checked by the compiler below.
///////////////////////////////////////////////////////////////////////////////

class FastLogarithm
{
    static_assert(std::numeric_limits<double>::is_iec559 and sizeof(double) == 8,
                  "FastLogarithm requires 64-bit floating point numbers (IEEE 754)");

public:
    /// Compute the table. This is the only place where the slow log() is used.
    FastLogarithm() : mLog2(std::log(2.0))
    {
        for (int i = 0; i < Size; ++i)
        {
            const double centre = 1.0 + (i + 0.5) / Size;
            mInverse[i] = 1.0 / centre;
            // Use the rounded inverse here as well, so that both tables fit
            // together exactly: log(centre) = -log(1/centre)
            mLog[i] = -std::log(mInverse[i]);
        }
    }

    ///////////////////////////////////////////////////////////////////////////
    /// \brief Compute a*log(a)
    /// \param a : Any finite number, usually an element of the accumulator
    /// \return a*log(a), or 0 if a is zero or negative. Zero is the limit of
    ///         a*log(a) for a->0: empty bins do not contribute to the entropy.
    ///////////////////////////////////////////////////////////////////////////

    double xlogx (double a) const
    {
        if (not (a > 0)) return 0;

        // Numbers below 2E-308 are stored in a different way (denormalized),
        // the bit operations below would be wrong. They practically never
        // occur, therefore the ordinary function is good enough.
        if (a < std::numeric_limits<double>::min()) return a * std::log(a);

        // Step 1: Read the 64 bits of the number. They have the meaning
        //
        //     bit  63      sign, always 0 here because of a > 0
        //     bits 52-62   exponent k, stored as k+1023
        //     bits 0-51    digits of z after the binary point (z = 1.xxxxx)
        //
        // memcpy is the way allowed by the C++ standard to access the bits of
        // a number. The compiler replaces it by a single instruction.
        std::uint64_t bits;
        std::memcpy(&bits, &a, sizeof(bits));
        const int k = static_cast<int>(bits >> 52) - 1023;

        // Step 2: The number of the interval is the integer part of (z-1)*128.
        // Since 128 = 2^7 these are the first seven digits of z after the
        // binary point, i.e. the bits 45-51.
        const int i = static_cast<int>((bits >> 45) & (Size - 1));

        // Get z by keeping the digits and setting the exponent to k=0,
        // which is stored as 1023 = 0x3FF
        bits = (bits & 0x000FFFFFFFFFFFFFULL) | 0x3FF0000000000000ULL;
        double z;
        std::memcpy(&z, &bits, sizeof(z));

        // Step 3: r = z/c - 1. Multiplying by the tabulated value of 1/c is
        // faster than a division.
        const double r = z * mInverse[i] - 1.0;

        // log(1+r) = r - r^2/2 + r^3/3 - r^4/4 + r^5/5 - r^6/6, written in
        // nested form (Horner's method) to save multiplications
        const double series = r - r*r * (1.0/2 - r * (1.0/3 - r * (1.0/4
                                         - r * (1.0/5 - r * (1.0/6)))));

        return a * (k * mLog2 + mLog[i] + series);
    }

private:
    static const int Size = 128;    ///< Number of intervals, has to be 2^7 (see step 2)
    const double mLog2;             ///< log(2)
    double mInverse[Size];          ///< 1/c for the centre c of each interval
    double mLog[Size];              ///< log(c) for the centre c of each interval
};

/// The table is computed once when the library is loaded and never changed
/// afterwards. Therefore it can be used by several threads.
const FastLogarithm fastLogarithm;

} // namespace


//-----------------------------------------------------------------------------
//                             Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor
/// \param piano : The complete piano structure will be copied from here
///////////////////////////////////////////////////////////////////////////////

EntropyAlgorithm::EntropyAlgorithm(const Piano &piano,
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
/// Monte Carlo iteration. The part that differs between the algorithms is
/// implemented in minimizeEntropy().
///////////////////////////////////////////////////////////////////////////////

void EntropyAlgorithm::algorithmWorkerFunction()
{
    showPhase("preparing");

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
        updateRecordedEntropy();

        LogI("Compute initial condition");
        showPhase("initial_curve");
        ComputeInitialTuningCurve();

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

void EntropyAlgorithm::handleMessage(MessagePtr m)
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

bool EntropyAlgorithm::performAuditoryPreprocessing()
{
#if CONFIG_ENABLE_XMGRACE
    for (int k=0; k < mNumberOfKeys; ++k) writeSpectrum(k,"before");
#endif // CONFIG_ENABLE_XMGRACE

    LogI("Auditory preprocessing: start");
    AuditoryPreprocessing AP(mPiano);

    if (not AP.checkDataConsistency()) return false;

    LogI("Auditory preprocessing: Normalize spectra ");
    for (auto &key : mKeys)
    {
        AP.normalizeSpectrum(key);
        showCalculationProgress(key,0,0.25);
        if (cancelThread()) return false;
    }

    LogI("Auditory preprocessing: Clean spectra ");
    for (auto &key : mKeys)
    {
        AP.cleanSpectrum(key);
        showCalculationProgress(key,0.25,0.25);
        if (cancelThread()) return false;
    }

    LogI("Auditory preprocessing: Cut low frequencies ");
    for (auto &key : mKeys)
    {
        AP.cutLowFrequencies(key);
        showCalculationProgress(key,0.5,0.25);
        if (cancelThread()) return false;
    }

    LogI("Auditory preprocessing: Apply SPLA filter");
    AP.initializeSPLAFilter();
    for (auto &key : mKeys)
    {
        SpectrumType &spectrum = key.getSpectrum();
        AP.convertToSPLA(spectrum);
        showCalculationProgress(key,0.75,0.25);
        if (cancelThread()) return false;
    }

    LogI("Auditory preprocessing: Extrapolate missing inharmonicity values");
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

    LogI("Auditory preprocessing: Amend high-frequency spectral lines");
    AP.improveHighFrequencyPeaks();

    LogI("Auditory preprocessing: Mollify spectral lines");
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
    LogI("Auditory preprocessing: stop");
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

void EntropyAlgorithm::updateTuningcurve (int keynumber)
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

void EntropyAlgorithm::updateTuningcurve ()
{
    for (int keynumber = 0; keynumber < mNumberOfKeys; ++keynumber)
        updateTuningcurve(keynumber);
}


//-----------------------------------------------------------------------------
//       Clear the accumulator as well as the intensities and pitches
//-----------------------------------------------------------------------------

void EntropyAlgorithm::clear()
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

double EntropyAlgorithm::getElement (SpectrumType &spectrum, int m)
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

void EntropyAlgorithm::addToAccumulator (SpectrumType &spectrum,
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

void EntropyAlgorithm::modifySpectralComponent (int keynumber, int pitch)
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

bool EntropyAlgorithm::applyManualChanges(const std::function<bool(int)> &isKeyEditable)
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

void EntropyAlgorithm::setAllSpectralComponents ()
{
    mAccumulator.assign(NumberOfBins,0);
    for (int k=0; k<mNumberOfKeys; ++k)
    {
        Key &key = mKeys[k];
        SpectrumType &spectrum = key.getSpectrum();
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

void EntropyAlgorithm::ComputeInitialTuningCurve ()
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
//                 Start the minimization with the initial curve
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Copy the initial tuning curve to the actual pitches
///
/// The values are clamped to the envelope around equal temperament. The
/// displayed curve is updated.
///////////////////////////////////////////////////////////////////////////////

void EntropyAlgorithm::setPitchesToInitialCurve()
{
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
}


//-----------------------------------------------------------------------------
//          Smooth function of the key number defined by five values
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Cubic curve on each side of A4 through the given values
///
/// Used for all limits which are small in the middle and become larger
/// towards both ends of the keyboard.
/// \param keynumber : Number of the key
/// \param A0, A2, A4, A6, A7 : Values at these keys
/// \return Value at the given key
///////////////////////////////////////////////////////////////////////////////

double EntropyAlgorithm::cubicEnvelope (int keynumber, double A0, double A2,
                                        double A4, double A6, double A7) const
{
    auto f = [A4] (double a, double b, double k)
    { return A4 + a*k*k + b*k*k*k; };

    const double a1 = (-A0+8*A2-7*A4)/2304.0;
    const double b1 = (-A0+4*A2-3*A4)/55296.0;
    const double a2 = (-19*A4+27*A6-8*A7)/5184.0;
    const double b2 = (5*A4-9*A6+4*A7)/62208.0;

    const int dkey = keynumber - mKeyNumberOfA4;
    return dkey<0 ? f(a1,b1,dkey) : f(a2,b2,dkey);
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

double EntropyAlgorithm::getMaxDeviationFromET(int keynumber)
{
    return cubicEnvelope(keynumber, 65, 40, 25, 40, 65);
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

bool EntropyAlgorithm::isPitchWithinBounds(int keynumber, int pitch)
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
//          Entropy of a changed key, computed only where the sum changes
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Find the non-vanishing sections of all preprocessed spectra
///
/// Most of the bins are zero after the preprocessing. The sections found here
/// tell computeTrialEntropy() which bins can change if the key is moved.
/// Sections separated by short gaps are merged, because a few unnecessary
/// bins cost less than the handling of many small sections.
///////////////////////////////////////////////////////////////////////////////

void EntropyAlgorithm::findSpectralSections()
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

double EntropyAlgorithm::resetEntropy()
{
    setAllSpectralComponents();
    return recomputeEntropy();
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Check whether the entropy of the tuning can be computed
///
/// The entropy depends on the number of keys that are added up. A value of an
/// incomplete recording could not be compared with others, so all keys have to
/// be recorded, as for the algorithms which minimize the entropy. Those stop
/// with an error message if the data is not complete. For algorithms which only
/// display the entropy this is no error. They call this function first, which
/// tests the conditions of AuditoryPreprocessing::checkDataConsistency().
/// \return true if all keys have usable data
///////////////////////////////////////////////////////////////////////////////

bool EntropyAlgorithm::isEntropyComputable ()
{
    for (Key &key : mKeys)
    {
        const double f = key.getRecordedFrequency();
        const double B = key.getMeasuredInharmonicity();
        SpectrumType &spectrum = key.getSpectrum();
        if (not key.isRecorded() or f < 20 or f > 20000 or B < 0 or B > 1
                or spectrum.size() != static_cast<size_t>(Key::NumberOfBins)
                or MathTools::computeNorm(spectrum) == 0) return false;
    }
    return true;
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the entropy of the piano as it was recorded
///
/// The entropy is computed from the same preprocessed spectra as the entropy of
/// the tuning curve, so both values can be compared. All keys are shifted by the
/// same amount so that A4 has the pitch 440 Hz, as in the tuning curve. The result
/// is written to the parameter "entropyRecorded".
///
/// Attention: Call this function after the preprocessing. It overwrites mPitch
/// and the accumulator.
/// \return Entropy of the recorded state
///////////////////////////////////////////////////////////////////////////////

double EntropyAlgorithm::updateRecordedEntropy()
{
    const double pitchA4 = getRecordedPitchET440(mKeyNumberOfA4);
    for (int k = 0; k < mNumberOfKeys; ++k)
        mPitch[k] = MathTools::roundToInteger(getRecordedPitchET440(k) - pitchA4);
    const double H = resetEntropy();
    if (mParameters->hasDoubleParameter("entropyRecorded"))
        mParameters->setDoubleParameter("entropyRecorded", H);
    LogI("Entropy of the recording: H=%lf", H);
    return H;
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the entropy of the current accumulator from scratch
///
/// Has to be called whenever the accumulator was changed by anything else
/// than acceptTrial().
/// \return Entropy
///////////////////////////////////////////////////////////////////////////////

double EntropyAlgorithm::recomputeEntropy()
{
    mEntropyTerms.assign(NumberOfBins, 0);
    mIntensitySum = 0;
    mEntropyTermSum = 0;
    for (int m = 0; m < NumberOfBins; ++m)
    {
        const double a = mAccumulator[m];
        if (a <= 0) continue;
        mEntropyTerms[m] = fastLogarithm.xlogx(a);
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
///
/// Why this is possible: With the elements a of the accumulator and their sum
/// S, the entropy of the normalized spectrum p = a/S is
///
///     H = - sum p*log(p) = log(S) - T/S     with   T = sum a*log(a)
///
/// The accumulator does not have to be normalized, only the two sums S and T
/// are needed (mIntensitySum and mEntropyTermSum). If a single key is moved,
/// most elements a stay the same. It is sufficient to subtract the old and to
/// add the new contributions of the bins where the spectrum of this key does
/// not vanish, either at the old or at the new position.
/// \param keynumber : Number of the key
/// \param pitch : Pitch to be tested
/// \return Entropy with this pitch
///////////////////////////////////////////////////////////////////////////////

double EntropyAlgorithm::computeTrialEntropy(int keynumber, int pitch)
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
            const double term = fastLogarithm.xlogx(a);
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

void EntropyAlgorithm::acceptTrial()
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

bool EntropyAlgorithm::isKeyEditable(int k)
{
    return k != mKeyNumberOfA4 and mKeys[k].isRecorded();
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Leave out the updates of the tuning curve while nobody can see it
///
/// This is used if a dialog covers the whole window. The entropy is still
/// updated. The curve at the end of a search is shown in any case.
/// \param hidden : True if the tuning curve is covered
///////////////////////////////////////////////////////////////////////////////

static std::atomic<bool> tuningCurveHidden(false);

void EntropyAlgorithm::setTuningCurveHidden(bool hidden)
{
    tuningCurveHidden = hidden;
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Show tuning curve and entropy, at most ten times per second
///
/// The search changes the curve much faster than it can be drawn. If the
/// user interface has not yet processed the previous messages, the update is
/// left out. Otherwise the messages would pile up on slow devices and the
/// interface would no longer react. At least one update per second is shown.
/// On Android there is a longer break between two updates of the curve, because
/// drawing takes much longer there. The result does not depend on the updates.
/// \param H : Current entropy
/// \param force : Show the values in any case
///////////////////////////////////////////////////////////////////////////////

void EntropyAlgorithm::showCurrentState(double H, bool force)
{
    const auto now = std::chrono::steady_clock::now();
#if defined(__ANDROID__)
    if (force or now - mLastEntropyDisplay >= std::chrono::milliseconds(100))
    {
        mLastEntropyDisplay = now;
        mParameters->setDoubleParameter("entropy", H);
    }
    if (not force and (tuningCurveHidden or now - mLastDisplay < std::chrono::seconds(2)
                       or MessageHandler::getSingleton().isBusy())) return;
    mLastDisplay = now;
    updateTuningcurve();
#else
    const auto elapsed = now - mLastDisplay;
    if (not force)
    {
        if (elapsed < std::chrono::milliseconds(100)) return;
        if (elapsed < std::chrono::seconds(1) and
            MessageHandler::getSingleton().isBusy()) return;
    }
    mLastDisplay = now;
    updateTuningcurve();
    mParameters->setDoubleParameter("entropy", H);
#endif
}


//-----------------------------------------------------------------------------
//                             Systematic search
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Test all allowed pitches of each key until nothing changes any more
///
/// The keys are processed from A4 outwards. Afterwards no change of a single
/// key can decrease the entropy. No random numbers are involved, so the same
/// starting point always leads to the same tuning curve.
///////////////////////////////////////////////////////////////////////////////

void EntropyAlgorithm::runSystematicSearch()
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
        LogI("Systematic search: pass %d finished, H=%lf", pass, H);
    }
    showCurrentState(resetEntropy(), true);
}


//-----------------------------------------------------------------------------
//                  compute recorded pitch against ET 440
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// Compute the pitch versus equal temperament 440 in cents.
/// \return Pitch in cents
///////////////////////////////////////////////////////////////////////////////

double EntropyAlgorithm::getRecordedPitchET440(int keynumber)
{
    double ET440 = 440.0 * pow(2,1.0/12.0*(keynumber-mKeyNumberOfA4));
    double frec = mKeys[keynumber].getRecordedFrequency();
    return 1200*log(frec/ET440)/MathTools::LOG2;
}


int EntropyAlgorithm::getRecordedPitchET440AsInt(int keynumber)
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

int EntropyAlgorithm::getPitchET440(int keynumber, double f)
{
    double ET440 = 440.0 * pow(2,1.0/12.0*(keynumber-mKeyNumberOfA4));
    return MathTools::roundToInteger(1200*log(f/ET440)/MathTools::LOG2);
}


//-----------------------------------------------------------------------------
//			Write function for development purposes
//-----------------------------------------------------------------------------

void EntropyAlgorithm::writeAccumulator(std::string filename)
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

void EntropyAlgorithm::writeSpectrum (int k,std::string filename, int pitch)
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
