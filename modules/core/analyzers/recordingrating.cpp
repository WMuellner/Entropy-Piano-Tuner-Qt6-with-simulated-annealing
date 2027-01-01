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
//                  Rating of a recorded key (noise, two pitches)
//=============================================================================

#include "recordingrating.h"

#include <algorithm>
#include <cmath>

namespace {

// The spectrum of a key has a resolution of one cent per index.

/// Highest partial taken into account
const int MAX_PARTIAL = 12;

/// Distance in cents to the edge of the spectrum required for a partial
const int EDGE = 45;

/// The top of a partial is searched up to this distance in cents
const int PEAK_RANGE = 25;

/// Height above the noise in dB at which a partial counts as clear
const double CLEAR_DECIBEL = 20;

/// All energy up to this distance in cents from a partial belongs to the key
const int SHARE_RANGE = 35;

/// Highest partial taken into account for the share of the energy
const int MAX_SHARE_PARTIAL = 39;

/// Number of neighboring keys used for a comparison of the pitch ...
const int MAX_NEIGHBORS = 5;

/// ... at least this number is needed ...
const int MIN_NEIGHBORS = 3;

/// ... and they must not be farther away than this number of keys
const int NEIGHBOR_RANGE = 6;

/// Different pitches are searched up to this distance in cents
const int PITCH_RANGE = 30;

/// Height above the noise in dB needed for searching different pitches
const double PITCH_DECIBEL = 15;

/// A second pitch must reach this share of the loudest one ...
const double PITCH_SHARE = 0.12;

/// ... and exceed the noise level by this factor. Single peaks of the noise
/// reach about ten times its median.
const double PITCH_NOISE_FACTOR = 20;

/// Two tops are different pitches if the spectrum between them falls below this
/// share of the lower one
const double PITCH_VALLEY = 0.6;

/// Minimal distance of two pitches in cents. A recording of a single string
/// has shown distances up to 3.5 cents.
const double MIN_PITCH_DISTANCE = 4;

/// Above this frequency in Hz (from D#6) the pitch distance is uncertain
const double RELIABLE_PITCH_FREQUENCY = 1209;

///////////////////////////////////////////////////////////////////////////////
/// \brief Number of clear partials needed for a good level
///
/// The limits lie between B4 and C5, B5 and C6, C#7 and D7. In the treble the
/// partials decay quickly and leave the range of the spectrum.
/// \param f : Frequency of the key in Hz
///////////////////////////////////////////////////////////////////////////////

int requiredPartials (double f)
{
    if (f < 508)  return 4;
    if (f < 1017) return 3;
    if (f < 2283) return 2;
    return 1;
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Share of the energy which has to belong to the partials
///
/// Undisturbed recordings usually reach more than 0.9. From D7 on the tone is
/// short and weak, and a single undisturbed recording has shown only 0.58.
/// \param f : Frequency of the key in Hz
///////////////////////////////////////////////////////////////////////////////

double requiredShare (double f)
{
    return f < 2283 ? 0.6 : 0.5;
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Inharmonicity of a key
///
/// Without a measured value the average of pianos is used (see FFTAnalyzer).
///////////////////////////////////////////////////////////////////////////////

double getInharmonicity (const Key &key)
{
    const double f = key.getRecordedFrequency();
    const double B = key.getMeasuredInharmonicity();
    if (B > 0) return B;
    return f > 100 ? exp(-15.45 + 1.354*log(f)) : 0.000099575;
}

} // namespace


//-----------------------------------------------------------------------------
//                          Constructor, rating a key
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Rate a recorded key
/// \param key : The key with spectrum, recorded frequency and inharmonicity
///////////////////////////////////////////////////////////////////////////////

RecordingRating::RecordingRating (const Key &key)
{
    if (not key.isRecorded() or key.getRecordedFrequency() < 20) return;

    findPartials(key);
    if (mPartials.empty()) return;      // the key has no spectrum

    for (const Partial &p : mPartials) if (p.decibel > CLEAR_DECIBEL) ++mClearPartials;
    mRequiredPartials = requiredPartials(key.getRecordedFrequency());

    if (mClearPartials >= mRequiredPartials) mLevel = Level::GOOD;
    else if (mClearPartials > 0 and 2*mClearPartials >= mRequiredPartials) mLevel = Level::FAIR;
    else mLevel = Level::POOR;

    // A noise recorded together with the key lowers the level
    findPartialShare(key);
    mDisturbed = (mPartialShare < requiredShare(key.getRecordedFrequency()));
    if (mDisturbed and mLevel == Level::GOOD) mLevel = Level::FAIR;

    findPitchDistance(key.getSpectrum());
    mPitchDistanceReliable = (key.getRecordedFrequency() < RELIABLE_PITCH_FREQUENCY);
}


//-----------------------------------------------------------------------------
//                Find the partials and their height above noise
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Find the partials of the key and their height above the noise
///
/// The noise level is the median of the spectrum in the middle between the
/// partial and its neighbors.
/// \param key : The key with spectrum, recorded frequency and inharmonicity
///////////////////////////////////////////////////////////////////////////////

void RecordingRating::findPartials (const Key &key)
{
    const Key::SpectrumType &spectrum = key.getSpectrum();
    const int size = static_cast<int>(spectrum.size());
    if (std::none_of(spectrum.begin(), spectrum.end(), [](double x) { return x > 0; })) return;

    const double f = key.getRecordedFrequency();
    const double B = getInharmonicity(key);

    // Append the part of the spectrum between two frequencies
    std::vector<double> noise;
    const double lowest = Key::IndexToFrequency(0);
    auto append = [&] (double from, double to)
    {
        const int a = std::max(0, static_cast<int>(Key::FrequencyToRealIndex(std::max(from, 1.01*lowest))));
        const int b = std::min(size, static_cast<int>(Key::FrequencyToRealIndex(std::max(to, 1.02*lowest))));
        for (int i = a; i < b; ++i) noise.push_back(spectrum[i]);
    };

    for (int n = 1; n <= MAX_PARTIAL; ++n)
    {
        const double fn = f * n * sqrt((1 + B*n*n) / (1 + B));
        const double position = Key::FrequencyToRealIndex(fn);
        if (position - EDGE < 0) continue;
        if (position + EDGE > size) break;

        const auto begin = spectrum.begin() + static_cast<int>(position - PEAK_RANGE);
        const double peak = *std::max_element(begin, begin + 2*PEAK_RANGE + 1);

        noise.clear();
        append(fn + 0.35*f, fn + 0.65*f);
        append(fn - 0.65*f, fn - 0.35*f);
        double level = 0;
        if (not noise.empty())
        {
            const auto middle = noise.begin() + noise.size()/2;
            std::nth_element(noise.begin(), middle, noise.end());
            level = *middle;
        }
        const double tiny = 1e-30;      // avoid division by zero
        mPartials.push_back({static_cast<int>(position),
                             10*log10(std::max(peak,tiny) / std::max(level,tiny))});
    }
}


//-----------------------------------------------------------------------------
//                   Share of the energy in the partials
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Find the share of the energy which belongs to the partials
///
/// A piano string produces sharp lines, whereas coughing, knocking and talking
/// spread over the whole spectrum. The range below the fundamental is ignored,
/// since it contains the rumble of the room.
/// \param key : The key with spectrum, recorded frequency and inharmonicity
///////////////////////////////////////////////////////////////////////////////

void RecordingRating::findPartialShare (const Key &key)
{
    const Key::SpectrumType &spectrum = key.getSpectrum();
    const int size = static_cast<int>(spectrum.size());
    const double f = key.getRecordedFrequency();
    const double B = getInharmonicity(key);

    // first index that does not belong to the range below the fundamental
    const double lowest = std::max(f*5/6, Key::IndexToFrequency(0));
    int next = std::max(0, static_cast<int>(Key::FrequencyToRealIndex(lowest)));

    double total = 0, partials = 0;
    for (int i = next; i < size; ++i) total += spectrum[i];

    for (int n = 1; n <= MAX_SHARE_PARTIAL; ++n)
    {
        const double fn = f * n * sqrt((1 + B*n*n) / (1 + B));
        const int position = static_cast<int>(Key::FrequencyToRealIndex(fn));
        if (position - SHARE_RANGE >= size) break;
        // high partials overlap, therefore each index is counted only once
        const int end = std::min(size, position + SHARE_RANGE + 1);
        for (int i = std::max(next, position - SHARE_RANGE); i < end; ++i) partials += spectrum[i];
        next = std::max(next, end);
    }
    mPartialShare = (total > 0 ? partials/total : 0);
}


//-----------------------------------------------------------------------------
//                 Compare the pitch with the neighboring keys
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Distance to the pitch of the neighboring keys
///
/// A noise or another key sounding at the same time may lead to a wrong
/// frequency. The neighboring keys tell whether it is plausible, even if the
/// whole piano is out of tune. The median of them is used, so that a single
/// wrong neighbor does not matter. Keys which have been tuned after the
/// recording are ignored, since they have a different pitch now.
/// \param piano : The piano with the keys recorded so far
/// \param keynumber : Number of the key, which itself is not compared
/// \param frequency : Recorded frequency of this key in Hz
/// \return Distance in cents, positive if the key is too high. Zero if there
/// are not enough recorded neighbors.
///////////////////////////////////////////////////////////////////////////////

double RecordingRating::getNeighborDistance (const Piano &piano, int keynumber, double frequency)
{
    const int numberOfKeys = piano.getKeyboard().getNumberOfKeys();
    if (keynumber < 0 or keynumber >= numberOfKeys or frequency <= 0) return 0;

    std::vector<double> distances;
    for (int d = 1; d <= NEIGHBOR_RANGE; ++d) for (const int k : {keynumber-d, keynumber+d})
    {
        if (k < 0 or k >= numberOfKeys or static_cast<int>(distances.size()) >= MAX_NEIGHBORS) continue;
        const Key &key = piano.getKey(k);
        if (not key.isRecorded() or key.getRecordedFrequency() < 20 or key.getTunedFrequency() > 0) continue;
        distances.push_back(1200*log2(frequency/key.getRecordedFrequency()) - 100*(keynumber-k));
    }
    if (static_cast<int>(distances.size()) < MIN_NEIGHBORS) return 0;

    std::sort(distances.begin(), distances.end());
    const size_t middle = distances.size()/2;
    return distances.size() % 2 == 1 ? distances[middle] : (distances[middle-1]+distances[middle])/2;
}


//-----------------------------------------------------------------------------
//                    Find different pitches of the strings
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Find different pitches of the strings
///
/// Strings of a key which are not in tune with each other generate several tops
/// next to each other in the partials. The same distance in cents recurs in
/// different partials, while tops caused by noise or beats are scattered.
/// Therefore, only distances found in several partials count. The result is the
/// largest of them.
/// \param spectrum : Spectrum of the key
///////////////////////////////////////////////////////////////////////////////

void RecordingRating::findPitchDistance (const Key::SpectrumType &spectrum)
{
    // Distances between all tops, separately for each partial
    std::vector<std::vector<double>> distances;
    for (const Partial &p : mPartials)
    {
        if (p.decibel < PITCH_DECIBEL) continue;

        const auto window = spectrum.begin() + (p.index - PITCH_RANGE);
        const int width = 2*PITCH_RANGE;
        const double peak = *std::max_element(window, window + width + 1);
        const double noise = peak / pow(10, p.decibel/10);
        const double limit = std::max(PITCH_SHARE*peak, PITCH_NOISE_FACTOR*noise);

        std::vector<int> tops;
        for (int i = 1; i < width; ++i)
        {
            if (window[i] < window[i-1] or window[i] <= window[i+1] or window[i] <= limit) continue;
            if (not tops.empty())
            {
                // Merge tops which are too close or not clearly separated
                const int last = tops.back();
                const double valley = *std::min_element(window + last, window + i + 1);
                if (i - last < 3 or valley > PITCH_VALLEY*std::min(window[i], window[last]))
                {
                    if (window[i] > window[last]) tops.back() = i;
                    continue;
                }
            }
            tops.push_back(i);
        }

        distances.emplace_back();
        for (size_t a = 0; a < tops.size(); ++a)
            for (size_t b = a+1; b < tops.size(); ++b)
                distances.back().push_back(tops[b] - tops[a]);
    }

    // Look for the largest distance which recurs in several partials
    double largest = 0, result = 0;
    for (const auto &candidates : distances) for (const double d : candidates)
    {
        if (d <= largest) continue;
        const double tolerance = std::max(1.5, 0.1*d);
        double sum = 0;
        int hits = 0;
        for (const auto &list : distances)
        {
            double closest = -1;
            for (const double x : list)
                if (closest < 0 or std::abs(x-d) < std::abs(closest-d)) closest = x;
            if (closest < 0 or std::abs(closest-d) > tolerance) continue;
            sum += closest;
            ++hits;
        }
        if (hits >= 2 and hits >= 0.35*distances.size())
        {
            largest = d;
            result = sum / hits;
        }
    }
    mPitchDistance = (result >= MIN_PITCH_DISTANCE ? result : 0);
}
