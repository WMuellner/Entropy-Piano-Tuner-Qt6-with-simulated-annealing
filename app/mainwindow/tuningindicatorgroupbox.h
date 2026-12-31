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

#ifndef TUNINGINDICATORGROUPBOX_H
#define TUNINGINDICATORGROUPBOX_H

#include <QWidget>

#include "prerequisites.h"

#include "drawers/tuningindicatorview.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Large panel which is shown during tuning
///
/// The panel takes the place of the spectrum. At the left it shows the key and
/// its deviation in large letters, at the right the spectral display and the
/// stroboscope below each other. The stroboscope can be hidden.
///////////////////////////////////////////////////////////////////////////////

class TuningIndicatorGroupBox : public QWidget
{
    Q_OBJECT

public:
    TuningIndicatorGroupBox(QWidget *parent);

    void setSpectrumVisible(bool visible);      ///< Show or hide the spectral display
    void setStroboscopeVisible(bool visible);   ///< Show or hide the stroboscope

signals:
    void clicked();     ///< One of the displays was clicked or touched

private:
    TuningIndicatorView *mSpectralView;         ///< Peak with a scale in cents
    TuningIndicatorView *mStroboscopeView;      ///< Drifting rainbows
};

#endif // TUNINGINDICATORGROUPBOX_H
