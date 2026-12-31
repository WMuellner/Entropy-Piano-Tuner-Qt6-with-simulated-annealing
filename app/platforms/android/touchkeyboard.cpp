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

#include "touchkeyboard.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyleHints>

#include <algorithm>
#include <cmath>

#include "keyboard/keyboardgraphicsview.h"

using piano::KC_WHITE;
using piano::STATE_FORCED;
using piano::STATE_NORMAL;

namespace {

const double VISIBLE_WHITE_KEYS = 10;
const double BLACK_KEY_WIDTH = 0.66;        ///< relative to a white key
const double BLACK_KEY_HEIGHT = 0.55;       ///< relative to a white key

}   // namespace

TouchKeyboard::TouchKeyboard(KeyboardGraphicsView *keyboardView, QWidget *parent)
    : QWidget(parent), mKeyboardView(keyboardView)
{
    hide();
    setFocusPolicy(Qt::StrongFocus);
    parent->installEventFilter(this);
    mKeyboardView->viewport()->installEventFilter(this);
}

bool TouchKeyboard::eventFilter(QObject *object, QEvent *event)
{
    if (object == parentWidget())
    {
        if (event->type() == QEvent::Resize) updateGeometryToParent();
        return false;
    }

    // The small keyboard does not select keys, it only opens this panel
    switch (event->type())
    {
    case QEvent::MouseButtonRelease:
    {
        const QPoint position = static_cast<QMouseEvent*>(event)->position().toPoint();
        if (numberOfKeys() > 0 && mKeyboardView->viewport()->rect().contains(position))
        {
            const double x = mKeyboardView->mapToScene(position).x();
            open(static_cast<int>(std::floor(x / KeyboardGraphicsView::KEY_WIDTH)));
        }
        return true;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseMove:
    case QEvent::MouseButtonDblClick:
        return true;
    default:
        return false;
    }
}

void TouchKeyboard::handleMessage(MessagePtr m)
{
    // The view of the complete keyboard may get the message later than this
    // panel. Painting is done after both have received it.
    if (m->getType() == Message::MSG_KEY_SELECTION_CHANGED && isVisible() && !mMoving)
    {
        QMetaObject::invokeMethod(this, [this] {
            const int key = mKeyboardView->getSelectedKeyIndex();
            if (key < 0 || key >= numberOfKeys()) return;
            const QRectF rect = keyRect(key);
            if (rect.left() < mOffset || rect.right() > mOffset + keyArea().width())
                centerOnKey(key);
        }, Qt::QueuedConnection);
    }

    // Only messages which can change the appearance of the keys. Progress messages
    // arrive very often during a calculation.
    switch (m->getType())
    {
    case Message::MSG_KEY_SELECTION_CHANGED:
    case Message::MSG_PRELIMINARY_KEY:
    case Message::MSG_KEY_DATA_CHANGED:
    case Message::MSG_PROJECT_FILE:
    case Message::MSG_CLEAR_RECORDING:
    case Message::MSG_SIGNAL_ANALYSIS:
        update();
        break;
    default:
        break;
    }
}

void TouchKeyboard::open(int key)
{
    updateGeometryToParent();
    centerOnKey(std::clamp(key, 0, numberOfKeys() - 1));
    show();
    raise();
    setFocus();
}

void TouchKeyboard::updateGeometryToParent()
{
    // The upper part with the name and the frequency of the key remains visible
    const QRect area = parentWidget()->rect();
    const int top = area.height() * 2 / 5;
    setGeometry(0, top, area.width(), area.height() - top);
    setOffset(mOffset);
}

int TouchKeyboard::numberOfKeys() const
{
    const Keyboard *keyboard = mKeyboardView->getKeyboard();
    return keyboard ? keyboard->getNumberOfKeys() : 0;
}

double TouchKeyboard::whiteKeyWidth() const
{
    return keyArea().width() / VISIBLE_WHITE_KEYS;
}

QRectF TouchKeyboard::keyRect(int key) const
{
    const Keyboard *keyboard = mKeyboardView->getKeyboard();
    int whiteKeys = 0;
    for (int i = 0; i < key; ++i) if (keyboard->getKeyColor(i) == KC_WHITE) ++whiteKeys;

    const double width = whiteKeyWidth(), height = keyArea().height();
    if (keyboard->getKeyColor(key) == KC_WHITE)
        return QRectF(whiteKeys * width, 0, width, height);
    return QRectF((whiteKeys - BLACK_KEY_WIDTH / 2) * width, 0,
                  BLACK_KEY_WIDTH * width, BLACK_KEY_HEIGHT * height);
}

int TouchKeyboard::keyAt(const QPointF &position) const
{
    if (!keyArea().contains(position)) return -1;
    const QPointF p = position - keyArea().topLeft() + QPointF(mOffset, 0);
    int result = -1;
    for (int key = 0; key < numberOfKeys(); ++key)
    {
        if (!keyRect(key).contains(p)) continue;
        result = key;
        // black keys lie above the white ones
        if (mKeyboardView->getKeyboard()->getKeyColor(key) != KC_WHITE) break;
    }
    return result;
}

void TouchKeyboard::setOffset(double offset)
{
    if (numberOfKeys() == 0) return;
    const QRectF last = keyRect(numberOfKeys() - 1);
    mOffset = std::clamp(offset, 0.0, std::max(0.0, last.right() - keyArea().width()));
    update();
}

void TouchKeyboard::centerOnKey(int key)
{
    setOffset(keyRect(key).center().x() - keyArea().width() / 2);
}

QRectF TouchKeyboard::keyArea() const
{
    return QRectF(rect()).adjusted(4, 4, -closeButtonRect().width() - 8, -4);
}

QRectF TouchKeyboard::closeButtonRect() const
{
    const double size = 48;     // usual size of a button for a finger
    return QRectF(width() - size - 4, 4, size, size);
}

void TouchKeyboard::tapKey(int key)
{
    if (key != mKeyboardView->getSelectedKeyIndex())
        mKeyboardView->selectKey(key, STATE_NORMAL);
    else if (mKeyboardView->getSelectedKeyState() == STATE_FORCED)
        mKeyboardView->selectKey(KeyboardGraphicsView::NO_KEY, STATE_NORMAL);
    else
        mKeyboardView->selectKey(key, STATE_FORCED);
    update();
}

void TouchKeyboard::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Back || event->key() == Qt::Key_Escape) hide();
    else QWidget::keyPressEvent(event);
}

void TouchKeyboard::mousePressEvent(QMouseEvent *event)
{
    mPressedPosition = event->position();
    mPressedOffset = mOffset;
    mMoving = false;
}

void TouchKeyboard::mouseMoveEvent(QMouseEvent *event)
{
    const double distance = event->position().x() - mPressedPosition.x();
    if (std::abs(distance) > QGuiApplication::styleHints()->startDragDistance()) mMoving = true;
    if (mMoving) setOffset(mPressedOffset - distance);
}

void TouchKeyboard::mouseReleaseEvent(QMouseEvent *event)
{
    if (mMoving)
    {
        mMoving = false;
        return;
    }
    if (closeButtonRect().contains(event->position()))
    {
        hide();
        return;
    }
    const int key = keyAt(event->position());
    if (key >= 0) tapKey(key);
}

void TouchKeyboard::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.fillRect(rect(), palette().window());

    // button for closing the panel
    const QRectF cross = closeButtonRect().adjusted(15, 15, -15, -15);
    painter.setPen(QPen(Qt::black, 3));
    painter.drawLine(cross.topLeft(), cross.bottomRight());
    painter.drawLine(cross.bottomLeft(), cross.topRight());

    const Keyboard *keyboard = mKeyboardView->getKeyboard();
    if (!keyboard) return;

    painter.setClipRect(keyArea());
    painter.translate(keyArea().topLeft() - QPointF(mOffset, 0));

    static const QPixmap recorded(":/media/images/status_checked.png");
    static const QPixmap notRecorded(":/media/images/status_unchecked.png");
    const int selected = mKeyboardView->getSelectedKeyIndex();
    const int preliminary = mKeyboardView->getPreliminaryKey();

    for (bool white : {true, false})
    {
        for (int i = 0; i < numberOfKeys(); ++i)
        {
            if ((keyboard->getKeyColor(i) == KC_WHITE) != white) continue;
            const QRectF r = keyRect(i);
            if (r.right() < mOffset || r.left() > mOffset + keyArea().width()) continue;

            // same colors as in the complete keyboard
            QColor color = white ? Qt::white : Qt::black;
            if (i == selected && i == preliminary)
            {
                color = KeyboardGraphicsView::KEY_PRELIMINARY_AND_SELECTED_COLOR;
            }
            else if (i == preliminary)
            {
                color = KeyboardGraphicsView::KEY_PRELIMINARY_COLOR;
            }
            else if (i == selected)
            {
                color = keyboard->at(i).isRecorded()
                        ? KeyboardGraphicsView::KEY_SELECTED_RECORDED_COLOR
                        : KeyboardGraphicsView::KEY_SELECTED_UNRECORDED_COLOR;
                if (mKeyboardView->getSelectedKeyState() == STATE_FORCED) color = color.darker();
            }

            painter.setPen(QPen(Qt::black, 1));
            painter.setBrush(color);
            painter.drawRoundedRect(r, 4, 4);

            const double size = r.width() * (white ? 0.3 : 0.45);
            const QRectF marker(r.center().x() - size / 2, r.bottom() - size - 4, size, size);
            const QPixmap &pixmap = keyboard->at(i).isRecorded() ? recorded : notRecorded;
            painter.drawPixmap(marker, pixmap, QRectF(pixmap.rect()));

            // Name of the key above the marker, readable on every color
            const QString name = QString::fromStdString(keyboard->getNoteName(i));
            QFont font = painter.font();
            font.setBold(true);
            font.setPixelSize(std::max(8, static_cast<int>(r.width() * (white ? 0.36 : 0.38))));
            painter.setFont(font);
            painter.setPen(qGray(color.rgb()) > 110 ? Qt::black : Qt::white);
            painter.drawText(QRectF(r.left(), marker.top() - 1.4 * font.pixelSize(),
                                    r.width(), 1.4 * font.pixelSize()), Qt::AlignCenter, name);
        }
    }
}
