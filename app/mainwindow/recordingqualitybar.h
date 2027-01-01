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
//                         Quality recording bar
//=============================================================================

#ifndef RECORDINGQUALITYBAR_H
#define RECORDINGQUALITYBAR_H

#include <QProgressBar>

#include "prerequisites.h"

#include "core/messages/messagelistener.h"
#include "core/analyzers/recordingrating.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Quality recording bar
///
/// In the Signal-Analyzer panel the tuner application shows a vertical
/// progress bar which indicates the quality of the recorded key. The bar has
/// three levels (green, yellow, red). They tell how many partials are clearly
/// louder than the noise and whether a disturbing noise was recorded as well,
/// see RecordingRating.
///////////////////////////////////////////////////////////////////////////////

class RecordingQualityBar : public QProgressBar, public MessageListener
{
    Q_OBJECT
public:
    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Default constructor
    /// \param parent : The parent widget.
    ///
    ///////////////////////////////////////////////////////////////////////////////
    RecordingQualityBar(QWidget *parent = nullptr);


    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Empty destructor.
    ///////////////////////////////////////////////////////////////////////////////
    ~RecordingQualityBar() {}

    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Hint for the minimal widget size.
    /// \return QSize hint.
    ///
    /// The minimum size is set by the minimum space the text requires.
    ///////////////////////////////////////////////////////////////////////////////
    virtual QSize minimumSizeHint() const override final;


    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Hint for the optimal widget size.
    /// \return QSize hint.
    ///
    /// The optimal size is the minimuimSizeHint() with a small padding.
    ///////////////////////////////////////////////////////////////////////////////
    virtual QSize sizeHint() const override final;

signals:
    ///////////////////////////////////////////////////////////////////////////////
    /// \brief The displayed key has changed.
    /// \param cents : Distance between the pitches of the strings in cents, or
    ///                zero if only a single pitch was found
    /// \param reliable : False if the distance is uncertain
    ///////////////////////////////////////////////////////////////////////////////
    void pitchDistanceChanged(double cents, bool reliable);

private:
    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Function to update the displayed rating.
    /// \param rating : The new rating to display
    ///
    ///////////////////////////////////////////////////////////////////////////////
    void updateRating (const RecordingRating &rating);

    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Message handling.
    /// \param m : The message.
    ///
    ///////////////////////////////////////////////////////////////////////////////
    virtual void handleMessage(MessagePtr m) override final;


    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Reimplemented paint function that will draw the vertical text.
    /// \param event : The QPaintEvent.
    ///
    ///////////////////////////////////////////////////////////////////////////////
    void paintEvent(QPaintEvent *event) override final;

private:
    int mSelectedKey = -1;      ///< Number of the selected key
};

#endif // RECORDINGQUALITYBAR_H
