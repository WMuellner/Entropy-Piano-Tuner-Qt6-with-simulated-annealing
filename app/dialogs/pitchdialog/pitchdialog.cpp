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

#include "pitchdialog.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <cmath>

#include "core/messages/messagepitchmeasurement.h"
#include "qtconfig.h"

namespace {

// Distance between two frequencies in cents
double cents(double from, double to) { return 1200 * std::log2(to / from); }

// Rounded number with sign, but without a sign for zero
QString signedText(double value) {
  const int rounded = static_cast<int>(std::lround(value));
  return rounded == 0 ? QString("0") : QString::asprintf("%+d", rounded);
}

QString centsText(double from, double to) {
  return PitchDialog::tr("%1 cents").arg(signedText(cents(from, to)));
}

// The tension of a string is proportional to the square of its frequency
QString tensionText(double from, double to) {
  const double change = (to / from) * (to / from) - 1;
  return signedText(100 * change) + " %";
}

} // namespace

PitchDialog::PitchDialog(const Piano &piano, QWidget *parent)
    : QDialog(parent), mPiano(piano) {
  setWindowTitle(tr("Pitch of the piano"));

  // On mobile devices the dialog has the size of the screen, therefore the
  // contents have to be scrollable
  QVBoxLayout *layout = new QVBoxLayout(this);
  QVBoxLayout *contents = layout;
#if CONFIG_DIALOG_SIZE != 1
  QScrollArea *scrollArea = new QScrollArea;
  scrollArea->setWidgetResizable(true);
  scrollArea->setFrameShape(QFrame::NoFrame);
  QWidget *scrollContents = new QWidget;
  contents = new QVBoxLayout(scrollContents);
  scrollArea->setWidget(scrollContents);
  layout->addWidget(scrollArea);
#endif

  // page 1: ask for the keystroke
  mPromptLabel = new QLabel(tr("Please strike the key A4 and let it ring."));
  mPromptLabel->setWordWrap(true);
  mPromptLabel->setMinimumWidth(320);
  contents->addWidget(mPromptLabel);

  // page 2 is filled as soon as the frequency is known
  mSelectionWidget = new QWidget;
  mSelectionWidget->setVisible(false);
  contents->addWidget(mSelectionWidget);
#if CONFIG_DIALOG_SIZE != 1
  contents->addStretch();
#endif

  mButtons = new QDialogButtonBox(QDialogButtonBox::Cancel);
  layout->addWidget(mButtons);
  connect(mButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(mButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  // The mode must not be changed during the measurement. The modality has to be
  // set before the dialog is shown, exec() would be too late.
  setModal(true);
  SHOW_DIALOG(this);
}

void PitchDialog::handleMessage(MessagePtr m) {
  if (m->getType() != Message::MSG_PITCH_MEASUREMENT || mMeasuredPitch > 0) {
    return;
  }
  auto mpm(std::static_pointer_cast<MessagePitchMeasurement>(m));
  if (mpm->getStatus() == MessagePitchMeasurement::Status::FINISHED) {
    showSelection(mpm->getFrequency());
  } else if (mpm->getStatus() == MessagePitchMeasurement::Status::FAILED) {
    mPromptLabel->setText(
        tr("The key could not be recognized. Please strike A4 again."));
  }
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Show page 2: result of the measurement and selection of the target
/// \param frequency : Measured frequency of A4 in Hz
///////////////////////////////////////////////////////////////////////////////

void PitchDialog::showSelection(double frequency) {
  mMeasuredPitch = frequency;
  const double concertPitch = mPiano.getConcertPitch();
  const QLocale locale;

  QVBoxLayout *layout = new QVBoxLayout(mSelectionWidget);
  layout->setContentsMargins(0, 0, 0, 0);

  // where is the piano?
  mPitchLabel = new QLabel(tr("A4 is at %1 Hz").arg(locale.toString(frequency, 'f', 1)));
  QFont font(mPitchLabel->font());
  font.setBold(true);
  font.setPointSizeF(font.pointSizeF() * 1.4);
  mPitchLabel->setFont(font);
  layout->addWidget(mPitchLabel);
  mDistanceLabel = new QLabel;
  mDistanceLabel->setWordWrap(true);
  layout->addWidget(mDistanceLabel);

  // where shall it go?
  QGroupBox *targetBox =
      new QGroupBox(tr("To which frequency do you want to tune A4?"));
  mTargetLayout = new QGridLayout(targetBox);
  mTargetLayout->setColumnStretch(0, 1);
  mTargetLayout->setHorizontalSpacing(fontMetrics().horizontalAdvance("xxx"));
  mTargetLayout->addWidget(new QLabel(tr("Pitch")), 0, 1, Qt::AlignRight);
  mTargetLayout->addWidget(new QLabel(tr("String tension")), 0, 2, Qt::AlignRight);
  mTargetGroup = new QButtonGroup(this);

  mOtherValue = new QDoubleSpinBox;
  mOtherValue->setRange(Piano::MIN_CONCERT_PITCH, Piano::MAX_CONCERT_PITCH);
  mOtherValue->setDecimals(1);
  mOtherValue->setSuffix(" Hz");
  mOtherValue->setValue(concertPitch);

  addTarget(1, tr("440 Hz (usual today)"), 440);
  addTarget(2, "435 Hz", 435);
  addTarget(3, "430 Hz", 430);
  QRadioButton *other = addTarget(4, tr("Other value:"), 0, mOtherValue);
  // the concert pitch can be edited in the piano data sheet with one decimal
  const double present = std::round(frequency * 10) / 10;
  QRadioButton *stay = addTarget(
      5, tr("Stay at the present pitch (%1 Hz)").arg(locale.toString(present, 'f', 1)), present);
  stay->setEnabled(present >= Piano::MIN_CONCERT_PITCH &&
                   present <= Piano::MAX_CONCERT_PITCH);
  layout->addWidget(targetBox);

  // preselect the present concert pitch of the piano data sheet
  other->setChecked(true);
  for (int id = 1; id <= 3; ++id) {
    if (std::abs(mTargets[id] - concertPitch) < 0.05) {
      mTargetGroup->button(id)->setChecked(true);
    }
  }

  // how to go on?
  QGroupBox *nextBox = new QGroupBox(tr("Next step"));
  QVBoxLayout *nextLayout = new QVBoxLayout(nextBox);
  mRoughTuning = new QRadioButton(
      tr("Rough tuning with a typical tuning curve, without recordings"));
  mRecordKeys = new QRadioButton(tr("Record the keys first"));
  nextLayout->addWidget(mRoughTuning);
  nextLayout->addWidget(mRecordKeys);
  layout->addWidget(nextBox);

  // The rough tuning replaces the tuning curve. Warn if there is one.
  bool hasCurve = false;
  const Keyboard &keyboard = mPiano.getKeyboard();
  for (int k = 0; k < keyboard.getNumberOfKeys(); ++k) {
    if (keyboard[k].getComputedFrequency() > 0) {
      hasCurve = true;
    }
  }
  QLabel *replaceLabel = new QLabel(
      tr("The existing tuning curve and the tuning markers will be replaced."));
  replaceLabel->setWordWrap(true);
  nextLayout->addWidget(replaceLabel);
  replaceLabel->setVisible(false);
  connect(mRoughTuning, &QRadioButton::toggled, this,
          [replaceLabel, hasCurve](bool checked) {
            replaceLabel->setVisible(checked && hasCurve);
          });

  QLabel *hintLabel = new QLabel(
      "<p>" + tr("While tuning, select each key by hand. A key that is a semitone "
                 "flat sounds like its neighbor.") +
      "</p><p>" +
      tr("A higher tension puts a strain on the strings and the frame. Old strings "
         "may break. If in doubt, raise the pitch in several steps and "
         "measure it again after each step.") +
      "</p>");
  hintLabel->setWordWrap(true);
  layout->addWidget(hintLabel);

  connect(mTargetGroup, &QButtonGroup::idToggled, this,
          [this](int, bool) { updateDescription(); });
  connect(mOtherValue,
          QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
          [this, other](double) {
            other->setChecked(true);
            updateOtherValue();
            updateDescription();
          });
  updateDescription();

  // A piano close to its target does not need a rough tuning
  const bool far = std::abs(cents(frequency, getTargetPitch())) >
                   Piano::MIN_PITCH_OFFSET;
  (far ? mRoughTuning : mRecordKeys)->setChecked(true);

  mButtons->setStandardButtons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  mPromptLabel->setVisible(false);
  mSelectionWidget->setVisible(true);
#if CONFIG_DIALOG_SIZE == 1
  // Labels with word wrap need a width to compute their height
  setMinimumWidth(fontMetrics().averageCharWidth() * 75);
  adjustSize();
#endif
}

///////////////////////////////////////////////////////////////////////////////
/// \brief Add a line to the table of the targets
/// \param row : Row in the table and id of the button
/// \param text : Text of the button
/// \param frequency : Target in Hz, 0 if it is taken from the spin box
/// \param spinBox : Spin box displayed next to the button (optional)
///////////////////////////////////////////////////////////////////////////////

QRadioButton *PitchDialog::addTarget(int row, const QString &text,
                                     double frequency,
                                     QDoubleSpinBox *spinBox) {
  QRadioButton *button = new QRadioButton(text);
  mTargetGroup->addButton(button, row);
  mTargets.resize(row + 1);
  mTargets[row] = frequency;

  QHBoxLayout *buttonLayout = new QHBoxLayout;
  buttonLayout->addWidget(button);
  if (spinBox) {
    buttonLayout->addWidget(spinBox);
  }
  buttonLayout->addStretch();
  mTargetLayout->addLayout(buttonLayout, row, 0);

  const double target = spinBox ? spinBox->value() : frequency;
  QLabel *centsLabel = new QLabel(centsText(mMeasuredPitch, target));
  QLabel *tensionLabel = new QLabel(tensionText(mMeasuredPitch, target));
  mTargetLayout->addWidget(centsLabel, row, 1, Qt::AlignRight);
  mTargetLayout->addWidget(tensionLabel, row, 2, Qt::AlignRight);
  if (spinBox) {
    mOtherCents = centsLabel;
    mOtherTension = tensionLabel;
  }
  return button;
}

void PitchDialog::updateOtherValue() {
  mOtherCents->setText(centsText(mMeasuredPitch, mOtherValue->value()));
  mOtherTension->setText(tensionText(mMeasuredPitch, mOtherValue->value()));
}

void PitchDialog::updateDescription() {
  const double target = getTargetPitch();
  const int distance =
      static_cast<int>(std::lround(cents(mMeasuredPitch, target)));
  const QString text =
      distance >= 0
          ? tr("%1 cents below %2 Hz (100 cents are a semitone)")
          : tr("%1 cents above %2 Hz (100 cents are a semitone)");
  mDistanceLabel->setText(text.arg(std::abs(distance))
                              .arg(QLocale().toString(target, 'f', 1)));
}

double PitchDialog::getTargetPitch() const {
  if (!mTargetGroup) {
    return mPiano.getConcertPitch();
  }
  const double target = mTargets.value(mTargetGroup->checkedId(), 0);
  return target > 0 ? target : mOtherValue->value();
}

bool PitchDialog::isRoughTuningSelected() const {
  return mRoughTuning && mRoughTuning->isChecked();
}
