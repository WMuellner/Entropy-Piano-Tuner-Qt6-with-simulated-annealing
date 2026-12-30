/*****************************************************************************
 * Copyright 2026 Walter Müllner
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
//                       Standard tunings algorithm
//=============================================================================

// Structure based on the Pitch Raise algorithm by Haye Hinrichsen

#include "standardtunings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

#include "core/messages/messagecaluclationprogress.h"
#include "core/messages/messagehandler.h"
#include "core/math/mathtools.h"

ALGORITHM_CPP_START(standardtunings)

namespace
{
/// Convert a frequency ratio to cents
double cents (double ratio) { return 1200.0 * std::log(ratio) / std::log(2.0); }

/// Median of a list of numbers, which must not be empty
double median (std::vector<double> values)
{
    std::sort(values.begin(), values.end());
    const size_t n = values.size();
    return 0.5 * (values[(n-1)/2] + values[n/2]);
}

/// Keys spanned by the interval that defines the stretch: octave or twelfth
int intervalSize (const std::string &method) { return method == "twelfth31" ? 19 : 12; }
}

//-----------------------------------------------------------------------------
//                             Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor
/// \param piano : Reference to the original piano, will be copied to mPiano
/// \param description : Short description of the algorithm
///////////////////////////////////////////////////////////////////////////////

StandardTunings::StandardTunings(const Piano &piano, const AlgorithmFactoryDescription &description) :
    EntropyAlgorithm(piano, description),
    mInharmonicity(piano.getKeyboard().getNumberOfKeys(), 0)
{
}


//-----------------------------------------------------------------------------
//                       Inharmonicity of all keys
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Typical inharmonicity of an average upright piano
///////////////////////////////////////////////////////////////////////////////

double StandardTunings::typicalInharmonicity (int keynumber) const
{
    return mPiano.getExpectedInharmonicity(mPiano.getEqualTempFrequency(keynumber,0,440));
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Estimate a smooth inharmonicity for a section of the strings
///
/// The logarithm of B is nearly a straight line within the bass section and
/// within the treble section. The slope of this line is the median of the
/// slopes of all pairs of keys (Theil-Sen estimator). In contrast to a least
/// squares fit, single wrong measurements, which are common in the highest
/// octaves, have hardly any influence.
///
/// A slope needs enough keys. With only a few of them the typical curve is
/// shifted so that it fits to the measured keys, and without any measured key
/// the typical curve is used as it is.
/// \param begin : first key of the section
/// \param end : first key behind the section
///////////////////////////////////////////////////////////////////////////////

void StandardTunings::estimateSection (int begin, int end)
{
    std::vector<std::pair<int,double>> points;      // key number, log(B)
    for (int k = begin; k < end; ++k)
    {
        const double B = mKeyboard[k].getMeasuredInharmonicity();
        if (B > 1E-10) points.push_back({k, std::log(B)});
    }
    mNumberOfMeasuredKeys += static_cast<int>(points.size());

    const size_t minimalNumber = 6;     // required for a slope of its own
    const int    minimalRange  = 12;    // in keys

    if (points.size() >= minimalNumber
            and points.back().first - points.front().first >= minimalRange)
    {
        std::vector<double> slopes, offsets;
        for (size_t i = 0; i < points.size(); ++i)
            for (size_t j = i+1; j < points.size(); ++j)
                slopes.push_back((points[j].second - points[i].second) /
                                 (points[j].first  - points[i].first));
        const double slope = median(slopes);
        for (const auto &p : points) offsets.push_back(p.second - slope*p.first);
        const double offset = median(offsets);
        for (int k = begin; k < end; ++k) mInharmonicity[k] = std::exp(offset + slope*k);
    }
    else
    {
        double shift = 0;
        if (not points.empty())
        {
            std::vector<double> differences;
            for (const auto &p : points)
                differences.push_back(p.second - std::log(typicalInharmonicity(p.first)));
            shift = median(differences);
        }
        for (int k = begin; k < end; ++k)
            mInharmonicity[k] = typicalInharmonicity(k) * std::exp(shift);
    }
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Estimate a smooth inharmonicity for all keys
///
/// The strings on the bass bridge and on the treble bridge are treated
/// separately. Afterwards, missing and obviously wrong values are replaced in
/// the local copy of the piano, because the metrics of the tuning curve need a
/// value for each key.
///////////////////////////////////////////////////////////////////////////////

void StandardTunings::estimateInharmonicity ()
{
    const int bass = std::min(std::max(mKeyboard.getNumberOfBassKeys(),0), mNumberOfKeys);
    mNumberOfMeasuredKeys = 0;
    estimateSection(0, bass);
    estimateSection(bass, mNumberOfKeys);

    const double maximalFactor = 1.5;   // deviation from the smooth curve
    for (int k = 0; k < mNumberOfKeys; ++k)
    {
        const double B = mKeyboard[k].getMeasuredInharmonicity();
        if (B < mInharmonicity[k]/maximalFactor or B > mInharmonicity[k]*maximalFactor)
            mKeyboard[k].setMeasuredInharmonicity(mInharmonicity[k]);
    }
}


//-----------------------------------------------------------------------------
//                                 Stretch
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Deviation of the n-th partial from n times the first partial
///
/// The n-th partial of a stiff string is proportional to n*sqrt(1+n*n*B).
/// \return Deviation in cents
///////////////////////////////////////////////////////////////////////////////

double StandardTunings::partialInCents (int keynumber, int n) const
{
    const double B = mInharmonicity[keynumber];
    return 0.5 * cents((1+n*n*B) / (1+B));
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Stretch of the interval above a key which makes its partials coincide
///
/// The method "register" follows a common practice of piano tuners: 6:3
/// octaves in the bass, 4:2 octaves in the middle, 2:1 octaves in the treble.
/// There are no jumps, the types are blended over one octave.
/// \param method : value of the parameter "stretch"
/// \param keynumber : lower key of the interval
/// \return Stretch in cents compared to the octave 2:1 or the twelfth 3:1
///////////////////////////////////////////////////////////////////////////////

double StandardTunings::intervalStretch (const std::string &method, int keynumber) const
{
    const int upper = keynumber + intervalSize(method);
    auto coincide = [this,keynumber,upper] (int n, int m)
    { return partialInCents(keynumber,n) - partialInCents(upper,m); };

    if (method == "octave21")  return coincide(2,1);
    if (method == "octave42")  return coincide(4,2);
    if (method == "twelfth31") return coincide(3,1);

    // Method "register", position of the lower key relative to A4 in octaves
    const double x = (keynumber - mKeyNumberOfA4) / 12.0;
    const double bass   = std::min(1.0, std::max(0.0, -1.0 - x));   // A2: 1, A3: 0
    const double treble = std::min(1.0, std::max(0.0, x));          // A4: 0, A5: 1
    return bass*coincide(6,3) + treble*coincide(2,1) + (1-bass-treble)*coincide(4,2);
}


///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the stretch of all keys
///
/// Like a tuner, we first divide one interval (the octave A3-A4, or a twelfth
/// around A4) evenly and copy it upwards and downwards from there.
/// \param method : value of the parameter "stretch"
/// \return Deviation from equal temperament in cents with A4=0, or an empty
/// vector if the keyboard is too small
///////////////////////////////////////////////////////////////////////////////

std::vector<double> StandardTunings::computeStretch (const std::string &method) const
{
    const int size  = intervalSize(method);
    const int first = mKeyNumberOfA4 - (size == 12 ? 12 : 10);
    const int last  = first + size;
    if (first < 0 or last >= mNumberOfKeys) return {};

    std::vector<double> pitch(mNumberOfKeys, 0);
    const double width = intervalStretch(method, first);
    for (int k = first; k <= last; ++k)          pitch[k] = width * (k-first) / size;
    for (int k = last+1; k < mNumberOfKeys; ++k) pitch[k] = pitch[k-size] + intervalStretch(method, k-size);
    for (int k = first-1; k >= 0; --k)           pitch[k] = pitch[k+size] - intervalStretch(method, k);

    const double pitchA4 = pitch[mKeyNumberOfA4];
    for (double &p : pitch) p -= pitchA4;
    return pitch;
}


//-----------------------------------------------------------------------------
//                               Temperament
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the deviation of all keys from equal temperament
///
/// A temperament is defined by the size of its fifths. The table contains for
/// each fifth of the chain Eb-Bb-F-C-G-D-A-E-B-F#-C#-G# by how many cents it is
/// narrower than the pure fifth 3:2. The twelfth fifth G#-Eb results from the
/// others. Twelve pure fifths exceed seven octaves by the Pythagorean comma, so
/// this is what all twelve fifths together have to lose. Four pure fifths
/// exceed two octaves and a pure major third by the syntonic comma, so fifths
/// narrowed by a quarter of it give pure major thirds.
///
/// Some temperaments exist in several versions. We use:
/// - meantone, Pythagorean: the unusable fifth is G#-Eb, as usual
/// - ordinaire: the reconstruction after d'Alembert and Rousseau (1752), with
///   C-G-D-A-E as in 1/4 comma meantone and four fifths wider than pure
/// - victorian: "Representative Victorian" by Moore, based on the measurements
///   of A. J. Ellis (1885) and published by O. Jorgensen
///
/// Sources for the definitions, checked against published cent tables:
/// Wikipedia (Young, Vallotti, Kirnberger, Werckmeister temperament and
/// quarter-comma meantone), Kyle Gann, "An Introduction to Historical Tunings",
/// the table of tuning systems of the Vienna Symphonic Library, Ross Duffin
/// (1/6 comma), tuning.ableton.com (d'Alembert-Rousseau), The Diapason,
/// "Machine Tuning" (Moore), and the Scala scale archive.
/// \param name : value of the parameter "temperament"
/// \return Deviation in cents, zero for all keys A
///////////////////////////////////////////////////////////////////////////////

std::vector<double> StandardTunings::computeTemperament (const std::string &name) const
{
    std::vector<double> deviation(mNumberOfKeys, 0);

    const double P = cents(531441.0/524288.0);      // Pythagorean comma, 23.46 cents
    const double S = cents(81.0/80.0);              // syntonic comma, 21.51 cents
    const double Y = 3*S/16;                        // Young: C-G-D-A-E
    const double Z = (P-4*Y)/4;                     // Young: Bb-F-C and E-B-F#
    const double W = S/12;                          // Ordinaire: G#-Eb-Bb-F-C wider than pure
    const double N = (P-S+4*W)/4;                   // Ordinaire: E-B-F#-C#-G#
    const double E = P/12;                          // equal temperament

    using Fifths = std::array<double,11>;
    const std::map<std::string, Fifths> temperaments =
    {   //                Eb-Bb Bb-F  F-C   C-G   G-D   D-A   A-E   E-B   B-F#  F#-C# C#-G#
        {"pythagorean",   {{0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0}}},
        {"meantone",      {{S/4,  S/4,  S/4,  S/4,  S/4,  S/4,  S/4,  S/4,  S/4,  S/4,  S/4}}},
        {"meantone6",     {{S/6,  S/6,  S/6,  S/6,  S/6,  S/6,  S/6,  S/6,  S/6,  S/6,  S/6}}},
        {"werckmeister3", {{0,    0,    0,    P/4,  P/4,  P/4,  0,    0,    P/4,  0,    0}}},
        {"ordinaire",     {{-W,   -W,   -W,   S/4,  S/4,  S/4,  S/4,  N,    N,    N,    N}}},
        {"vallotti",      {{0,    0,    P/6,  P/6,  P/6,  P/6,  P/6,  P/6,  0,    0,    0}}},
        {"kirnberger3",   {{0,    0,    0,    S/4,  S/4,  S/4,  S/4,  0,    0,    P-S,  0}}},
        {"young1",        {{0,    Z,    Z,    Y,    Y,    Y,    Y,    Z,    Z,    0,    0}}},
        {"victorian",     {{E-.5, E-.5, E-.5, E-.5, E+1.5,E+1.5,E+1.5,E-.5, E-.5, E-.5, E-.5}}}
    };
    const auto it = temperaments.find(name);
    if (it == temperaments.end()) return deviation;     // equal temperament

    // Go along the chain of fifths. A fifth has 7 semitones and Eb is 6 semitones above A.
    const double pureFifth = cents(3.0/2.0) - 700;      // compared to the equally tempered one
    std::array<double,12> notes{};                      // index: semitones above A
    int note = 6;
    for (double narrowing : it->second)
    {
        const int next = (note+7) % 12;
        notes[next] = notes[note] + pureFifth - narrowing;
        note = next;
    }

    for (int k = 0; k < mNumberOfKeys; ++k)
    {
        const int semitones = ((k-mKeyNumberOfA4) % 12 + 12) % 12;
        deviation[k] = notes[semitones] - notes[0];
    }
    return deviation;
}


//-----------------------------------------------------------------------------
//                                 Entropy
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Check whether the entropy of the tuning can be computed
///
/// The entropy depends on the number of keys that are added up. A value of an
/// incomplete recording could not be compared with others, so all keys have to
/// be recorded, as for the algorithms which minimize the entropy. Those stop
/// with an error message if the data is not complete. Here this is no error,
/// because the tuning curve does not need it. Therefore, the conditions of
/// AuditoryPreprocessing::checkDataConsistency() are tested here in advance.
/// \return true if all keys have usable data
///////////////////////////////////////////////////////////////////////////////

bool StandardTunings::isEntropyComputable ()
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
/// \brief Compute the entropy of the recorded piano with the given tuning
///
/// Each recorded spectrum is shifted from its recorded pitch to the pitch of
/// the tuning, then all spectra are added up. As in the other algorithms, the
/// pitches are rounded to whole cents, the resolution of the spectra.
///
/// Attention: This function changes the spectra and the inharmonicity in the
/// local copy of the piano.
/// \param pitch : Deviation of all keys from equal temperament in cents (A4=0)
/// \return Entropy, or 0 if the calculation was cancelled
///////////////////////////////////////////////////////////////////////////////

double StandardTunings::computeEntropy (const std::vector<double> &pitch)
{
    if (not performAuditoryPreprocessing()) return 0;
    for (int k = 0; k < mNumberOfKeys; ++k)
        mPitch[k] = MathTools::roundToInteger(pitch[k]);
    return resetEntropy();
}


//-----------------------------------------------------------------------------
//                             Worker function
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Compute the tuning curve: stretch plus temperament
///
/// As for all algorithms, the computed frequencies refer to A4 = 440 Hz. The
/// concert pitch of the piano is taken into account when tuning. The curve and
/// its metrics are available at once, the entropy takes a moment longer.
///////////////////////////////////////////////////////////////////////////////

void StandardTunings::algorithmWorkerFunction()
{
    const std::string stretchMethod   = mSettings.getStringParameter("stretch");
    const std::string temperamentName = mSettings.getStringParameter("temperament");
    LogI("Standard tuning: stretch %s, temperament %s",
         stretchMethod.c_str(), temperamentName.c_str());

    mParameters->setDoubleParameter("entropy", 0);  // no result yet

    // estimateInharmonicity() replaces wrong values. The preprocessing of the
    // spectra has its own method for this and needs the measured ones.
    std::vector<double> measuredInharmonicity;
    for (const Key &key : mKeys) measuredInharmonicity.push_back(key.getMeasuredInharmonicity());

    estimateInharmonicity();
    mParameters->setIntParameter("measuredKeys", mNumberOfMeasuredKeys);
    mParameters->setIntParameter("estimatedKeys", mNumberOfKeys-mNumberOfMeasuredKeys);
    if (mNumberOfMeasuredKeys == 0)
        LogW("No measured inharmonicity, using the values of a typical piano.");

    const std::vector<double> stretch     = computeStretch(stretchMethod);
    const std::vector<double> temperament = computeTemperament(temperamentName);
    if (stretch.empty())
    {
        LogW("The keyboard is too small for this tuning.");
        return;
    }

    std::vector<double> pitch(mNumberOfKeys);
    for (int k = 0; k < mNumberOfKeys; ++k)
    {
        CHECK_CANCEL_THREAD;
        pitch[k] = stretch[k] + temperament[k];
        updateTuningCurve(k, mPiano.getDefiningTempFrequency(k, pitch[k], 440));
    }

    // The metrics describe the stretch, so the intended unequal steps of the
    // temperament must not be counted as deviations.
    updateTuningMetrics(temperament);

    for (int k = 0; k < mNumberOfKeys; ++k)
        mKeys[k].setMeasuredInharmonicity(measuredInharmonicity[k]);
    if (isEntropyComputable()) mParameters->setDoubleParameter("entropy", computeEntropy(pitch));
    else LogI("Entropy not computed, because not all keys have been recorded properly.");
    showCalculationProgress(1);
}

ALGORITHM_CPP_END
