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

#include "signalanalyzergroupbox.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "recordingqualitybar.h"
#include "recordingstatusgraphicsview.h"

SignalAnalyzerGroupBox::SignalAnalyzerGroupBox(QWidget *parent)
    : DisplaySizeDependingGroupBox(parent, new QHBoxLayout,
                                   toFlag(MODE_IDLE) | toFlag(MODE_RECORDING)
#ifndef Q_OS_ANDROID
                                       // no space for it on a phone, the key is
                                       // also shown by the tuning indicator
                                       | toFlag(MODE_TUNING)
#endif
                                   ) {
  setTitle(tr("Signal analyzer"));
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

  QHBoxLayout *mainLayout =
      qobject_cast<QHBoxLayout *>(mMainWidgetContainer->layout());
  mainLayout->setSpacing(0);

  RecordingQualityBar *qualityBar = new RecordingQualityBar(this);
  mainLayout->addWidget(qualityBar);

  RecordingStatusGraphicsView *statusView =
      new RecordingStatusGraphicsView(this);
  mainLayout->addWidget(statusView);

  QVBoxLayout *labelsLayout = new QVBoxLayout;
  mainLayout->addLayout(labelsLayout);
  labelsLayout->setContentsMargins(0, 0, 0, 0);

  labelsLayout->addStretch();

  mKeyLabel = new QLabel("-");
  mKeyLabel->setAlignment(Qt::AlignCenter);
  QFont keyLabelFont;
  keyLabelFont.setPointSize(26);
  mKeyLabel->setFont(keyLabelFont);
  mKeyLabel->setFixedWidth(mKeyLabel->fontMetrics().horizontalAdvance("A#0"));
  labelsLayout->addWidget(mKeyLabel);

  labelsLayout->addSpacing(2);

  QHBoxLayout *frequencyLayout = new QHBoxLayout;
  labelsLayout->addLayout(frequencyLayout);

  mFrequencyLabel = new QLabel("-");
  mFrequencyLabel->setFixedWidth(
      mFrequencyLabel->fontMetrics().horizontalAdvance("0000.0"));
  mFrequencyLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  frequencyLayout->addWidget(mFrequencyLabel);

  QLabel *hzLabel = new QLabel(tr("Hz"));
  frequencyLayout->addWidget(hzLabel);
  hzLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  hzLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

  labelsLayout->addStretch();

  // Hint if the strings of the key are not in tune with each other. It is
  // placed beside the frequency, because the height is scarce on a phone.
  mPitchDistanceLabel = new QLabel;
  mPitchDistanceLabel->setAlignment(Qt::AlignCenter);
  mainLayout->addSpacing(10);
  mainLayout->addWidget(mPitchDistanceLabel);
  // reserve the space, so that the layout does not jump
  showPitchDistance(88, false);
  mPitchDistanceLabel->setMinimumSize(mPitchDistanceLabel->sizeHint());
  showPitchDistance(0, true);
  connect(qualityBar, &RecordingQualityBar::pitchDistanceChanged, this,
          &SignalAnalyzerGroupBox::showPitchDistance);

  // set whats this texts
  mKeyLabel->setWhatsThis(tr("This label displays the current selected key."));
  mFrequencyLabel->setWhatsThis(
      tr("This label shows the ground frequency of the selected key."));
  hzLabel->setWhatsThis(mFrequencyLabel->whatsThis());
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Show a hint if the strings of the key sound at different pitches
/// \param cents : Distance of the pitches in cents, zero hides the hint
/// \param reliable : False if the distance is uncertain
///////////////////////////////////////////////////////////////////////////////
void SignalAnalyzerGroupBox::showPitchDistance(double cents, bool reliable) {
  if (cents <= 0) {
    mPitchDistanceLabel->clear();
    mPitchDistanceLabel->setToolTip(QString());
    mPitchDistanceLabel->setWhatsThis(QString());
    return;
  }

  const int distance = qRound(cents);
  mPitchDistanceLabel->setText(
      (reliable ? tr("2 pitches") : tr("2 pitches?")) + "\n" +
      tr("approx. %1 cents").arg(distance));
  const QString explanation =
      (reliable
           ? tr("The strings of this key sound at different pitches, "
                "approximately %1 cents apart.")
           : tr("The strings of this key possibly sound at different pitches, "
                "approximately %1 cents apart."))
          .arg(distance) +
      "\n" +
      tr("The recorded frequency is only that of the loudest string. For an "
         "accurate recording mute the neighboring strings and record the key "
         "again.");
  mPitchDistanceLabel->setToolTip(explanation);
  mPitchDistanceLabel->setWhatsThis(explanation);
}
