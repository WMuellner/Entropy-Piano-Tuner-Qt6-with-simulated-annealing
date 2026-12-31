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

#include "filenamelabel.h"

#include <QFileInfo>
#include <QPainter>
#include <QTextLayout>

FileNameLabel::FileNameLabel(QWidget *parent) :
    QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void FileNameLabel::setFileName(const QString &name, bool changed)
{
    if (name == mName && changed == mChanged) return;
    mName = name;
    mChanged = changed;
    update();
}

QString FileNameLabel::nameOfFile(const QString &path)
{
    // the title is updated often, but asking the system takes some time
    static QString lastPath;
    static QString lastName;
    if (path != lastPath) {
        lastPath = path;
        lastName = path.isEmpty() ? QString() : QFileInfo(path).fileName();
    }
    return lastName;
}

void FileNameLabel::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setPen(palette().color(QPalette::WindowText));

    const int margin = 6;
    const int availableWidth = width() - 2 * margin;
    const QFontMetrics metrics(font());
    const QString star = mChanged ? "*" : "";
    if (availableWidth < metrics.averageCharWidth() * 4) return;

    // one line, or two lines if the name is too long
    QString text = mName + star;
    if (metrics.horizontalAdvance(text) > availableWidth && height() >= 2 * metrics.height()) {
        QTextLayout layout(mName, font());
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        QTextLine line = layout.createLine();
        line.setLineWidth(availableWidth);
        layout.endLayout();
        const int length = line.textLength();
        text = mName.left(length).trimmed() + "\n" +
               metrics.elidedText(mName.mid(length).trimmed(), Qt::ElideMiddle,
                                  availableWidth - metrics.horizontalAdvance(star)) + star;
    } else {
        text = metrics.elidedText(mName, Qt::ElideMiddle,
                                  availableWidth - metrics.horizontalAdvance(star)) + star;
    }
    painter.drawText(rect().adjusted(margin, 0, -margin, 0), Qt::AlignCenter, text);
}
