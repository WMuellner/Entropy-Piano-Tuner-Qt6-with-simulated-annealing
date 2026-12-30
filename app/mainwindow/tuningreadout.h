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
//             Key and deviation in large letters during tuning
//=============================================================================

#ifndef TUNINGREADOUT_H
#define TUNINGREADOUT_H

#include <QWidget>

#include "prerequisites.h"

#include "core/messages/messagelistener.h"
#include "core/piano/piano.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Large readout of the key and its deviation from the target
///
/// The readout can be read from the distance while working at the piano. It
/// shows the name of the key, an arrow telling whether the string has to be
/// raised or lowered, and the deviation in cents and in Hz. The deviation
/// refers to the frequency the string has to be tuned to now, i.e., including
/// the overpull (magenta line).
///////////////////////////////////////////////////////////////////////////////

class TuningReadout : public QWidget, public MessageListener
{
    Q_OBJECT

public:
    explicit TuningReadout(QWidget *parent);

protected:
    void paintEvent(QPaintEvent *event) override;
    QSize minimumSizeHint() const override;
    void handleMessage(MessagePtr m) override;

private:
    void clearDeviation();          ///< Forget the last measurement

    const Piano *mPiano;            ///< Pointer to the piano
    int mKeyNumber;                 ///< Number of the selected key, -1 if none
    bool mHasDeviation;             ///< True if there is a valid measurement
    double mDeviationInCents;       ///< Deviation from the target in cents
    double mDeviationInHz;          ///< Deviation from the target in Hz
};

#endif // TUNINGREADOUT_H
