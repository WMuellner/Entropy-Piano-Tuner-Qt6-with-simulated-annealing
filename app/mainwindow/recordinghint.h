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

#ifndef RECORDINGHINT_H
#define RECORDINGHINT_H

#include <QLabel>

///////////////////////////////////////////////////////////////////////////////
/// \brief Message telling the user that a recording was not saved.
///
/// While recording, the user sits at the piano and does not notice a small
/// text in the status bar. A dialog would have to be closed each time.
/// Therefore the message is shown in large red letters above the keyboard. It
/// lies on top of another widget (the anchor), at its lower edge in the
/// center, so that the layout does not jump. A click or tap hides it.
///////////////////////////////////////////////////////////////////////////////
class RecordingHint : public QLabel
{
public:
    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Constructor. The message is hidden at first.
    /// \param anchor : Widget at whose lower edge the message is shown.
    ///////////////////////////////////////////////////////////////////////////////
    explicit RecordingHint(QWidget *anchor);

    ///////////////////////////////////////////////////////////////////////////////
    /// \brief Show a message until it is hidden or replaced.
    /// \param text : What happened (large).
    /// \param advice : What to do next (smaller, may be empty).
    ///////////////////////////////////////////////////////////////////////////////
    void showHint(const QString &text, const QString &advice = QString());

protected:
    /// Follow the size and position of the anchor.
    bool eventFilter(QObject *object, QEvent *event) override;

    /// Hide the message.
    void mousePressEvent(QMouseEvent *event) override;

private:
    /// Adjust the size to the text and move to the lower edge of the anchor.
    void updatePosition();

    QWidget *mAnchor;       ///< Widget at whose lower edge the message is shown
};

#endif // RECORDINGHINT_H
