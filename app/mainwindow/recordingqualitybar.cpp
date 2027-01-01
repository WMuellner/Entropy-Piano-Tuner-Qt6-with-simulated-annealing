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

#include "recordingqualitybar.h"
#include <QStyleFactory>
#include <QStylePainter>
#include <QStyleOptionFocusRect>
#include "../core/messages/messagefinalkey.h"
#include "../core/messages/messagekeyselectionchanged.h"

//-----------------------------------------------------------------------------
//                               Constructor
//-----------------------------------------------------------------------------

RecordingQualityBar::RecordingQualityBar(QWidget *parent) :
    QProgressBar(parent) {

    setFormat(tr("Quality"));
    setWhatsThis(tr("This bar shows how clearly the recorded key stands out from the noise. Green: enough partials are clearly louder than the noise. Yellow: usable, but fewer partials than desirable, or a disturbing noise was recorded as well. Red: hardly any clear partials, please record the key again."));
    setTextVisible(false);

    setRange(0, 3);

    setStyle(QStyleFactory::create("fusion"));

    setOrientation(Qt::Vertical);
    setTextDirection(BottomToTop);

    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::MinimumExpanding);
    updateRating(RecordingRating());
}


//-----------------------------------------------------------------------------
//                   Functions suggesting the minimal sizes
//-----------------------------------------------------------------------------

QSize RecordingQualityBar::minimumSizeHint() const {
    QFontMetrics fm(fontMetrics());
    QRect br(fm.boundingRect(text()));
    return QSize(QProgressBar::minimumSizeHint().width(), br.width());
}

QSize RecordingQualityBar::sizeHint() const {
    QFontMetrics fm(fontMetrics());
    QRect br(fm.boundingRect(text()));
    return QSize(QProgressBar::sizeHint().width(), br.width() + 10);
}


//-----------------------------------------------------------------------------
//                      Update the quality measure bar
//-----------------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////////////
/// \brief RecordingQualityBar::updateRating
///
/// Update the quality measure bar. The level determines the color and how far
/// the bar is filled, so that it can also be read without seeing the colors.
/// The numbers are shown in the tooltip.
///
/// \param rating : Rating of the selected key
///////////////////////////////////////////////////////////////////////////////

void RecordingQualityBar::updateRating(const RecordingRating &rating) {
    QColor color;
    QString text;
    bool advice = false;
    switch (rating.getLevel()) {
    case RecordingRating::Level::NONE:
        setValue(0);
        break;
    case RecordingRating::Level::POOR:
        setValue(1);
        color = QColor(220, 0, 0);
        text = tr("Poor recording");
        advice = true;
        break;
    case RecordingRating::Level::FAIR:
        setValue(2);
        color = QColor(240, 190, 0);
        text = tr("Usable recording");
        advice = true;
        break;
    case RecordingRating::Level::GOOD:
        setValue(3);
        color = QColor(0, 180, 0);
        text = tr("Good recording");
        break;
    }

    if (!text.isEmpty()) {
        text += "\n" + tr("Partials clearly above the noise: %1 (good from %2)")
                .arg(rating.getClearPartials()).arg(rating.getRequiredPartials());
    }
    if (rating.isDisturbed()) {
        text += "\n" + tr("Disturbing noise: only %1 % of the sound belongs to the key. Please record it again.")
                .arg(qRound(100*rating.getPartialShare()));
    } else if (advice) {
        text += "\n" + tr("Play the key louder, move the microphone closer to the strings or reduce the noise in the room.");
    }
    setToolTip(text);

    if (color.isValid()) {
        QPalette p = this->palette();
        p.setColor(QPalette::Highlight, color);
        this->setPalette(p);
    }

    emit pitchDistanceChanged(rating.getPitchDistance(), rating.isPitchDistanceReliable());
}


//-----------------------------------------------------------------------------
//                             Message handler
//-----------------------------------------------------------------------------

void RecordingQualityBar::handleMessage(MessagePtr m) {
    switch (m->getType())
    {
    case Message::MSG_FINAL_KEY:
    {
        auto message(std::static_pointer_cast<MessageFinalKey>(m));
        // While tuning, this message is also sent for other keys
        if (message->getKeyNumber() == mSelectedKey) {
            updateRating(RecordingRating(*message->getFinalKey()));
        }
        break;
    }
    case Message::MSG_KEY_SELECTION_CHANGED: {
        auto message(std::static_pointer_cast<MessageKeySelectionChanged>(m));
        const Key *key = message->getKey();
        mSelectedKey = message->getKeyNumber();
        updateRating(key ? RecordingRating(*key) : RecordingRating());
        break;
    }
    case Message::MSG_RECORDING_STARTED:
        updateRating(RecordingRating());
        break;
    default:
        break;
    }
}


//-----------------------------------------------------------------------------
//                          Paint the quality bar
//-----------------------------------------------------------------------------

void RecordingQualityBar::paintEvent(QPaintEvent * event) {
    QProgressBar::paintEvent(event);

    QPainter painter(this);

    const QRect cr(contentsRect());

    painter.save();
    painter.translate(contentsRect().center());
    if (orientation() == Qt::Vertical) {
        painter.rotate(-90);
        painter.drawText(QRect(-cr.height() / 2, -cr.width() / 2, cr.height(), cr.width()), Qt::AlignHCenter | Qt::AlignVCenter, text());
    } else {
        painter.drawText(QRect(-cr.width() / 2, -cr.height() / 2, cr.width(), cr.height()), Qt::AlignCenter, text());
    }
    painter.restore();
}
