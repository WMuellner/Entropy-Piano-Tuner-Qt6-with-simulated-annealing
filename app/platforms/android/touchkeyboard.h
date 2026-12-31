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
//               Enlarged part of the keyboard for small screens
//=============================================================================

#ifndef TOUCHKEYBOARD_H
#define TOUCHKEYBOARD_H

#include <QWidget>

#include "core/messages/messagelistener.h"

class KeyboardGraphicsView;

///////////////////////////////////////////////////////////////////////////////
/// \brief Enlarged part of the keyboard with the names of the keys
///
/// On a phone the keys of the complete keyboard are too small for a finger.
/// Tapping on the keyboard opens this panel, which covers the graphs. It shows
/// about ten white keys and can be moved with the finger. The keys react in the
/// same way as in the KeyboardGraphicsView: The first tap selects a key, the
/// second one forces it, the third one removes the selection.
///////////////////////////////////////////////////////////////////////////////
class TouchKeyboard : public QWidget, public MessageListener
{
public:
    /// \param keyboardView : The complete keyboard, which holds the selection
    /// \param parent : The widget to be covered
    TouchKeyboard(KeyboardGraphicsView *keyboardView, QWidget *parent);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void handleMessage(MessagePtr m) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    /// Show the panel with the given key in the center
    void open(int key);
    void updateGeometryToParent();

    int numberOfKeys() const;
    double whiteKeyWidth() const;
    /// Position of a key, relative to the left end of the keyboard
    QRectF keyRect(int key) const;
    /// Key at a position of the panel, or -1
    int keyAt(const QPointF &position) const;
    /// Move the visible part, but not beyond the ends of the keyboard
    void setOffset(double offset);
    void centerOnKey(int key);

    QRectF keyArea() const;
    QRectF closeButtonRect() const;
    void tapKey(int key);

    KeyboardGraphicsView *mKeyboardView;
    double mOffset = 0;         ///< Left end of the visible part
    double mPressedOffset = 0;  ///< Offset at the begin of a touch
    QPointF mPressedPosition;   ///< Position at the begin of a touch
    bool mMoving = false;       ///< The finger moves the keyboard
};

#endif // TOUCHKEYBOARD_H
