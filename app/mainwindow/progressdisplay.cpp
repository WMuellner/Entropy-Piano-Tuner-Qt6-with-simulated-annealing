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

#include "progressdisplay.h"

#include <QTimer>

ProgressDisplay::ProgressDisplay(QWidget *mainWindow) :
    ProgressOverlay(mainWindow, tr("Synthesizer"), false)
{
#ifdef Q_OS_ANDROID
    // During a calculation the percentage changes more than hundred times per
    // second, and each change repaints the window at once. On a phone this would
    // block the user interface, so only show the latest value from time to time.
    QObject::connect(this, &ProgressDisplay::wgPercentageChanged, this, [this] {
        QTimer::singleShot(250, this, [this] {
            mUpdatePending = false;
            updatePercentage(mPercentage);
        });
    });
    updatePercentage(100);
#else
    QObject::connect(this, SIGNAL(wgPercentageChanged(int)), this, SLOT(updatePercentage(int)));

    emit wgPercentageChanged(100);
#endif
}

void ProgressDisplay::queueSizeChanged(size_t size, size_t total_size)
{
    const int percentage = static_cast<int>(((total_size - size) * 100) / total_size);
#ifdef Q_OS_ANDROID
    mPercentage = percentage;
    if (mUpdatePending.exchange(true)) return;
#endif
    emit wgPercentageChanged(percentage);
}
