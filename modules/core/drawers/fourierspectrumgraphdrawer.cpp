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
//            Drawer for drawing the spectrum with the peak markers
//=============================================================================

#include "fourierspectrumgraphdrawer.h"

#include "../messages/messagekeyselectionchanged.h"
#include "../messages/messagekeydatachanged.h"
#include "../piano/key.h"
#include "../piano/piano.h"

#include "../messages/messagenewfftcalculated.h"
#include "../messages/messagefinalkey.h"
#include "../messages/messageprojectfile.h"
#include "../messages/messagemodechanged.h"
#include "../math/mathtools.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>




const double FourierSpectrumGraphDrawer::updateInterval = 1.0;

//-----------------------------------------------------------------------------
//                              Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor of a FourierSpectrumGraphDrawer
/// \param graphics : Pointer to the graphics adapter
///////////////////////////////////////////////////////////////////////////////

FourierSpectrumGraphDrawer::FourierSpectrumGraphDrawer(GraphicsViewAdapter *graphics)
    : DrawerBase(graphics, updateInterval),
      mConcertPitch(0),
      mKeyNumberOfA4(0),
      mNumberOfKeys(-1),
      mSamplingRate(0),
      mCurrentOperationMode(MODE_IDLE),
      mSelectedKey(nullptr),
      mSelectedKeyIndex(-1),
      mFinalKeyIndex(-1),
      mOvertoneView(false),
      mOvertoneAxis(false),
      mOvertoneKeyIndex(-1),
      mOvertoneF1(0),
      mOvertoneMin(0),
      mOvertoneMax(1),
      mPiano(nullptr),
      mLiveKeyIndex(-1),
      mLiveF1(0)
{
}

//-----------------------------------------------------------------------------
//                           Draw the spectrum
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Draw the spectrum.
///
/// The function updateSpectrum() draws the background grid and the curve.
///////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::draw()
{
    // update (draw) the grid and the spectrum
    updateSpectrum();
}


//-----------------------------------------------------------------------------
//                 Switch between keyboard and overtone view
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Switch between the keyboard axis and the overtone axis.
///
/// On the keyboard axis the spectrum is aligned with the keyboard below.
/// On the overtone axis the fundamental of the key is located at the left and
/// the partials follow to the right with equal distances (linear frequency
/// axis), so that all recorded partials of the high keys become visible.
/// \param enabled : true for the overtone axis
///////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::setOvertoneView(bool enabled)
{
    if (enabled == mOvertoneView) return;
    mOvertoneView = enabled;
    updateSpectrum();
}


//-----------------------------------------------------------------------------
//         Estimate the fundamental of the key sounding right now
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Estimate the fundamental frequency from the live spectrum.
///
/// During the recording the exact frequency of the key is not known yet, it is
/// measured after the key has been released. On a piano out of tune the
/// expected frequency would shift all partials against the numbered lines.
/// Therefore, this function moves a comb of the first partials over the live
/// curve, up to 80 cents to both sides, and looks for the best match. Using
/// several partials it works also for bass strings with a weak fundamental.
///
/// The result is used only for drawing the overtone axis.
/// \param polygon : Live spectrum (frequency, intensity)
/// \param fExpected : Expected fundamental frequency in Hz
/// \param B : Expected inharmonicity
/// \return Frequency in Hz and score. The score is 0 if no clear tone is found.
///////////////////////////////////////////////////////////////////////////////

std::pair<double, double> FourierSpectrumGraphDrawer::estimateFundamental(const FFTPolygon &polygon,
                                                                          double fExpected, double B)
{
    const std::pair<double, double> nothing(fExpected, 0.0);
    // Higher partials depend too much on B. For high keys the fundamental is the
    // strongest partial while the others are weak and often doubled.
    const int maxPartials = fExpected > 1000 ? 1 : 10;
    const int range = 80;           // search range in +/- cents
    const int noiseRange = 150;     // range for the noise level in +/- cents
    const double minRatio = 10;     // a partial has to exceed the noise by this factor
    const double maxScore = 7;      // limits the influence of a single strong partial
    if (polygon.size() < 2 or fExpected <= 0) return nothing;

    auto shifted = [](double f, double cents) { return f * pow(2.0, cents / 1200.0); };

    // Logarithmic height above the noise as a function of the shift in cents
    typedef std::vector<double> Heights;
    std::vector<Heights> partials;
    for (int n = 1; n <= maxPartials; ++n)
    {
        const double fn = fExpected * n * sqrt((1 + B * n * n) / (1 + B));
        if (shifted(fn, noiseRange) > polygon.rbegin()->first) break;
        const auto begin = polygon.lower_bound(shifted(fn, -noiseRange));
        const auto end = polygon.upper_bound(shifted(fn, noiseRange));
        std::vector<double> values;
        for (auto it = begin; it != end; ++it) values.push_back(it->second);
        if (values.size() < 5) continue;
        // The median is insensitive to the peak itself
        std::nth_element(values.begin(), values.begin() + values.size() / 2, values.end());
        const double noise = std::max(values[values.size() / 2], 1E-12);

        Heights heights;
        for (int c = -range; c <= range; ++c)
        {
            // Linear interpolation between the points of the curve
            const double f = shifted(fn, c);
            const auto right = polygon.lower_bound(f);
            if (right == polygon.begin() or right == polygon.end()) { heights.push_back(0); continue; }
            const auto left = std::prev(right);
            const double w = (f - left->first) / (right->first - left->first);
            const double y = (1 - w) * left->second + w * right->second;
            heights.push_back(y > noise ? log(y / noise) : 0);
        }
        partials.push_back(heights);
    }

    // Find the shift where the partials fit best
    int best = 0;
    double bestScore = 0;
    for (int i = 0; i <= 2 * range; ++i)
    {
        double score = 0;
        // The small second term leads to the top of peaks above the limit
        for (const Heights &h : partials) score += std::min(maxScore, h[i]) + 0.1 * h[i];
        if (score > bestScore) { bestScore = score; best = i; }
    }

    // Average over the exact positions of the clear peaks close to this shift.
    // The higher partials are more sensitive to B, so they get less weight.
    double sum = 0, weights = 0, clearScore = 0;
    int clearPeaks = 0, clearLowPeaks = 0;
    for (size_t n = 0; n < partials.size(); ++n)
    {
        const Heights &h = partials[n];
        const auto first = h.begin() + std::max(0, best - 15);
        const auto last = h.begin() + std::min(2 * range + 1, best + 16);
        const auto top = std::max_element(first, last);
        // A maximum at the edge of the window is the slope of something else
        if (top == first or top == last - 1 or *top < log(minRatio)) continue;
        const double height = std::min(maxScore, *top);
        const double weight = height / (n + 1);
        sum += weight * (static_cast<double>(top - h.begin()) - range);
        weights += weight;
        clearScore += height;
        ++clearPeaks;
        if (n < 2) ++clearLowPeaks;
    }

    // Some partials of another key may match by chance. Therefore, require at least
    // a third of all partials or the first two of them. If only the fundamental is
    // used, it has to be very strong.
    const int required = (static_cast<int>(partials.size()) + 2) / 3;
    if (clearPeaks == 0 or (clearPeaks < required and clearLowPeaks < 2)) return nothing;
    if (clearPeaks == 1 and clearScore < log(100.0)) return nothing;
    return std::make_pair(shifted(fExpected, sum / weights), clearScore);
}


//-----------------------------------------------------------------------------
//             Update the fundamental of the key during recording
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Update the fundamental used for the overtone axis during recording.
///
/// The search starts at the places where the key is likely to be found: at its
/// previous recording, otherwise at the deviation of the nearest recorded key
/// (neighboring keys are usually out of tune by a similar amount), and at the
/// pitch of the piano as a whole. If the live curve shows no clear tone, the
/// last value for this key or the first of these places is used.
///////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::updateLiveFundamental()
{
    if (not mPiano or not mPolygon) return;
    const int key = mOvertoneKeyIndex;
    const int maxDistance = 12;     // do not use keys farther away than an octave

    // Equal temperament, taking the measured pitch of the piano into account
    std::vector<double> candidates;
    candidates.push_back(mPiano->getEqualTempFrequency(key, 0, mPiano->getActualPitch()));

    // Deviation of the nearest recorded key (distance 0 is the key itself)
    for (int d = 0; d <= maxDistance and candidates.size() < 2; ++d)
    {
        for (int k : {key - d, key + d})
        {
            if (k < 0 or k >= mNumberOfKeys) continue;
            const double recorded = mPiano->getKey(k).getRecordedFrequency();
            if (not mPiano->getKey(k).isRecorded() or recorded <= 0) continue;
            candidates.insert(candidates.begin(), recorded * pow(2.0, (key - k) / 12.0));
            break;
        }
    }

    if (key != mLiveKeyIndex)
    {
        mLiveKeyIndex = key;
        mLiveF1 = candidates.front();
    }

    double bestF1 = 0, bestScore = 0;
    for (double f : candidates)
    {
        const auto result = estimateFundamental(*mPolygon, f, mPiano->getExpectedInharmonicity(f));
        if (result.second > bestScore) { bestF1 = result.first; bestScore = result.second; }
    }

    // Ignore tiny changes so that the picture does not tremble
    const double minChange = 6;     // cents
    if (bestF1 > 0 and fabs(1200.0 * log2(bestF1 / mLiveF1)) > minChange) mLiveF1 = bestF1;
}


//-----------------------------------------------------------------------------
//                       Determine the overtone axis
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Determine key, fundamental and section of the overtone axis.
///
/// The section is limited to the first 20 partials. For high keys it ends
/// where the data ends. If no key is known (e.g. during a recording before the
/// key has been recognized) the keyboard axis is used instead.
/// \return true if the overtone axis can be used
///////////////////////////////////////////////////////////////////////////////

bool FourierSpectrumGraphDrawer::updateOvertoneAxis()
{
    if (not mOvertoneView) return false;

    const double maxPartials = 20.5;    // right edge for low and middle keys
    const double margin = 0.06;         // space left of the fundamental

    // A just recorded key comes with its frequency. Do not use the selected key
    // here because the selection may already have moved on to the next key.
    const bool finalKey = (mPolygon and mKey and mCurrentOperationMode == MODE_RECORDING);
    mOvertoneKeyIndex = finalKey ? mFinalKeyIndex : mSelectedKeyIndex;
    if (mOvertoneKeyIndex < 0 or mOvertoneKeyIndex >= mNumberOfKeys) return false;

    // Default: equal temperament. The highest frequency is the end of the data.
    mOvertoneF1 = mConcertPitch * pow(2.0, (mOvertoneKeyIndex - mKeyNumberOfA4) / 12.0);
    double fmax = Key::IndexToFrequency(Key::NumberOfBins - 1);
    if (finalKey)
    {
        if (mKey->getRecordedFrequency() > 0) mOvertoneF1 = mKey->getRecordedFrequency();
    }
    else if (mSelectedKey)
    {
        // The computed frequency always refers to A4 = 440 Hz
        const double fRec = mSelectedKey->getRecordedFrequency();
        const double fTarget = mSelectedKey->getComputedFrequency() * mConcertPitch / 440.0;
        if (fTarget > 0)
        {
            mOvertoneF1 = fTarget;
            if (fRec > 0) fmax *= fTarget / fRec;   // the curve is shifted by this ratio
        }
        else if (fRec > 0 and mSelectedKey->isRecorded() and not mPolygon) mOvertoneF1 = fRec;
    }
    // While a key is sounding in the recording mode, it is not measured yet
    if (mPolygon and not finalKey and mCurrentOperationMode == MODE_RECORDING)
    {
        updateLiveFundamental();
        if (mLiveKeyIndex == mOvertoneKeyIndex and mLiveF1 > 0) mOvertoneF1 = mLiveF1;
    }
    if (mPolygon and not mPolygon->empty()) fmax = mPolygon->rbegin()->first;

    // At least the fundamental and its neighborhood should be visible. The left edge
    // follows from the condition that the fundamental is located at x = margin:
    // (1 - min) / (max - min) = margin, solved for min.
    mOvertoneMax = std::max(1.5, std::min(maxPartials, fmax / mOvertoneF1));
    mOvertoneMin = std::max(0.5, 1.0 - margin * (mOvertoneMax - 1.0) / (1.0 - margin));
    return true;
}


//-----------------------------------------------------------------------------
//                  Map frequency and intensity to coordinates
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Map a frequency to the x coordinate of the axis in use.
/// \param f : Frequency in Hz
/// \return x coordinate, visible if in [0,1]
///////////////////////////////////////////////////////////////////////////////

double FourierSpectrumGraphDrawer::getXPosition(double f) const
{
    if (mOvertoneAxis)
        return (f / mOvertoneF1 - mOvertoneMin) / (mOvertoneMax - mOvertoneMin);

    const double a = (mKeyNumberOfA4 + 0.5) / mNumberOfKeys;
    const double b = 12.0 / mNumberOfKeys / MathTools::LOG2;
    return a + b * log(f / mConcertPitch);
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Map a normalized intensity to the y coordinate.
/// \param v : Intensity in [0,1]
/// \return y coordinate, 0 is the upper edge
///////////////////////////////////////////////////////////////////////////////

double FourierSpectrumGraphDrawer::getYPosition(double v) const
{
    const double exponent = 0.3; // magnify low power spectral lines nonlinearly
    // The overtone view needs some space for the numbers at the lower edge
    return mOvertoneAxis ? 0.88 - 0.83 * pow(v, exponent)
                         : 1.0  - 0.95 * pow(v, exponent);
}


//-----------------------------------------------------------------------------
//                           Draw the background grid
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Draw gray vertical lines separating the keys.
///////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::drawKeyboardGrid()
{
    for (int i = 0; i <= mNumberOfKeys; i++)
    {
        double x = static_cast<double>(i)/mNumberOfKeys;
        GraphicsItem *item = mGraphics->drawLine (x, 0, x, 1, GraphicsViewAdapter::PEN_THIN_DARK_GRAY);
        if (item) item->setItemRole(ROLE_GLOBAL);
    }
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Draw a numbered line at each multiple of the fundamental together
/// with the name and the frequency of the key.
///
/// Because of the inharmonicity of the strings the actual partials are
/// located slightly to the right of these lines.
///////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::drawOvertoneGrid()
{
    for (int n = 1; n <= static_cast<int>(mOvertoneMax); ++n)
    {
        const double x = getXPosition(n * mOvertoneF1);
        GraphicsItem *item = mGraphics->drawLine(x, 0.12, x, 0.88, GraphicsViewAdapter::PEN_THIN_LIGHT_GRAY);
        if (item) item->setItemRole(ROLE_GLOBAL);
        item = mGraphics->drawText(x, 0.94, std::to_string(n), GraphicsViewAdapter::PEN_THIN_BLACK,
                                   GraphicsViewAdapter::TEXT_CENTERED);
        if (item) item->setItemRole(ROLE_GLOBAL);
    }

    // Name and frequency of the key in the upper right corner
    char frequency[32];
    std::snprintf(frequency, sizeof(frequency), "%.1f Hz", mOvertoneF1);
    const std::string label = mNoteNames[mOvertoneKeyIndex] + "   " + frequency;
    GraphicsItem *item = mGraphics->drawText(0.99, 0.08, label, GraphicsViewAdapter::PEN_THIN_BLACK,
                                             GraphicsViewAdapter::TEXT_HEADING);
    if (item) item->setItemRole(ROLE_GLOBAL);
}


//-----------------------------------------------------------------------------
//             Find the partials in the stored spectrum of a key
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Find the positions of the partials for the peak markers.
///
/// The peaks stored with a key cannot be used directly as marker positions:
/// For high keys the measured inharmonicity is often zero or too small, and
/// the peaks have been searched only +/- 20 cents around the expected position.
/// The actual partials are then located outside of this window.
///
/// For keys up to 1 kHz this function starts at the stored peaks. For higher
/// keys it determines the inharmonicity B from the spectrum itself, namely the
/// value for which all visible partials fit best. This B is used only here, for
/// the display. The stored data of the key is not changed.
///
/// A partial which does not rise clearly above the noise is left out instead of
/// marking an arbitrary position.
/// \param key : Recorded key with spectrum, peaks and recorded frequency
/// \return Indices of the maxima in the logarithmically binned spectrum
///////////////////////////////////////////////////////////////////////////////

std::vector<int> FourierSpectrumGraphDrawer::findPartials(const Key &key)
{
    const Key::SpectrumType &spec = key.getSpectrum();
    const double f1 = key.getRecordedFrequency();
    const int size = static_cast<int>(spec.size());
    std::vector<int> partials;
    if (size == 0 or f1 <= 0) return partials;

    const double minRatio = 10;     // a partial has to exceed the noise by this factor
    const int noiseWidth = 100;     // range for the noise level in +/- cents
    const double tolerance = 8;     // typical deviation from the formula in cents

    // Noise level around an index: the median is insensitive to the peaks themselves
    auto noiseLevel = [&spec, size](int m)
    {
        std::vector<double> range(spec.begin() + std::max(0, m - noiseWidth),
                                  spec.begin() + std::min(size, m + noiseWidth + 1));
        auto middle = range.begin() + range.size() / 2;
        std::nth_element(range.begin(), middle, range.end());
        return static_cast<double>(*middle);
    };

    // Find the best peak in a window around the index m. The height counts
    // logarithmically, and the more a peak is off the center the less it counts.
    // Returns the index (-1 if there is no clear peak) and its score.
    auto findPeak = [&](int m, int width)
    {
        std::pair<int, double> best(-1, 0.0);
        if (m - width - 3 < 0 or m + width + 3 >= size) return best;
        const double threshold = minRatio * noiseLevel(m);
        if (threshold <= 0) return best;
        for (int i = m - width; i <= m + width; ++i)
        {
            if (spec[i] < threshold) continue;
            // Accept only real maxima, not the slope of a peak outside of the window
            if (spec[i] < *std::max_element(spec.begin() + i - 3, spec.begin() + i + 4)) continue;
            const double score = log(minRatio * spec[i] / threshold) - pow((i - m) / tolerance, 2);
            if (best.first < 0 or score > best.second) best = std::make_pair(i, score);
        }
        return best;
    };

    // Low and middle keys: the stored peaks are reliable, just move to the top of the peak
    if (f1 <= 1000)
    {
        for (const auto &p : key.getPeaks())
        {
            const int i = findPeak(Key::FrequencyToIndex(p.first), 8).first;
            if (i >= 0 and (partials.empty() or i > partials.back())) partials.push_back(i);
        }
        return partials;
    }

    // High keys: expected position of the n-th partial for a given inharmonicity
    auto position = [f1](int n, double B)
    {
        return Key::FrequencyToIndex(f1 * n * sqrt((1 + B * n * n) / (1 + B)));
    };
    const int N = static_cast<int>(Key::IndexToFrequency(size - 1) / f1);

    // Scan B around the average value of pianos (see FFTAnalyzer::getExpectedInharmonicity).
    // Values far away from the average need more evidence.
    const double averageB = exp(-15.45 + 1.354 * log(f1));
    double optimalB = averageB, optimalScore = 0;
    for (double B = averageB / 2.5; B <= averageB * 2.5; B *= 1.02)
    {
        double score = -pow(log(B / averageB) / 0.5, 2);
        for (int n = 2; n <= N; ++n)
        {
            // Limit the score so that a single strong peak does not dominate
            score += std::max(0.0, std::min(8.0, findPeak(position(n, B), 8).second));
        }
        if (score > optimalScore) { optimalScore = score; optimalB = B; }
    }

    for (int n = 1; n <= N; ++n)
    {
        const int i = findPeak(position(n, optimalB), 20).first;
        if (i >= 0) partials.push_back(i);
    }
    return partials;
}


//-----------------------------------------------------------------------------
//                           Update the spectrum
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Function for updating the grid, the curves and the peak markers.
///
/// The function puts graphic items which are defined by different roles
/// (global, chart, peak). First all old elements are removed, then the grid of
/// the axis in use (keyboard or overtones) is drawn. There are two cases:
///
/// 1. While a key is recorded or tuned, the live spectrum held by mPolygon is
///    drawn as a red curve. The markers appear as soon as the recorded key is
///    known (mKey).
/// 2. Otherwise the stored spectrum of the selected key is drawn. The red curve
///    is shifted to the computed pitch and carries the markers, the blue curve
///    shows the original recording. Without a computed pitch there is only the
///    red curve, located at the recorded pitch.
////////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::updateSpectrum()
{
    // delete old grid, peaks and charts
    // ==========================================================================

    GraphicItemsList gridItems = mGraphics->getGraphicItemsByRole(ROLE_GLOBAL);
    for (GraphicsItem *gridItem : gridItems)
    {
        delete gridItem;
    }

    GraphicItemsList chartItems = mGraphics->getGraphicItemsByRole(ROLE_CHART);
    for (GraphicsItem *chartItem : chartItems)
    {
        delete chartItem;
    }

    GraphicItemsList peakItems = mGraphics->getGraphicItemsByRole(ROLE_PEAK);
    for (GraphicsItem *peakItem : peakItems)
    {
        delete peakItem;
    }

    GraphicsItem *item = nullptr;

    if (mConcertPitch <= 0 or mNumberOfKeys <= 0) return;

    // Choose the axis and draw the corresponding grid
    const bool overtoneAxis = updateOvertoneAxis();
    if (overtoneAxis != mOvertoneAxis)
    {
        mOvertoneAxis = overtoneAxis;
        overtoneAxisChanged(overtoneAxis);
    }
    if (mOvertoneAxis) drawOvertoneGrid();
    else drawKeyboardGrid();

    auto xposition = [this](double f) { return getXPosition(f); };
    auto yposition = [this](double v) { return getYPosition(v); };

    // The stored spectrum is drawn in steps of 4 cents for smooth performance on
    // mobile devices. The highest value of each step is taken so that the curve
    // reaches the peak markers.
    const int step = 4;
    auto strongest = [](const Key::SpectrumType &spec, int i)
    {
        const int end = std::min(i + step, static_cast<int>(spec.size()));
        return static_cast<int>(std::max_element(spec.begin() + i, spec.begin() + end) - spec.begin());
    };

    // Draw a square marking the peak of a partial
    auto drawMarker = [this](double x, double y)
    {
        if (x < 0 or x > 1) return;
        const double dx = 0.003;
        const double dy = 0.02;
        GraphicsItem *marker = mGraphics->drawFilledRect(x - dx / 2, y - dy / 2, dx, dy,
                                                         GraphicsViewAdapter::PEN_THIN_TRANSPARENT,
                                                         GraphicsViewAdapter::FILL_BLUE);
        if (marker) marker->setItemRole(ROLE_PEAK);
    };

    // CASE 1: Live spectrum during recording (if mPolygon exists)
    if (mPolygon)
    {
        if (mCurrentOperationMode == MODE_RECORDING && mKey)
        {
            // Place the markers on the maxima of the live curve next to the partials
            for (int i : findPartials(*mKey))
            {
                const double f = Key::IndexToFrequency(i);
                auto pos1 = mPolygon->lower_bound(f * 0.995);
                auto pos2 = mPolygon->upper_bound(f * 1.005);
                auto comp = [](const std::pair<double, double> &a, const std::pair<double, double> &b)
                    { return a.second < b.second; };
                auto maxelem = std::max_element(pos1, pos2, comp);
                if (maxelem != pos2) drawMarker(xposition(maxelem->first), yposition(maxelem->second));
            }
        }

        std::vector<GraphicsViewAdapter::Point> points;
        for (auto &p : *mPolygon)
        {
            double x = xposition(p.first);
            if (x >= 0 && x <= 1) points.push_back({x, yposition(p.second)});
        }
        item = mGraphics->drawChart(points, GraphicsViewAdapter::PEN_THIN_RED);
        if (item) item->setItemRole(ROLE_CHART);
        return;
    }

     // CASE 2: Stored spectrum of the selected key, shifted to the computed target pitch
    if (mSelectedKey && mSelectedKey->isRecorded())
    {
        const Key::SpectrumType &spec = mSelectedKey->getSpectrum();
        if (spec.empty()) return;

        double fRec = mSelectedKey->getRecordedFrequency();
        // The computed frequency always refers to A4 = 440 Hz, so convert it to the concert pitch
        double fTarget = mSelectedKey->getComputedFrequency() * mConcertPitch / 440.0;
        const bool hasTarget = (fRec > 0.0 && fTarget > 0.0);
        double shiftRatio = hasTarget ? (fTarget / fRec) : 1.0;

        // Find the maximum of the spectrum for a proper normalization
        double maxVal = *std::max_element(spec.begin(), spec.end());
        if (maxVal <= 0.0) return;

        // 1. Original recorded spectrum as blue reference curve (if the target curve differs)
        if (hasTarget && std::abs(fTarget - fRec) > 0.01)
        {
            std::vector<GraphicsViewAdapter::Point> origPoints;
            origPoints.reserve(spec.size() / 4 + 1);
            for (int i = 0; i < static_cast<int>(spec.size()); i += step)
            {
                const int k = strongest(spec, i);
                double fOrig = Key::IndexToFrequency(k);
                double x = xposition(fOrig);
                if (x >= 0.0 && x <= 1.0)
                {
                    double norm = spec[k] / maxVal;
                    origPoints.push_back({x, yposition(norm)});
                }
            }
            GraphicsItem *origItem = mGraphics->drawChart(origPoints, GraphicsViewAdapter::PEN_THIN_BLUE);
            if (origItem)
            {
                origItem->setItemRole(ROLE_CHART);
                origItem->setZOrder(-0.5);
            }
        }

        // 2. Mark the partials on the shifted curve
        for (int i : findPartials(*mSelectedKey))
            drawMarker(xposition(Key::IndexToFrequency(i) * shiftRatio), yposition(spec[i] / maxVal));

        // Draw the logarithmically binned target spectrum as a curve
        std::vector<GraphicsViewAdapter::Point> points;
        points.reserve(spec.size() / 4 + 1);
        for (int i = 0; i < static_cast<int>(spec.size()); i += step)
        {
            const int k = strongest(spec, i);
            double fShifted = Key::IndexToFrequency(k) * shiftRatio;
            double x = xposition(fShifted);
            if (x >= 0.0 && x <= 1.0)
            {
                double norm = spec[k] / maxVal;
                points.push_back({x, yposition(norm)});
            }
        }
        item = mGraphics->drawChart(points, GraphicsViewAdapter::PEN_THIN_RED);
        if (item) item->setItemRole(ROLE_CHART);
    }
}


//-----------------------------------------------------------------------------
//                           Clear the spectrum
//-----------------------------------------------------------------------------

/// \brief Clear the spectrum

void FourierSpectrumGraphDrawer::clear()
{ DrawerBase::clear(); }


//-----------------------------------------------------------------------------
//                             Message handler
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Message dispatcher for FourierSpectrumGraphDrawer.
/// \param m : Message pointer
///////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::handleMessage(MessagePtr m)
{
    switch (m->getType())
    {
    case Message::MSG_PROJECT_FILE:
    {
        auto mpf(std::static_pointer_cast<MessageProjectFile>(m));
        mPiano = &mpf->getPiano();
        mLiveKeyIndex = -1;
        mConcertPitch = mpf->getPiano().getConcertPitch();
        mNumberOfKeys = mpf->getPiano().getKeyboard().getNumberOfKeys();
        mKeyNumberOfA4 = mpf->getPiano().getKeyboard().getKeyNumberOfA4();
        mNoteNames.clear();
        for (int i = 0; i < mNumberOfKeys; ++i)
            mNoteNames.push_back(mpf->getPiano().getKeyboard().getNoteName(i));
        mPolygon.reset();
        mSelectedKey = nullptr;
        mSelectedKeyIndex = -1;
        redraw(true);
        break;
    }
    case Message::MSG_MODE_CHANGED:
    {
        auto mmc(std::static_pointer_cast<MessageModeChanged>(m));
        mCurrentOperationMode = mmc->getMode();
        if (mCurrentOperationMode != MODE_RECORDING)
        {
            mPolygon.reset();
            updateSpectrum();
        }
        break;
    }
    case Message::MSG_KEY_SELECTION_CHANGED:
    {
        auto mksc(std::static_pointer_cast<MessageKeySelectionChanged>(m));
        mSelectedKey = mksc->getKey();
        mSelectedKeyIndex = mksc->getKeyNumber();
        if (mCurrentOperationMode != MODE_RECORDING)
        {
            mPolygon.reset();
            updateSpectrum();
        }
        break;
    }
    case Message::MSG_KEY_DATA_CHANGED:
    {
        auto mkdc(std::static_pointer_cast<MessageKeyDataChanged>(m));
        if (mSelectedKey && mkdc->getIndex() == mSelectedKeyIndex &&
            mCurrentOperationMode != MODE_RECORDING)
        {
            updateSpectrum();
        }
        break;
    }

    case Message::MSG_NEW_FFT_CALCULATED:
    {
        // Update mPolygon
        auto mnfc(std::static_pointer_cast<MessageNewFFTCalculated>(m));
        if (mnfc->hasError())
        {
            mPolygon.reset();
        }
        else
        {
            mPolygon = mnfc->getPolygon();
            mSamplingRate = mnfc->getData()->samplingRate;
        }
        // Reset mKey
        mKey.reset();
        // Plot curve
        if (requestRedraw(mnfc->isFinal())) updateSpectrum();
        break;
    }
    case Message::MSG_CLEAR_RECORDING:
        // Clear everything, cancel spectrum
        mPolygon.reset();
        mKey.reset();
        mSelectedKey = nullptr;
        mSelectedKeyIndex = -1;
        redraw(true);
        break;
    case Message::MSG_CALCULATION_PROGRESS:
        redraw();
        break;
    case Message::MSG_FINAL_KEY:
    {
        // Update mKey
        auto mnfc(std::static_pointer_cast<MessageFinalKey>(m));
        mKey = mnfc->getFinalKey();
        mLiveKeyIndex = -1;     // the next recording starts from the new value
        mFinalKeyIndex = mnfc->getKeyNumber();
        if (requestRedraw(true)) updateSpectrum();
        break;
    }
    default:
        break;
    }
}

