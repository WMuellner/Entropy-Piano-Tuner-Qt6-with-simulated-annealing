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

#include "../messages/messagenewfftcalculated.h"
#include "../messages/messagefinalkey.h"
#include "../messages/messageprojectfile.h"
#include "../messages/messagemodechanged.h"
#include "../math/mathtools.h"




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
      mSelectedKeyIndex(-1)
{
}

//-----------------------------------------------------------------------------
//                           Draw the spectrum
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Draw the spectrum.
///
/// This function first draws the background grid and then calls the function
/// updateSpectrum() which does the actual drawing of the curve.
///////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::draw()
{
    // draw gray vertical background grid
    for (int i = 0; i <= mNumberOfKeys; i++)
    {
        double x = static_cast<double>(i)/mNumberOfKeys;
        mGraphics->drawLine (x, 0, x, 1, GraphicsViewAdapter::PEN_THIN_DARK_GRAY);
    }

    // update (draw) the spectrum
    updateSpectrum();
}


//-----------------------------------------------------------------------------
//                           Update the spectrum
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Function for updating the red curve showing the spectrum.
///
/// This function actually draws the spectrum. It puts graphic items which
/// are defined by different roles (global,chart,peak). First the old elements
/// are removed (one chart, many peaks). The data used for plotting is held by
/// the shared pointers mKey and mPolygon. Then the peaks are placed and finally
/// the red line is plotted as a polygon.
////////////////////////////////////////////////////////////////////////////////

void FourierSpectrumGraphDrawer::updateSpectrum()
{
    // delete old peaks and charts
    // ==========================================================================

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

    // lambda function mapping the frequency to an x-coordinate in:
    const double a = (mKeyNumberOfA4 + 0.5) / mNumberOfKeys;
    const double b = 12.0 / mNumberOfKeys / MathTools::LOG2;
    auto xposition = [a, b, this](double f) { return a + b * log(f / mConcertPitch); };

    const double exponent = 0.3; // magnify low power spectral lines nonlinearly

    // CASE 1: Live spectrum during recording (if mPolygon exists)
    if (mPolygon)
    {
        if (mCurrentOperationMode == MODE_RECORDING && mKey)
        {
            Key::PeakListType peaks = mKey->getPeaks();
            for (auto p : peaks)
            {
                double x = xposition(p.first);
                auto pos1 = mPolygon->begin();
                while (pos1 != mPolygon->end() && pos1->first < p.first * 0.995) pos1++;
                auto pos2 = pos1;
                while (pos2 != mPolygon->end() && pos2->first < p.first * 1.005) pos2++;
                auto comp = [](const std::pair<double, double> &a, const std::pair<double, double> &b)
                    { return a.second < b.second; };
                auto maxelem = std::max_element(pos1, pos2, comp);
                if (maxelem != mPolygon->end())
                {
                    double y = 1.0 - 0.95 * pow(maxelem->second, exponent);
                    const double dx = 0.003;
                    const double dy = 0.02;
                    item = mGraphics->drawFilledRect(x - dx / 2, y - dy / 2, dx, dy,
                                                     GraphicsViewAdapter::PEN_THIN_TRANSPARENT,
                                                     GraphicsViewAdapter::FILL_BLUE);
                    if (item) item->setItemRole(ROLE_PEAK);
                }
            }
        }

        std::vector<GraphicsViewAdapter::Point> points;
        for (auto &p : *mPolygon)
        {
            double x = xposition(p.first);
            if (x >= 0 && x <= 1) points.push_back({x, 1.0 - 0.95 * pow(p.second, exponent)});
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

        // Same colors as in the tuning curve: recorded blue, computed dark green
        const auto curvePen = hasTarget ? GraphicsViewAdapter::PEN_THIN_DARK_GREEN
                                        : GraphicsViewAdapter::PEN_THIN_BLUE;
        const auto peakFill = hasTarget ? GraphicsViewAdapter::FILL_DARK_GREEN
                                        : GraphicsViewAdapter::FILL_BLUE;

        // Find the maximum of the spectrum for a proper normalization
        double maxVal = *std::max_element(spec.begin(), spec.end());
        if (maxVal <= 0.0) return;

        // 1. Original recorded spectrum as blue reference curve (if the target curve differs)
        if (hasTarget && std::abs(fTarget - fRec) > 0.01)
        {
            std::vector<GraphicsViewAdapter::Point> origPoints;
            origPoints.reserve(spec.size() / 4 + 1);
            for (int i = 0; i < static_cast<int>(spec.size()); i += 4)
            {
                double fOrig = Key::IndexToFrequency(i);
                double x = xposition(fOrig);
                if (x >= 0.0 && x <= 1.0)
                {
                    double norm = spec[i] / maxVal;
                    origPoints.push_back({x, 1.0 - 0.95 * pow(norm, exponent)});
                }
            }
            GraphicsItem *origItem = mGraphics->drawChart(origPoints, GraphicsViewAdapter::PEN_THIN_BLUE);
            if (origItem)
            {
                origItem->setItemRole(ROLE_CHART);
                origItem->setZOrder(-0.5);
            }
        }

        // 2. Draw the shifted peaks of the partials as markers
        for (const auto &p : mSelectedKey->getPeaks())
        {
            double fShifted = p.first * shiftRatio;
            double x = xposition(fShifted);
            if (x >= 0.0 && x <= 1.0)
            {
                int idx = Key::FrequencyToIndex(p.first);
                double amp = (idx >= 0 && idx < static_cast<int>(spec.size())) ? (spec[idx] / maxVal) : 0.0;
                if (amp > 0.0)
                {
                    double y = 1.0 - 0.95 * pow(amp, exponent);
                    const double dx = 0.003;
                    const double dy = 0.02;
                    item = mGraphics->drawFilledRect(x - dx / 2, y - dy / 2, dx, dy,
                                                     GraphicsViewAdapter::PEN_THIN_TRANSPARENT,
                                                     peakFill);
                    if (item) item->setItemRole(ROLE_PEAK);
                }
            }
        }

        // Draw the logarithmically binned target spectrum as a curve (step size 4 cents for smooth performance on mobile devices)
        std::vector<GraphicsViewAdapter::Point> points;
        points.reserve(spec.size() / 4 + 1);
        for (int i = 0; i < static_cast<int>(spec.size()); i += 4)
        {
            double fShifted = Key::IndexToFrequency(i) * shiftRatio;
            double x = xposition(fShifted);
            if (x >= 0.0 && x <= 1.0)
            {
                double norm = spec[i] / maxVal;
                points.push_back({x, 1.0 - 0.95 * pow(norm, exponent)});
            }
        }
        item = mGraphics->drawChart(points, curvePen);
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
        mConcertPitch = mpf->getPiano().getConcertPitch();
        mNumberOfKeys = mpf->getPiano().getKeyboard().getNumberOfKeys();
        mKeyNumberOfA4 = mpf->getPiano().getKeyboard().getKeyNumberOfA4();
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
        if (requestRedraw(true)) updateSpectrum();
        break;
    }
    default:
        break;
    }
}

