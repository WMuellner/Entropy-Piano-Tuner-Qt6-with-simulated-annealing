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

#include "recordinghint.h"

#include <QEvent>
#include <QMouseEvent>

#include <algorithm>

RecordingHint::RecordingHint(QWidget *anchor)
    : QLabel(anchor->parentWidget()),
      mAnchor(anchor)
{
    setTextFormat(Qt::RichText);
    setAlignment(Qt::AlignCenter);
    setWordWrap(true);
    // fixed colors, so that the text is readable with dark themes as well
    setStyleSheet("QLabel { color: #c00000; background: #ffffff;"
                  " border: 2px solid #c00000; border-radius: 6px;"
                  " padding: 6px 14px; }");
    hide();
    mAnchor->installEventFilter(this);
}

void RecordingHint::showHint(const QString &text, const QString &advice)
{
    // The sizes are relative to the font of the application, so that they fit
    // to all platforms and screen resolutions.
    const int size = fontInfo().pixelSize();
    QString html = QString("<div style='font-size:%1px; font-weight:bold;'>%2</div>")
            .arg(size * 9 / 5).arg(text.toHtmlEscaped());
    if (!advice.isEmpty()) {
        html += QString("<div style='font-size:%1px;'>%2</div>")
                .arg(size * 5 / 4).arg(advice.toHtmlEscaped());
    }
    setText(html);
    updatePosition();
    show();
    raise();
}

void RecordingHint::updatePosition()
{
    const int margin = 8;
    const QRect area = mAnchor->geometry().adjusted(margin, margin, -margin, -margin);

    // use a single line if there is enough space, otherwise wrap the text
    setWordWrap(false);
    const int singleLine = sizeHint().width();
    setWordWrap(true);
    const int w = std::min(singleLine, area.width());
    const int h = heightForWidth(w);

    setGeometry(area.center().x() - w/2, area.bottom() - h + 1, w, h);
}

bool RecordingHint::eventFilter(QObject *object, QEvent *event)
{
    if (object == mAnchor && !isHidden() &&
            (event->type() == QEvent::Resize || event->type() == QEvent::Move)) {
        updatePosition();
    }
    return QLabel::eventFilter(object, event);
}

void RecordingHint::mousePressEvent(QMouseEvent *event)
{
    hide();
    event->accept();
}
