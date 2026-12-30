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
//                            Tuning indicator
//=============================================================================

#include "tuningindicatordrawer.h"

#include "../messages/messagenewfftcalculated.h"
#include "../messages/messagekeyselectionchanged.h"
#include "../messages/messagepreliminarykey.h"
#include "../messages/messagemodechanged.h"
#include "../messages/messageprojectfile.h"
#include "../messages/messagetuningdeviation.h"
#include "../messages/messagestroboscope.h"
#include "../math/mathtools.h"

TuningIndicatorDrawer::TuningIndicatorDrawer(GraphicsViewAdapter *graphics,
                                             DisplayType type) :
    DrawerBase(graphics),
    mType(type),
    mPiano(nullptr),
    mNumberOfKeys(0),
    mSelectedKey(-1),
    mRecognizedKey(-1),
    mOperationMode(MODE_COUNT),
    mDataVector()
{
}


//-----------------------------------------------------------------------------
//                            Message listener
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Message listener
///
/// The message listener handles the incoming messages and takes the
/// corresponding action.
/// \param m : Pointer to the incoming message
///////////////////////////////////////////////////////////////////////////////

void TuningIndicatorDrawer::handleMessage(MessagePtr m)
{
    switch (m->getType())
    {
    case Message::MSG_MODE_CHANGED:
        {
            // Copy the operation mode and redraw when switched to tuning
            auto mmc(std::static_pointer_cast<MessageModeChanged>(m));
            mOperationMode = mmc->getMode();
            mFrequencyDetectionResult.reset();  // the last measurement is outdated
            if (mOperationMode == MODE_TUNING) redraw(true);
            break;
        }
    case Message::MSG_PRELIMINARY_KEY:
        {
            // Store the recognized key and redraw in tuning mode
            if (mOperationMode==MODE_TUNING)
            {
                auto message(std::static_pointer_cast<MessagePreliminaryKey>(m));
                mRecognizedKey = message->getKeyNumber();
                redraw(true);
            }
            else mRecognizedKey=-1;
            break;
        }
    case Message::MSG_KEY_SELECTION_CHANGED:
        {
            // Store the selcted key and redraw in tuning mode
            auto mksc(std::static_pointer_cast<MessageKeySelectionChanged>(m));
            // The last measurement belongs to the previous key
            const bool newKey = (mSelectedKey != mksc->getKeyNumber());
            if (newKey) mFrequencyDetectionResult.reset();
            mSelectedKey = mksc->getKeyNumber();
            if (mOperationMode == MODE_TUNING) redraw(newKey);
            break;
        }
    case Message::MSG_PROJECT_FILE:
        {
            auto mpf(std::static_pointer_cast<MessageProjectFile>(m));
            mPiano = &mpf->getPiano();
            mNumberOfKeys = mPiano->getKeyboard().getNumberOfKeys();
            mSelectedKey = std::min<int>(mSelectedKey, mNumberOfKeys); // ??
            if (mOperationMode == MODE_TUNING) redraw(true);
            break;
        }
    case Message::MSG_TUNING_DEVIATION:
        {
            auto mtd(std::static_pointer_cast<MessageTuningDeviation>(m));
            mFrequencyDetectionResult = mtd->getResult();
            redraw();
            break;
        }
    case Message::MSG_STROBOSCOPE_EVENT:
        {
            if (mOperationMode == MODE_TUNING and mType == DISPLAY_STROBOSCOPE)
            {
                auto mmc(std::static_pointer_cast<MessageStroboscope>(m));
                mDataVector = mmc->getData();
                draw();
            }
            break;
        }
    case Message::MSG_OPTIONS_CHANGED:
        {
            redraw();
            break;
        }
    default:
        {
            break;
        }
    }
}


//-----------------------------------------------------------------------------
//                                  Reset
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Clear the shared pointer to the FFT
///////////////////////////////////////////////////////////////////////////////

void TuningIndicatorDrawer::clear()
{
    mFFTData.reset();
    DrawerBase::clear();
}


//-----------------------------------------------------------------------------
//                             Drawing function
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Main drawing function
///
/// This is the main drawing function for the tuning indicator. In the
/// stroboscopic display the complex phases of the partials are simply fowarded
/// to the function drawStroboscope of the GraphicsViewAdapter. This means
/// that the drawing of the stroboscope is done by the implementation for
/// the sake of fast response. In the spectral display the drawing is carried
/// out by the present function.
///////////////////////////////////////////////////////////////////////////////


void TuningIndicatorDrawer::draw()
{
    //-- For the stroboscope forward the data to the GraphicsViewAdapter -----

    if (mType == DISPLAY_STROBOSCOPE)
    {
        mGraphics->drawStroboscope(mDataVector);
        return;
    }

    //--------------------- Handle the spectral display -----------------------

    // Section of the tuning deviation curve to be shown, in cents. The curve
    // itself covers 200 cents with one value per cent.
    const int range = 100;
    auto position = [range] (double cents) { return 0.5 + cents / range; };

    // Overpull in cents, zero if it is negligible or not known yet
    double overpull = 0;
    if (mFrequencyDetectionResult) overpull = mFrequencyDetectionResult->overpullInCents;
    if (std::abs(overpull)<=0.2 or std::abs(overpull)>=range/2-5) overpull = 0;

    // The tolerance of +/- 5 cents is the same as for the color of the readout.
    // Like the readout it refers to the target including the overpull.
    mGraphics->drawFilledRect(position(overpull-5), 0, 10.0/range, 0.8,
                              GraphicsViewAdapter::PEN_THIN_TRANSPARENT,
                              GraphicsViewAdapter::FILL_LIGHT_GREEN);

    //---------------------- Draw the scale in cents --------------------------

    for (int cents=-range/2+10; cents<range/2; cents+=10)
    {
        const double x = position(cents);
        if (cents != 0) mGraphics->drawLine(x, 0, x, 0.8, GraphicsViewAdapter::PEN_THIN_VERY_LIGHT_GRAY);
        if (cents % 20 == 0)
        {
            const std::string sign = (cents > 0 ? "+" : "");
            mGraphics->drawText(x, 0.9, sign + std::to_string(cents),
                                GraphicsViewAdapter::PEN_THIN_BLACK,
                                GraphicsViewAdapter::TEXT_CENTERED);
        }
    }
    mGraphics->drawLine(0.5, 0, 0.5, 0.8, GraphicsViewAdapter::PEN_MEDIUM_DARK_GREEN);
    mGraphics->drawLine(0,   0.8, 1, 0.8, GraphicsViewAdapter::PEN_THIN_DARK_GRAY);

    int keynumber = (mSelectedKey >= 0 ? mSelectedKey : mRecognizedKey);
    if (keynumber<0) return;

    if (not mFrequencyDetectionResult) {return;} // we need data
    if (not mPiano) {return;}                    // and a piano

    //---------------------- Draw tuning deviation curve -----------------

    const auto &curve = mFrequencyDetectionResult->tuningDeviationCurve;
    const int size = static_cast<int>(curve.size());
    if (size > 0)
    {
        const double max = *std::max_element(curve.begin(), curve.end());

        // Index of the value which belongs to the target frequency
        const int targetIndex = size / 2 +
                MathTools::roundToInteger(mFrequencyDetectionResult->positionOfMaximum) -
                mFrequencyDetectionResult->deviationInCents;

        std::vector<GraphicsViewAdapter::Point> points;
        for (int cents = -range/2; cents <= range/2; ++cents)
        {
            // The target may be far away from the center of the curve, so that
            // the curve does not necessarily cover the whole section.
            const int i = targetIndex + cents;
            if (i < 0 or i >= size) continue;
            double y = (max > 0 ? curve[i] / max : 0);
            y *= y;
            points.push_back({position(cents), 0.8 - 0.77 * y});
        }
        mGraphics->drawChart(points, GraphicsViewAdapter::PEN_MEDIUM_RED);
    }

    //---------------------- Draw overpull marker ------------------------

    if (overpull != 0)
    {
        const double x = position(overpull);
        mGraphics->drawLine(x,0,x,0.8,GraphicsViewAdapter::PEN_MEDIUM_MAGENTA);
    }
}
