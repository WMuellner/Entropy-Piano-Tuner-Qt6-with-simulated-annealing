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
//                 Message for measuring the pitch of the piano
//=============================================================================

#ifndef MESSAGEPITCHMEASUREMENT_H
#define MESSAGEPITCHMEASUREMENT_H

#include "message.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Message for measuring the pitch of A4 on a piano far out of tune
///
/// The GUI sends REQUESTED (in the recording mode). The PianoManager then
/// selects A4 and the SignalAnalyzer uses the following keystrokes to find
/// the pitch. It answers with FINISHED or, if the sound could not be
/// evaluated, with FAILED. After FAILED it waits for the next keystroke, until
/// the GUI sends CANCELED.
///////////////////////////////////////////////////////////////////////////////

class EPT_EXTERN MessagePitchMeasurement : public Message
{
public:
    enum class Status
    {
        REQUESTED,      ///< The next keystroke is an A4 of unknown pitch
        CANCELED,       ///< The user has canceled the measurement
        FINISHED,       ///< The pitch has been measured, see getFrequency()
        FAILED,         ///< The keystroke could not be evaluated
    };

    MessagePitchMeasurement(Status status, double frequency = 0);
    ~MessagePitchMeasurement() {}

    Status getStatus() const {return mStatus;}
    double getFrequency() const {return mFrequency;}

private:
    Status mStatus;         ///< What happened
    double mFrequency;      ///< Measured frequency of A4 in Hz (only FINISHED)
};

#endif // MESSAGEPITCHMEASUREMENT_H
