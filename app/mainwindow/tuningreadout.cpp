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

#include "tuningreadout.h"

#include <QPainter>
#include <QPolygonF>

#include <algorithm>
#include <cmath>

#include "core/messages/messagekeyselectionchanged.h"
#include "core/messages/messageprojectfile.h"
#include "core/messages/messagetuningdeviation.h"

namespace {

/// Draw a text as large as possible in the given rectangle
void drawFittedText(QPainter &painter, const QRectF &rect, const QString &text,
                    const QString &widestText, bool bold)
{
    QFont font = painter.font();
    font.setBold(bold);
    font.setPixelSize(std::max(1, static_cast<int>(rect.height() * 0.8)));
    // The size depends on the widest possible text, so that it does not
    // change with every measurement.
    const double width = std::max(QFontMetricsF(font).horizontalAdvance(widestText),
                                  QFontMetricsF(font).horizontalAdvance(text));
    if (width > rect.width())
        font.setPixelSize(std::max(1, static_cast<int>(font.pixelSize() * rect.width() / width)));
    painter.setFont(font);
    painter.drawText(rect, Qt::AlignCenter, text);
}

/// Number with an explicit sign, using a real minus sign. No sign for zero.
QString signedNumber(double value, int decimals)
{
    const QString number = QString::number(std::fabs(value), 'f', decimals);
    if (number.toDouble() == 0) return number;
    return (value > 0 ? QString("+") : QString(QChar(0x2212))) + number;
}

}   // namespace

TuningReadout::TuningReadout(QWidget *parent)
    : QWidget(parent),
      mPiano(nullptr),
      mKeyNumber(-1),
      mHasDeviation(false),
      mDeviationInCents(0),
      mDeviationInHz(0)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    setWhatsThis(tr("Selected key and its deviation from the target in cents and Hz. The arrow shows whether the string has to be raised or lowered. The overpull is taken into account."));
}

QSize TuningReadout::minimumSizeHint() const
{
    return QSize(fontMetrics().horizontalAdvance("-000.00 Hz") * 5 / 4,
                 fontMetrics().height() * 6);
}

void TuningReadout::clearDeviation()
{
    mHasDeviation = false;
    update();
}

void TuningReadout::handleMessage(MessagePtr m)
{
    switch (m->getType())
    {
    case Message::MSG_PROJECT_FILE:
        mPiano = &std::static_pointer_cast<MessageProjectFile>(m)->getPiano();
        mKeyNumber = -1;
        clearDeviation();
        break;
    case Message::MSG_MODE_CHANGED:
        clearDeviation();
        break;
    case Message::MSG_KEY_SELECTION_CHANGED:
    {
        const int key = std::static_pointer_cast<MessageKeySelectionChanged>(m)->getKeyNumber();
        // Hitting the same key again does not invalidate the measurement
        if (key != mKeyNumber)
        {
            mKeyNumber = key;
            clearDeviation();
        }
        break;
    }
    case Message::MSG_TUNING_DEVIATION:
    {
        const auto result = std::static_pointer_cast<MessageTuningDeviation>(m)->getResult();
        if (!mPiano || !result || result->hasError() || mKeyNumber < 0 ||
                mKeyNumber >= mPiano->getKeyboard().getNumberOfKeys()) break;

        // The computed frequency always refers to A4 = 440 Hz
        const double target = mPiano->getKey(mKeyNumber).getComputedFrequency()
                * mPiano->getConcertPitch() / 440.0
                * std::pow(2.0, result->overpullInCents / 1200.0);
        if (target <= 0 || result->detectedFrequency <= 0) break;

        mDeviationInCents = 1200 * std::log2(result->detectedFrequency / target);
        mDeviationInHz = result->detectedFrequency - target;
        mHasDeviation = true;
        update();
        break;
    }
    default:
        break;
    }
}

void TuningReadout::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // White background like the displays at the right
    painter.fillRect(rect(), Qt::white);
    painter.setPen(Qt::lightGray);
    painter.drawRect(rect().adjusted(0, 0, -1, -1));

    const double w = width(), h = height(), margin = 0.06 * w;
    auto row = [&] (double top, double bottom)
        { return QRectF(margin, top * h, w - 2 * margin, (bottom - top) * h); };

    painter.setPen(Qt::black);
    const bool validKey = mPiano && mKeyNumber >= 0 &&
            mKeyNumber < mPiano->getKeyboard().getNumberOfKeys();
    const QString name = validKey ? QString::fromStdString(
            mPiano->getKeyboard().getNoteName(mKeyNumber)) : QString("-");
    drawFittedText(painter, row(0.02, 0.30), name, "A#0", false);
    if (!mHasDeviation) return;

    // same limits as the tolerance shown in the spectral display
    const double deviation = std::fabs(mDeviationInCents);
    const QColor color = deviation < 5 ? QColor(0, 140, 0) :
                         deviation < 10 ? QColor(215, 120, 0) : QColor(205, 30, 30);

    // The arrow shows in which direction the pitch has to be changed
    const QRectF symbol = row(0.31, 0.49);
    const double size = std::min(symbol.height(), symbol.width() / 2);
    const QPointF center = symbol.center();
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    if (std::lround(mDeviationInCents) == 0)
    {
        painter.drawEllipse(center, 0.4 * size, 0.4 * size);
    }
    else
    {
        const double tip = (mDeviationInCents < 0 ? -0.5 : 0.5) * size;
        painter.drawPolygon(QPolygonF() << center + QPointF(0, tip)
                            << center + QPointF(-0.8 * size, -tip)
                            << center + QPointF(0.8 * size, -tip));
    }

    painter.setPen(color);
    drawFittedText(painter, row(0.50, 0.74), signedNumber(mDeviationInCents, 0), "+000", true);
    painter.setPen(Qt::black);
    drawFittedText(painter, row(0.73, 0.84), tr("cent"), "+000.00 Hz", false);
    // Low strings need more digits: 1 cent of A0 is only 0.016 Hz
    const double frequency = std::fabs(mDeviationInHz) /
            std::max(1e-9, std::fabs(std::pow(2.0, mDeviationInCents / 1200.0) - 1));
    drawFittedText(painter, row(0.86, 0.98),
                   signedNumber(mDeviationInHz, frequency < 200 ? 2 : 1) + " Hz",
                   "+000.00 Hz", false);
}
