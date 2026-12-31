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

#include "tuningindicatorgroupbox.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

#include "tuningreadout.h"

TuningIndicatorGroupBox::TuningIndicatorGroupBox(QWidget *parent) :
    QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    QHBoxLayout *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(new TuningReadout(this), 1);

    QVBoxLayout *displayLayout = new QVBoxLayout;
    mainLayout->addLayout(displayLayout, 5);

    mSpectralView = new TuningIndicatorView(this, TuningIndicatorView::DISPLAY_SPECTRAL);
    displayLayout->addWidget(mSpectralView, 4);
    mStroboscopeView = new TuningIndicatorView(this, TuningIndicatorView::DISPLAY_STROBOSCOPE);
    displayLayout->addWidget(mStroboscopeView, 5);

#ifdef Q_OS_ANDROID
    // All displays scale with their size. Allow small heights, so that the window
    // fits on a phone.
    setMinimumHeight(80);
    for (TuningIndicatorView *view : {mSpectralView, mStroboscopeView}) view->setMinimumHeight(30);
#endif

    connect(mSpectralView, &TuningIndicatorView::clicked, this, &TuningIndicatorGroupBox::clicked);
    connect(mStroboscopeView, &TuningIndicatorView::clicked, this, &TuningIndicatorGroupBox::clicked);
}

void TuningIndicatorGroupBox::setSpectrumVisible(bool visible)
{
    mSpectralView->setVisible(visible);
}

void TuningIndicatorGroupBox::setStroboscopeVisible(bool visible)
{
    mStroboscopeView->setVisible(visible);
}
