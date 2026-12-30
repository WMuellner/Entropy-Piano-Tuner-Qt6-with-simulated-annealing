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
//             Graphical Qt interface for the tuning indicator
//=============================================================================

#include "tuningindicatorview.h"

#include <QMouseEvent>

//-----------------------------------------------------------------------------
//                              Constructor
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Constructor to link AutoScaledToKeyboardGraphicsView with
///        the TuningIndicatorDrawer
/// \param parent : The parent widget.
/// \param type : Spectral or stroboscopic display.
///////////////////////////////////////////////////////////////////////////////

TuningIndicatorView::TuningIndicatorView(QWidget *parent, DisplayType type)
    : StroboscopicViewAdapterForQt (parent, this, QRect(0, 0, 200, 200)),
      TuningIndicatorDrawer(this, type)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    if (type == DISPLAY_SPECTRAL)
    {
        setWhatsThis(tr("This display shows how far the string is away from its target in cents. Bring the peak to the center for optimal tuning. If several strings are tuned at once, several peaks may appear. The magenta line marks the overpull. Touch this field to show or hide the stroboscope."));
    }
    else
    {
        setWhatsThis(tr("This is the stroboscope. Each stripe represents a partial. The string is in tune when the rainbows come to a halt. If they drift to the left the string is too low, if they drift to the right it is too high. If the string is far out of tune, the upper stripes may seem to move in the wrong direction. Touch this field to hide the stroboscope."));
    }
}


//-----------------------------------------------------------------------------
//                 A mouse click shows or hides the stroboscope
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Function called when the tuning indicator is clicked or touched.
///
/// The main window shows or hides the stroboscope upon this signal. This can
/// also be done by a button in the tool bar, by the space key and in the settings.
/// \param event : Mouse event that tells us which button has been pressed.
///////////////////////////////////////////////////////////////////////////////

void TuningIndicatorView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::NoButton)
    {
        emit clicked();
    }
}


//-----------------------------------------------------------------------------
//                A double click is treated like a second click
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief Function called when the tuning indicator is double-clicked.
///
/// For convenience this function acts like mousePressEvent
/// in the case of a double click. Otherwise, klicking twice would only
/// toggle once which is might me confusing.
/// \param event : Mouse event that tells us which button has been pressed.
///////////////////////////////////////////////////////////////////////////////

void TuningIndicatorView::mouseDoubleClickEvent (QMouseEvent * event)
{
    mousePressEvent(event);
}
